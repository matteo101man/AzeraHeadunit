"""Compile and execute beat.c as ARMv4T with a controlled waveIn driver.

Tests real capture ownership, query flags/format/header ABI, sample-derived
onsets, silence/DC rejection, busy guards and cleanup failures. No host or
vehicle microphone is opened; driver calls are Unicorn fixtures.
"""
from pathlib import Path
import sys,struct,subprocess,tempfile,json
ROOT=Path(__file__).resolve().parents[2];SRC=Path(__file__).resolve().parent
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import *
REGS=(UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)
STUBS=['mock_open','mock_start','mock_stop','mock_reset','mock_close','mock_prepare',
       'mock_unprepare','mock_add','mock_sound_ready','mock_voice','mock_tmu_ready',
       'mock_call','logline']
harness=r'''
typedef unsigned int U32;typedef unsigned short W;typedef void *H;
#define L(s) ((const W*)L##s)
extern U32 mock_open();extern U32 mock_start();extern U32 mock_stop();
extern U32 mock_reset();extern U32 mock_close();extern U32 mock_prepare();
extern U32 mock_unprepare();extern U32 mock_add();extern U32 mock_sound_ready();
extern U32 mock_voice();extern U32 mock_tmu_ready();extern U32 mock_call();
extern void logline(const W*);
static int missing;
static H GetModuleHandleW(const W *name){return (H)1;}
static int equal(const W*a,const W*b){while(*a&&*a==*b){a++;b++;}return *a==*b;}
static void *oemexport(H h,const W*n){
 if(missing)return 0;
 #define API(nm,fn) if(equal(n,L(nm)))return (void*)fn;
 API("waveInOpen",mock_open) API("waveInStart",mock_start)
 API("waveInStop",mock_stop) API("waveInReset",mock_reset)
 API("waveInClose",mock_close) API("waveInPrepareHeader",mock_prepare)
 API("waveInUnprepareHeader",mock_unprepare) API("waveInAddBuffer",mock_add)
 API("lSoundGetBasicStatusReceived",mock_sound_ready)
 API("lSoundGetVUIStatus",mock_voice)
 API("lTMUGetReceiveBasicStatus",mock_tmu_ready)
 API("ITMUGetIsBTCall",mock_call)
 return 0;
}
#include "BEAT_SOURCE"
void test_init(void){beat_init();}
void test_update(U32 t){beat_update(t);}
void test_close(void){beat_close();}
void test_cleanup(U32 t){beat_cleanup(t);}
int test_level(void){return beat_level();}
int test_available(void){return beat_available();}
void test_missing(void){missing=1;}
void BeatTestEntry(void){}
'''.replace('BEAT_SOURCE',(SRC/'beat.c').as_posix())

class Driver:
 def __init__(self,segments,symbols,mode='normal'):
  self.u=Uc(UC_ARCH_ARM,UC_MODE_ARM);self.symbols=symbols;self.mode=mode
  self.u.mem_map(0x10000,0x100000);self.u.mem_map(0x700000,0x100000)
  for address,data in segments:self.u.mem_write(address,data)
  self.calls=[];self.logs=[];self.headers=[];self.query=0;self.opened=0
  self.adds=0;self.prepares=0;self.sound_ready=1;self.tmu_ready=1;self.voice=0;self.callbusy=0
  self.owned=False;self.close_fail=False;self.requeue_fail=False
  self.reset_fail=False;self.unprepare_fail=False
  self.names={symbols[n]:n for n in STUBS};self.u.hook_add(UC_HOOK_CODE,self.hook)
 def wide(self,address):
  data=b''
  while True:
   part=bytes(self.u.mem_read(address,2));address+=2
   if part==b'\0\0':return data.decode('utf-16le')
   data+=part
 def words(self,address,n):return struct.unpack('<'+'I'*n,bytes(self.u.mem_read(address,n*4)))
 def put(self,address,value):self.u.mem_write(address,struct.pack('<I',value))
 def hook(self,u,address,size,user):
  if address==0x7ffff0:u.emu_stop();return
  name=self.names.get(address)
  if not name:return
  args=[u.reg_read(r) for r in REGS]+list(self.words(u.reg_read(UC_ARM_REG_SP),2));ret=0
  self.calls.append(name)
  if name=='logline':self.logs.append(self.wide(args[0]))
  elif name=='mock_sound_ready':ret=self.sound_ready
  elif name=='mock_tmu_ready':ret=self.tmu_ready
  elif name=='mock_voice':ret=self.voice
  elif name=='mock_call':ret=self.callbusy
  elif name=='mock_open':
   assert args[1]==0xffffffff and args[3]==0 and args[4]==0
   fmt=struct.unpack('<HHIIHHH',bytes(u.mem_read(args[2],18)))
   assert fmt==(1,1,16000,32000,2,16,0),fmt
   if args[5]==1:
    self.query+=1;ret=32 if self.mode=='query_fail' else 0
   else:
    assert args[5]==0 and self.query and not self.owned
    if self.mode=='allocated':ret=4
    else:self.owned=True;self.opened+=1;self.put(args[0],0x55)
  else:
   assert args[0]==0x55 and self.owned,(name,args,self.owned)
   if name in ['mock_prepare','mock_unprepare','mock_add']:
    assert args[2]==32
    h=args[1];data,length,recorded,unused,flags,loops,next_,reserved=self.words(h,8)
    assert length==1024 and data and loops==0 and next_==0 and reserved==0
    if name=='mock_prepare':
     self.prepares+=1
     if self.mode=='prepare_fail' and self.prepares==2:ret=1
     else:
      self.headers.append(h);self.put(h+16,flags|2)
    elif name=='mock_add':
     self.adds+=1
     if (self.mode=='add_fail' and self.adds==2) or self.requeue_fail:ret=1
     else:self.put(h+16,(flags|16)&~1)
    elif self.unprepare_fail:ret=33
    else:self.put(h+16,0)
   elif name=='mock_start':ret=1 if self.mode=='start_fail' else 0
   elif name=='mock_reset':
    if self.reset_fail:ret=1
    else:
     for h in self.headers:self.put(h+16,self.words(h+16,1)[0]|1)
   elif name=='mock_close':
    if self.close_fail or self.reset_fail or self.unprepare_fail:ret=33
    else:self.owned=False
  u.reg_write(UC_ARM_REG_R0,ret);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
 def run(self,name,*args):
  self.u.reg_write(UC_ARM_REG_SP,0x7efff0);self.u.reg_write(UC_ARM_REG_LR,0x7ffff0)
  for r,v in zip(REGS,args):self.u.reg_write(r,v)
  self.u.emu_start(self.symbols[name],0,count=300000)
  assert self.u.reg_read(UC_ARM_REG_PC)==0x7ffff0,name
  return self.u.reg_read(UC_ARM_REG_R0)
 def sample(self,amplitude,now,dc=False):
  h=self.headers[0];data=self.words(h,1)[0]
  values=[amplitude if dc or i%2==0 else -amplitude for i in range(512)]
  self.u.mem_write(data,struct.pack('<512h',*values));self.put(h+8,1024)
  self.put(h+16,self.words(h+16,1)[0]|1);self.run('test_update',now)
  return self.run('test_level')

cases=[]
with tempfile.TemporaryDirectory(prefix='azera-beat-arm-') as temporary:
 d=Path(temporary);(d/'harness.c').write_text(harness)
 (d/'stubs.s').write_text('.syntax unified\n.arm\n.text\n'+''.join(
  f'.global {n}\n.type {n},%function\n{n}: bx lr\n' for n in STUBS))
 (d/'layout.ld').write_text('ENTRY(BeatTestEntry) SECTIONS { . = 0x11000; .text : { *(.text*) *(.rodata*) } . = ALIGN(4096); .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
 zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
 common=[str(zig),'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm']
 for name in ['harness.c','stubs.s']:
  subprocess.run(common+['-O1','-ffreestanding','-fshort-wchar','-fno-builtin','-fno-pic','-fno-stack-protector','-c',str(d/name),'-o',str(d/(name+'.o'))],check=True,capture_output=True)
 subprocess.run([str(zig),'build-exe',str(d/'harness.c.o'),str(d/'stubs.s.o'),'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',str(d/'layout.ld'),'-femit-bin='+str(d/'beat.elf'),'-fentry=BeatTestEntry'],check=True,capture_output=True)
 with (d/'beat.elf').open('rb') as f:
  elf=ELFFile(f);segments=[(s['p_vaddr'],s.data()) for s in elf.iter_segments() if s['p_type']=='PT_LOAD'];symbols={s.name:s['st_value'] for s in elf.get_section_by_name('.symtab').iter_symbols()}
 def new(mode='normal'):
  x=Driver(segments,symbols,mode);x.run('test_init');return x
 x=new();x.run('test_update',1000);assert x.run('test_available')==1 and x.prepares==4 and x.adds==4
 assert x.sample(0,1040)==0
 assert x.sample(12000,1080,dc=True)==0
 assert x.sample(5000,1120)>0
 x.sample(0,1160);assert x.sample(5000,1200)<16 # refractory blocks second onset
 x.sample(0,1440);assert x.run('test_level')==0
 assert x.sample(5000,1480)>0
 x.sample(0,1800);assert x.run('test_level')==0
 for i in range(8):x.sample(0,2000+i*500);assert x.sample(5000,2040+i*500)>0
 assert sum('onset detected' in s for s in x.logs)<=4
 x.voice=1;x.run('test_update',6200);assert not x.owned and x.run('test_available')==0 and x.run('test_level')==0
 cases.append({'case':'PCM beats, silence/DC rejection, refractory, decay, bounded logs and VUI release','passed':True})
 for mode in ['query_fail','allocated','prepare_fail','add_fail','start_fail']:
  x=new(mode);x.run('test_update',1000);assert x.run('test_available')==0 and not x.owned
  before=x.query;x.run('test_update',1040);assert x.query==before
  if mode in ['query_fail','allocated']:assert 'mock_reset' not in x.calls and 'mock_close' not in x.calls
  cases.append({'case':mode+' graceful ownership-safe failure and retry cooldown','passed':True})
 for field,value in [('sound_ready',0),('tmu_ready',0),('voice',2),('callbusy',1)]:
  x=new();setattr(x,field,value);x.run('test_update',1000);assert x.opened==0
  setattr(x,field,1 if 'ready' in field else 0);x.run('test_update',1040);assert x.run('test_available')==1
  setattr(x,field,value);x.run('test_update',1080);assert not x.owned and x.run('test_level')==0
  cases.append({'case':field+' unknown/busy blocks and releases own stream','passed':True})
 x=new();x.run('test_missing');x.run('test_init');x.run('test_update',1000);assert not x.opened
 cases.append({'case':'missing API suppresses capture','passed':True})
 x=new();x.run('test_update',1000);x.requeue_fail=True;x.sample(5000,1040);assert not x.owned and x.run('test_level')==0
 cases.append({'case':'requeue failure clears animation and releases own stream','passed':True})
 x=new();x.run('test_update',1000);x.close_fail=True;x.callbusy=1;x.run('test_update',1040)
 assert x.owned and x.run('test_available')==0;before=x.calls.count('mock_close')
 x.run('test_update',1080);assert x.calls.count('mock_close')==before
 x.callbusy=0;x.run('test_update',1200);assert x.opened==1
 x.close_fail=False;x.run('test_update',6040);assert not x.owned
 cases.append({'case':'failed close retains only own buffers, suppresses activity/new stream, retries release','passed':True})
 x=new();x.run('test_update',1000);x.reset_fail=True;x.unprepare_fail=True;x.callbusy=1
 x.run('test_update',1040);assert x.owned and x.run('test_available')==0
 before=x.calls.count('mock_close');x.run('test_update',1080);assert x.calls.count('mock_close')==before
 x.reset_fail=False;x.unprepare_fail=False;x.run('test_update',6040);assert not x.owned
 cases.append({'case':'reset/unprepare failure retains driver buffers and retries only own release','passed':True})
 x=new();x.run('test_update',1000);x.run('test_update',1040)
 x.run('test_cleanup',9000);assert x.run('test_available')==1 # active stream is untouched
 x.close_fail=True;x.run('test_close');assert x.owned and x.run('test_available')==0
 before=x.calls.count('mock_close');x.run('test_cleanup',1080);assert x.calls.count('mock_close')==before
 x.run('test_cleanup',6040);assert x.calls.count('mock_close')==before+1 and x.owned
 x.close_fail=False;x.run('test_cleanup',6080);assert x.owned # retry remains rate limited
 x.run('test_cleanup',11040);assert not x.owned and x.opened==1
 x.run('test_cleanup',21040);assert x.opened==1 and x.run('test_available')==0
 cases.append({'case':'post-menu cleanup retries retained own release every five seconds and never reopens','passed':True})
 x=new();x.run('test_update',1000);x.run('test_update',4000)
 assert sum('Mic capture stalled:' in t for t in x.logs)==1
 x.run('test_update',4200);assert sum('Mic capture stalled:' in t for t in x.logs)==1
 x.sample(0,4300);x.sample(5000,4500);x.run('test_update',11000)
 assert 'Mic 10s summary: buffers=2 samples=1024 peak_energy=5000 onsets=1' in x.logs
 assert 'Mic readiness: sound_basic=1 tmu_basic=1 voice=0 call=0' in x.logs
 x.voice=1;x.run('test_update',11100)
 assert 'Mic readiness: sound_basic=1 tmu_basic=1 voice=1 call=0' in x.logs
 cases.append({'case':'No-PCM stall logged once; real sample/energy/onset summaries and readiness transitions','passed':True})
 for mode,operation,result in [('query_fail','format_query',32),('allocated','open',4),('prepare_fail','prepare',1),('add_fail','initial_add',1),('start_fail','start',1)]:
  x=new(mode);x.run('test_update',1000)
  assert any(('operation='+operation+' result='+str(result)+' ') in t for t in x.logs),(mode,x.logs)
 cases.append({'case':'Exact native API result and failing operation recorded for query/open/prepare/add/start','passed':True})
report={'physicalMicrophoneTested':False,'realSongPCM':False,'method':__doc__.strip(),'cases':cases}
(SRC.parent/'v10-beat-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
