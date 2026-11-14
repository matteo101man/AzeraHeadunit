"""ARM PCM ownership fault tests and original output format evidence.
Native wave operations are simulated; no speaker proof.
"""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
import pefile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
BUILD=HERE/'build/pcm-out-tests';BUILD.mkdir(parents=True,exist_ok=True)
(BUILD/'harness.c').write_text('#include "../../runtime/pcm-ce.c"\nGM_PCM_OUT state;GM_SPEECH_USE grant;GM_U8 input[GM_PCM_BYTES];GM_U32 fail,err,nohandle,synchronous,counts[6],format[5],device;\nGM_U32 OpenApi(GM_U32*h,GM_U32 d,const GM_PCM_FORMAT*f,void*cb,void*ctx){GM_U32 i;counts[0]++;device=d;for(i=0;i<18;i++)((GM_U8*)format)[i]=((const GM_U8*)f)[i];if(!nohandle)*h=77;return fail==1?err:0;}\nGM_U32 PrepareApi(GM_U32 w,GM_PCM_HEADER*h){counts[1]++;if(fail==2)return err;h->flags|=2;return 0;}\nGM_U32 WriteApi(GM_U32 w,GM_PCM_HEADER*h){counts[2]++;if(synchronous){h->flags|=1;gm_pcm_callback(w,0x3bd,&state,(GM_U32)h,0);}return fail==3?err:0;}\nGM_U32 UnprepareApi(GM_U32 w,GM_PCM_HEADER*h){counts[3]++;if(fail==4)return err;h->flags&=~2u;return 0;}\nGM_U32 ResetApi(GM_U32 w){counts[4]++;return fail==5?err:0;}\nGM_U32 CloseApi(GM_U32 w){counts[5]++;return fail==6?err:0;}\nGM_PCM_API api={OpenApi,PrepareApi,WriteApi,UnprepareApi,ResetApi,CloseApi};\nvoid Entry(void){GM_U32 i;gm_pcm_init(&state);gm_pcm_zero(&grant,sizeof grant);grant.phase=GM_SPEECH_GRANTED;grant.epoch=1;fail=nohandle=synchronous=0;err=31;for(i=0;i<6;i++)counts[i]=0;}\nGM_U32 Open(void){return gm_pcm_open(&state,&api,&grant);}\nGM_U32 Submit(GM_U32 n,GM_U32 now){return gm_pcm_submit(&state,&grant,input,n,now);}\nGM_U32 Poll(GM_U32 now){return gm_pcm_poll(&state,now);}\nGM_U32 Close(void){return gm_pcm_close(&state);}\nGM_U32 Phase(void){return state.phase;}\nGM_U32 Wave(void){return state.wave;}\nGM_U32 Error(void){return state.error;}\nGM_U32 Cause(void){return state.cause_error;}\nGM_U32 BufferPhase(GM_U32 i){return state.buffers[i].phase;}\nGM_U32 Copied(GM_U32 i){return (GM_U32)state.buffers[i].bytes;}\nGM_U32 Header(GM_U32 i){return (GM_U32)&state.buffers[i].header;}\nvoid Done(GM_U32 i,GM_U32 w,GM_U32 message,GM_U32 flags){state.buffers[i].header.flags|=flags;gm_pcm_callback(w,message,&state,(GM_U32)&state.buffers[i].header,0);}\nvoid Foreign(void){gm_pcm_callback(77,0x3bd,&state,1,0);}\nvoid Fault(GM_U32 n){fail=n;}\nvoid Sync(GM_U32 n){synchronous=n;}\nvoid MissingHandle(void){nohandle=1;}\nvoid Grant(GM_U32 phase,GM_U32 epoch,GM_U32 detached){grant.phase=phase;grant.epoch=epoch;grant.detached=detached;}\nGM_U32 waveOutOpen(GM_U32*h,GM_U32 d,const GM_PCM_FORMAT*f,GM_U32 cb,GM_U32 ctx,GM_U32 flags){if(cb!=(GM_U32)gm_pcm_callback||ctx!=(GM_U32)&state||flags!=0x30000)return 58;return OpenApi(h,d,f,(void*)cb,(void*)ctx);}\nGM_U32 waveOutPrepareHeader(GM_U32 h,GM_PCM_HEADER*p,GM_U32 n){return n==32?PrepareApi(h,p):58;}\nGM_U32 waveOutWrite(GM_U32 h,GM_PCM_HEADER*p,GM_U32 n){return n==32?WriteApi(h,p):58;}\nGM_U32 waveOutUnprepareHeader(GM_U32 h,GM_PCM_HEADER*p,GM_U32 n){return n==32?UnprepareApi(h,p):58;}\nGM_U32 waveOutReset(GM_U32 h){return ResetApi(h);}\nGM_U32 waveOutClose(GM_U32 h){return CloseApi(h);}\nGM_U32 NativeOpen(void){return gm_pcm_open(&state,&gm_pcm_ce_api,&grant);}\n')
(BUILD/'layout.ld').write_text('ENTRY(Entry)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
def run(args):
 r=subprocess.run(args,capture_output=True,text=True)
 if r.returncode:raise RuntimeError(r.stdout+r.stderr)
run([str(zig),'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O0','-ffreestanding','-fno-builtin','-c',str(BUILD/'harness.c'),'-o',str(BUILD/'harness.o')])
run([str(zig),'build-exe',str(BUILD/'harness.o'),'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',str(BUILD/'layout.ld'),'-fentry=Entry','-femit-bin='+str(BUILD/'harness.elf')])
with (BUILD/'harness.elf').open('rb') as f:
 elf=ELFFile(f);sections=[(s['sh_addr'],s.data()) for s in elf.iter_sections() if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS'];symbols={s.name:s['st_value'] for s in elf.get_section_by_name('.symtab').iter_symbols()}
cpu=Uc(UC_ARCH_ARM,UC_MODE_ARM);cpu.mem_map(0x10000,0x80000);cpu.mem_map(0x700000,0x20000)
for a,data in sections:cpu.mem_write(a,data)
regs=(UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)
def call(name,*args):
 for reg,arg in zip(regs,args):cpu.reg_write(reg,arg&0xffffffff)
 cpu.reg_write(UC_ARM_REG_SP,0x71fff0);cpu.reg_write(UC_ARM_REG_LR,0x8fff0)
 cpu.emu_start(symbols[name],0x8fff0,count=10000000)
 assert cpu.reg_read(UC_ARM_REG_PC)==0x8fff0,'Incomplete production call: '+name
 return cpu.reg_read(UC_ARM_REG_R0)
def data(name,n):return bytes(cpu.mem_read(symbols[name],n))

cases=[]
def check(name,ok):
 if not ok:raise AssertionError(name)
 cases.append(name)
def counts():return struct.unpack('<6I',data('counts',24))
def put(raw):cpu.mem_write(symbols['input'],raw)
call('Entry');check('closed open grants only after MCU state',call('Phase')==0 and call('Open')==0 and call('Wave')==77)
expected_format=struct.pack('<HHIIHHH',1,1,22000,44000,2,16,0)
check('PCM mono 22000 format with zero extra',data('format',18)==expected_format and data('device',4)==struct.pack('<I',1))
raw=bytes((i*37+1)%256 for i in range(16384));put(raw)
for i in range(8):
 check('bounded copied submission '+str(i),call('Submit',len(raw),i)==5 and call('BufferPhase',i)==3)
 check('stable PCM copy '+str(i),bytes(cpu.mem_read(call('Copied',i),len(raw)))==raw)
put(bytes(16384));before=counts()
check('full ring refuses new driver write',call('Submit',2,10)==4 and counts()==before)
call('Foreign');check('foreign header no completion',call('Poll',11)==0 and counts()==before)
call('Done',0,99,0x3bd,1);check('wrong driver handle no completion',call('Poll',12)==0 and counts()==before)
call('Done',0,77,0x3bc,1);check('wrong event no completion',call('Poll',13)==0 and counts()==before)
call('Done',0,77,0x3bd,1);check('trusted completion releases only one slot',call('Poll',14)==0 and call('BufferPhase',0)==0 and counts()[3]==1)
check('reused slot submitted after unprepare',call('Submit',2,15)==5 and call('BufferPhase',0)==3)
call('Done',0,77,0x3bd,0);check('old callback without current done flag cannot retire new buffer',call('Poll',16)==0 and counts()[3]==1)
check('explicit close resets before releasing all buffers',call('Close')==0 and counts()[3:]==(9,1,1) and call('Phase')==0 and call('Wave')==0)
before=counts();check('close idempotent',call('Close')==0 and counts()==before)
for n in (0,1,3,16385,0xffffffff):
 call('Entry');call('Open');before=counts();check('invalid size no driver side effect '+str(n),call('Submit',n,0)==3 and counts()==before);call('Close')
for phase,epoch,detached in ((0,1,0),(1,1,0),(3,1,0),(5,1,0),(2,0,0),(2,1,1)):
 call('Entry');call('Grant',phase,epoch,detached);check('no open without attached grant '+str((phase,epoch,detached)),call('Open')==2 and counts()==(0,0,0,0,0,0))
for phase,epoch,detached in ((3,1,0),(5,1,0),(2,2,0),(2,1,1)):
 call('Entry');call('Open');call('Grant',phase,epoch,detached);before=counts();check('revoked or changed grant no submission '+str((phase,epoch,detached)),call('Submit',2,0)==2 and counts()==before);call('Close')
for fault in range(1,7):
 call('Entry')
 if fault==1:call('Fault',1);result=call('Open')
 else:
  call('Open')
  if fault in (2,3):call('Fault',fault);result=call('Submit',2,0)
  else:
   call('Submit',2,0);call('Fault',fault)
   if fault==4:call('Done',0,77,0x3bd,1);result=call('Poll',1)
   else:result=call('Close')
 check('driver fault unknown retains ownership '+str(fault),result==7 and call('Phase')==3 and call('Wave')==77 and call('Error')==31 and call('Cause')==31)
 before=counts();check('unknown no automatic reuse '+str(fault),call('Open')==4 and call('Submit',2,2)==2 and call('Poll',2)==2 and counts()==before)
 call('Fault',0);check('explicit successful cleanup releases owner '+str(fault),call('Close')==0 and call('Wave')==0 and call('Cause')==31)
call('Entry');call('MissingHandle');check('successful return without handle is unknown',call('Open')==7 and call('Error')==13 and call('Close')==7 and counts()==(1,0,0,0,0,0))
call('Entry');call('Open');call('Sync',1);put(b'\x01\x02');check('callback inside write buffered',call('Submit',2,0)==5 and call('BufferPhase',0)==3 and call('Poll',1)==0 and call('BufferPhase',0)==0);call('Close')
call('Entry');call('Open');call('Sync',1);call('Fault',3);check('callback cannot override failed write',call('Submit',2,0)==7 and call('BufferPhase',0)==4 and call('Poll',1)==2);call('Fault',0);call('Close')
for start in (0,0xfffff000):
 call('Entry');call('Open');call('Submit',2,start)
 check('pending buffer before deadline '+str(start),call('Poll',(start+4999)&0xffffffff)==0 and call('Phase')==2)
 check('pending buffer timeout retains memory '+str(start),call('Poll',(start+5000)&0xffffffff)==7 and call('Wave')==77 and call('Error')==1460 and call('BufferPhase',0)==3)
 call('Close');check('timeout cleanup preserves cause '+str(start),call('Cause')==1460)

# Healthy queue movement refreshes the stall clock, including timer wrap.
for start in (0,0xfffff000):
 call('Entry');call('Open')
 for i in range(8):call('Submit',8320,start)
 for i in range(8):
  now=(start+(i+1)*1200)&0xffffffff
  call('Done',i,77,0x3bd,1)
  check('progressive queued drain '+str((start,i)),call('Poll',now)==0 and call('BufferPhase',i)==0 and call('Phase')==2)
 call('Close')
 call('Entry');call('Open');call('Submit',2,start)
 check('additional submission cannot postpone stall '+str(start),call('Submit',2,(start+4999)&0xffffffff)==5 and call('Poll',(start+5000)&0xffffffff)==7)
 call('Close')
# One permanently stuck buffer cannot hide behind continuing completions.
call('Entry');call('Open');call('Submit',2,0);call('Submit',2,0)
for now in range(4000,28001,4000):
 call('Done',1,77,0x3bd,1)
 check('other buffer progress while oldest retained '+str(now),call('Poll',now)==0 and call('Submit',2,now)==5)
call('Done',1,77,0x3bd,1)
check('absolute lifetime bounds orphan despite other completion',call('Poll',30000)==7 and call('BufferPhase',0)==3 and call('Cause')==1460)
call('Close')

call('Entry');check('CE backend callback flags and context ABI',call('NativeOpen')==0)
check('CE backend format preserved',data('format',18)==expected_format)
call('Sync',1);check('CE backend header prepare/write sizes',call('Submit',2,0)==5)
check('CE backend unprepare header size',call('Poll',1)==0 and call('BufferPhase',0)==0)
check('CE backend reset and close binding',call('Close')==0 and counts()==(1,1,1,1,1,1))

# Execute original DLL open for its actual WAVEFORMATEX and ignored return.
audio=ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/audioout.dll'
pe=pefile.PE(str(audio));base=pe.OPTIONAL_HEADER.ImageBase;image=pe.get_memory_mapped_image()
oem=Uc(UC_ARCH_ARM,UC_MODE_ARM);oem.mem_map(base,(len(image)+4095)&~4095);oem.mem_write(base,image);oem.mem_map(0x700000,0x100000)
wave_calls=[];wave_result=0
def hook(u,pc,size,unused):
 a,b,c=[u.reg_read(r) for r in regs[:3]]
 if pc==0x10001fcc:
  wave_calls.append((b,bytes(u.mem_read(c,18))));u.mem_write(a,struct.pack('<I',77));result=wave_result
 elif pc==0x10001fdc:result=0x710000;u.mem_write(result,bytes(a))
 elif pc==0x1000179c:result=0x720000
 elif pc==0x10001fac:result=123
 elif pc in (0x100017f0,0x10001834,0x10001fbc,0x10001cf4):result=0
 else:return
 u.reg_write(UC_ARM_REG_R0,result&0xffffffff);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
oem.hook_add(UC_HOOK_CODE,hook)
for wave_result in (0,1,5):
 wave_calls.clear()
 for reg,value in zip(regs,(1,22000,0x730000)):oem.reg_write(reg,value)
 oem.reg_write(UC_ARM_REG_SP,0x7eef00);oem.reg_write(UC_ARM_REG_LR,0x7efff0);oem.emu_start(0x100010a8,0x7efff0,count=500000)
 check('original wave format and ignored open return '+str(wave_result),oem.reg_read(UC_ARM_REG_PC)==0x7efff0 and oem.reg_read(UC_ARM_REG_R0)==0 and wave_calls==[(1,expected_format[:16]+b'\x12\0')])
report={'passed':True,'compiledARM':True,'caseCount':len(cases),'cases':cases,
 'scope':'Production PCM owner with simulated wave APIs and callbacks. Original audioout DLL open executes to verify device/PCM format and ignored waveOutOpen error. Zero PCM cbSize is Homebrew policy. No native wave driver, physical audio, SpeechPAK initialization or main-controller integration proof.',
 'sourceFilesSHA256':{name:hashlib.sha256((HERE/name).read_bytes()).hexdigest() for name in ('runtime/pcm-ce.c','runtime/pcm-out.c','runtime/pcm-out.h','runtime/speech-use.h','runtime/protocol.h','validate-pcm-out.py')},
 'originalAudioOutSHA256':hashlib.sha256(audio.read_bytes()).hexdigest(),'physicalHardwareTested':False,'controllerIntegrated':False,'nativeWaveDriverTested':False}
(HERE.parent/'GMarket-replacement-v1-candidate/pcm-out-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','compiledARM','caseCount','scope')},indent=2))

