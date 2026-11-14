"""Compiled ARM speech service callbacks, with fixture persistence boundaries."""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import *
import pefile
B=HERE/'build/speech-services-tests';B.mkdir(parents=True,exist_ok=True)
(B/'harness.c').write_text(r'''
#include "../../runtime/speech-services.c"
GM_SPEECH_SERVICES state;GM_SPEECH_ASSETS assets;GM_U32 fault,allocs,frees,stores,slot,size,table[7];
GM_U8 pool[16][64],input[16]={1,2,3,4},original[2][2]={{9,8},{7,6}},committed[64];
char key[512]="/DiskA/model.bin";void*out;
void*A(GM_U32 n){if(fault==8||n>64||allocs>=16)return 0;return pool[allocs++];}
GM_U32 F(void*p){frees++;return fault==3?GM_UNKNOWN:GM_OK;}
GM_U32 Store(GM_U32 s,const void*p,GM_U32 n){GM_U32 i;stores++;slot=s;size=n;for(i=0;i<n&&i<64;i++)committed[i]=((const GM_U8*)p)[i];return fault==1?GM_REJECTED:fault==2?GM_UNKNOWN:GM_OK;}
GM_U32 Load(const char*k,void**p,GM_U32*n){GM_U32 i;if(fault==4)return GM_UNAVAILABLE;if(fault==6)return GM_UNKNOWN;*p=A(4);*n=fault==7?GM_SERVICE_LIMIT+1:4;if(!*p)return GM_REJECTED;for(i=0;i<4;i++)((GM_U8*)*p)[i]=i+17;return fault==5?GM_REJECTED:GM_OK;}
GM_U32 Cache(const char*k,const void*p,GM_U32 n){return Store(2,p,n);}
GM_SPEECH_SERVICE_API api={A,F,Store,Load,Cache};
void Entry(void){GM_U32 i;gm_speech_services_init(&state);gm_services_zero(&assets,sizeof assets);assets.phase=GM_ASSETS_READY;assets.pinned=1;for(i=0;i<2;i++){assets.items[i+4].data=original[i];assets.items[i+4].bytes=2;}fault=allocs=frees=stores=0;out=(void*)0xabcdef;}
GM_U32 Begin(void){return gm_speech_services_begin(&state,&assets,&api);}
GM_U32 Profile(GM_U32 which,GM_U32 reset,GM_U32 n){return which?gm_service_dsm(&state,55,reset,input,n):gm_service_profile(&state,55,reset,input,n);}
GM_U32 Get(void){return gm_service_cache_get(&state,key,&out);}
GM_U32 Put(GM_U32 total,GM_U32 first,GM_U32 n,GM_U32 offset){return gm_service_cache_put(&state,key,total,first,n,input+offset);}
GM_U32 Release(void){return gm_service_cache_release(&state);}
GM_U32 Clear(void){return gm_speech_services_clear(&state);}
GM_U32 Table(void){return gm_speech_services_table(&state,table);}
void Fault(GM_U32 f){fault=f;}
void Unpin(void){assets.pinned=0;}
GM_U32 Unknown(void){return state.unknown;}
GM_U32 Cause(void){return state.cause_error;}
GM_U32 Pending(void){return (GM_U32)state.pending;}
GM_U32 Read(void){return (GM_U32)state.read_data;}
GM_U32 Write(void){return (GM_U32)state.write_data;}
GM_U32 Bytes(GM_U32 i){return state.profile_bytes[i];}
GM_U32 Out(void){return (GM_U32)out;}
''')
(B/'layout.ld').write_text('ENTRY(Entry)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
def run(args):
 p=subprocess.run(args,capture_output=True,text=True);assert p.returncode==0,p.stdout+p.stderr
run([str(zig),'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O0','-fshort-wchar','-ffreestanding','-fno-builtin','-c',str(B/'harness.c'),'-o',str(B/'harness.o')])
run([str(zig),'build-exe',str(B/'harness.o'),'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',str(B/'layout.ld'),'-fentry=Entry','-femit-bin='+str(B/'harness.elf')])
with (B/'harness.elf').open('rb') as f:
 e=ELFFile(f);sections=[(s['sh_addr'],s.data()) for s in e.iter_sections() if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS'];symbols={s.name:s['st_value'] for s in e.get_section_by_name('.symtab').iter_symbols()}
cpu=Uc(UC_ARCH_ARM,UC_MODE_ARM);cpu.mem_map(0x10000,0x80000);cpu.mem_map(0x700000,0x20000)
for a,d in sections:cpu.mem_write(a,d)
regs=(UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)
def call(name,*args):
 for reg,arg in zip(regs,args):cpu.reg_write(reg,arg&0xffffffff)
 cpu.reg_write(UC_ARM_REG_SP,0x71fff0);cpu.reg_write(UC_ARM_REG_LR,0x8fff0);cpu.emu_start(symbols[name],0x8fff0,count=1000000)
 assert cpu.reg_read(UC_ARM_REG_PC)==0x8fff0,name
 return cpu.reg_read(UC_ARM_REG_R0)
def value(name):return struct.unpack('<I',cpu.mem_read(symbols[name],4))[0]
def data(name,n):return bytes(cpu.mem_read(symbols[name],n))
def key(s):cpu.mem_write(symbols['key'],s.encode()+b'\0')
cases=[]
def check(name,ok):
 assert ok,name
 cases.append(name)
for which in (0,1):
 for reset in (0,1,5):
  call('Entry');call('Begin');key('/DiskA/model.bin')
  check('profile append/reset '+str((which,reset)),call('Profile',which,reset,4)==0 and value('slot')==which and data('committed',value('size'))==(b'\x01\x02\x03\x04' if reset else (b'\x09\x08' if not which else b'\x07\x06')+b'\x01\x02\x03\x04'))
  check('profile baseline unchanged '+str((which,reset)),data('original',4)==b'\x09\x08\x07\x06')
  check('profile second append uses confirmed version '+str((which,reset)),call('Profile',which,0,2)==0 and call('Bytes',which)==(6 if reset else 8))
  check('pinned assets block service cleanup '+str((which,reset)),call('Clear')==4)
  call('Unpin');check('confirmed profile cleanup '+str((which,reset)),call('Clear')==0)
call('Entry');call('Begin');check('zero profile noop',call('Profile',0,0,0)==0 and value('stores')==0)
check('profile bound no allocation',call('Profile',0,1,0xffffffff)==1 and value('allocs')==0)
for fault in (1,2,8):
 call('Entry');call('Begin');call('Fault',fault)
 check('profile persistence failure '+str(fault),call('Profile',0,1,4)==1 and call('Bytes',0)==2)
 check('profile unknown classification '+str(fault),call('Unknown')==(fault==2))
 before=value('stores');check('failed profile cannot overwrite pending '+str(fault),call('Profile',0,1,4)==1 and value('stores')==before)
 call('Fault',0);call('Unpin');check('profile cleanup outcome '+str(fault),call('Clear')==(7 if fault==2 else 0))
call('Entry');call('Begin');key('/DiskA/model.bin')
check('borrow cache',call('Get')==0 and data('pool',4)==bytes(range(17,21)))
ptr=call('Out');check('cache borrower cannot be overwritten',call('Get')==1 and call('Out')==ptr and call('Clear')==4 and value('allocs')==1)
check('cache release confirmed',call('Release')==0 and call('Read')==0)
call('Unpin');check('cache final cleanup',call('Clear')==0)
for fault in (4,5,6,7):
 call('Entry');call('Begin');key('/DiskA/model.bin');call('Fault',fault)
 r=call('Get');check('cache load result '+str(fault),r==(0 if fault==4 else 1))
 check('cache output miss vs failed outcome '+str(fault),call('Out')==(0 if fault==4 else 0xabcdef))
 if fault in (5,7):check('failed loaded cache cannot be overwritten '+str(fault),call('Get')==1 and value('allocs')==1)
 call('Fault',0);call('Unpin');check('cache load cleanup '+str(fault),call('Clear')==(7 if fault==6 else 0))
for chunks in ((4,),(1,1,2),(2,2)):
 call('Entry');call('Begin');key('/DiskA/model.bin');offset=0
 for j,n in enumerate(chunks):
  check('cache chunk accepted '+str((chunks,j)),call('Put',4,j==0,n,offset)==0)
  offset+=n;check('no premature cache commit '+str((chunks,j)),value('stores')==(offset==4))
 check('complete copied cache bytes '+str(chunks),data('committed',4)==b'\x01\x02\x03\x04' and call('Write')==0)
 call('Unpin');call('Clear')
for invalid in ('relative','/DiskA/../bad','/DiskA/./bad','/DiskA/bad:stream','/DiskA/*','/'+'a'*239):
 call('Entry');call('Begin');key(invalid)
 check('invalid logical key '+invalid[:24],call('Put',4,1,4,0)==1 and call('Get')==1 and value('allocs')==0)
call('Entry');call('Begin');key('/DiskA/model.bin');check('first partial cache accepted',call('Put',4,1,2,0)==0)
r=call('Put',4,1,2,0)
check('cache cannot restart live transaction',r==1 and value('allocs')==1)
key('/DiskA/other.bin');check('cache chunks cannot change key',call('Put',4,0,2,2)==1 and value('stores')==0)
key('/DiskA/model.bin');check('cache chunks cannot change total',call('Put',5,0,2,2)==1 and value('stores')==0)
check('cache chunks cannot overrun',call('Put',4,0,3,1)==1 and value('stores')==0)
check('transaction resumes exact remainder',call('Put',4,0,2,2)==0 and value('stores')==1)
for fault in (1,2,3):
 call('Entry');call('Begin');key('/DiskA/model.bin');call('Fault',fault)
 check('cache store/release failure '+str(fault),call('Put',4,1,4,0)==1 and call('Write')!=0)
 call('Fault',0);call('Unpin');check('cache failed transaction cleanup '+str(fault),call('Clear')==(0 if fault==1 else 7))
call('Entry');call('Begin');check('actual 28-byte callback table',call('Table')==0 and struct.unpack('<7I',data('table',28))==tuple([28,symbols['state']]+[symbols[n] for n in ('gm_service_dsm','gm_service_profile','gm_service_cache_get','gm_service_cache_put','gm_service_cache_release')]))
# Execute original profile/DSM callbacks to recover real modes and payload args.
voice=ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/HGAVoiceHandler.exe';pe=pefile.PE(str(voice));im=pe.get_memory_mapped_image();base=pe.OPTIONAL_HEADER.ImageBase
o=Uc(UC_ARCH_ARM,UC_MODE_ARM);o.mem_map(base,(len(im)+4095)&~4095);o.mem_write(base,im);o.mem_map(0x700000,0x20000)
observed=[]
def hook(u,pc,size,unused):
 a,b,c,d=[u.reg_read(r) for r in regs]
 if pc==0x4963c:u.mem_write(a,b'/DiskA/model.bin.ddg2pcash\0');result=25
 elif pc==0x49328:observed.append(('open',a,bytes(u.mem_read(b,4)).split(b'\0')[0].decode()));result=77
 elif pc==0x495ac:observed.append(('write',a,b,c,d));result=c
 elif pc in (0x4959c,0x49308):observed.append(('flush' if pc==0x4959c else 'close',a));result=0
 elif pc==0x49444:result=0
 elif pc==0x42f64:u.mem_write(b,struct.pack('<I',0x700400));u.mem_write(c,struct.pack('<I',4));result=0
 elif pc==0x495cc:observed.append(('free',a));result=0
 else:return
 u.reg_write(UC_ARM_REG_R0,result);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
o.hook_add(UC_HOOK_CODE,hook)
for function,which in ((0x47e6c,0),(0x480ec,1)):
 for reset in (0,1,5):
  observed.clear();o.mem_write(0x700000,struct.pack('<II',0x700100,0x700200));o.mem_write(0x700300,b'\x01\x02\x03\x04');o.mem_write(0x71f000,struct.pack('<I',4))
  for r,v in zip(regs,(0x700000,55,reset,0x700300)):o.reg_write(r,v)
  o.reg_write(UC_ARM_REG_SP,0x71f000);o.reg_write(UC_ARM_REG_LR,0x71fff0);o.emu_start(function,0x71fff0,count=10000)
  check('original callback reset/append ABI '+str((which,reset)),o.reg_read(UC_ARM_REG_PC)==0x71fff0 and observed==[('open',0x700100+which*0x100,'wbc' if reset else 'abc'),('write',0x700300,1,4,77),('flush',77),('close',77)])
for chunks in ((4,),(1,1,2),(2,2)):
 observed.clear();o.mem_write(0x700100,b'/DiskA/model.bin\0');o.mem_write(0x700300,b'\x01\x02\x03\x04');offset=0
 for j,n in enumerate(chunks):
  o.mem_write(0x71f000,struct.pack('<II',n,0x700300+offset))
  for r,v in zip(regs,(0x700000,0x700100,4,j==0)):o.reg_write(r,v)
  o.reg_write(UC_ARM_REG_SP,0x71f000);o.reg_write(UC_ARM_REG_LR,0x71fff0);o.emu_start(0x47fb8,0x71fff0,count=10000);offset+=n
  check('original cache chunk ABI '+str((chunks,j)),o.reg_read(UC_ARM_REG_PC)==0x71fff0 and [v for v in observed if v[0]=='write'][-1]==('write',0x700300+offset-n,1,n,77))
  check('original cache finishes only at total '+str((chunks,j)),len([v for v in observed if v[0]=='close'])==(offset==4))
observed.clear();o.mem_write(0x700400,bytes(range(17,21)));o.mem_write(0x700500,struct.pack('<I',0xabcdef))
for r,v in zip(regs,(0x700000,0x700100,0x700500)):o.reg_write(r,v)
o.reg_write(UC_ARM_REG_SP,0x71f000);o.reg_write(UC_ARM_REG_LR,0x71fff0);o.emu_start(0x47f08,0x71fff0,count=10000)
check('original cache borrow pointer ABI',o.reg_read(UC_ARM_REG_PC)==0x71fff0 and struct.unpack('<I',o.mem_read(0x700500,4))[0]==0x700400)
o.reg_write(UC_ARM_REG_SP,0x71f000);o.reg_write(UC_ARM_REG_LR,0x71fff0);o.emu_start(0x4809c,0x71fff0,count=10000)
check('original cache release frees once',o.reg_read(UC_ARM_REG_PC)==0x71fff0 and observed==[('free',0x700400)])
o.reg_write(UC_ARM_REG_SP,0x71f000);o.reg_write(UC_ARM_REG_LR,0x71fff0);o.emu_start(0x4809c,0x71fff0,count=10000)
check('original cache release idempotent',observed==[('free',0x700400)])
report={'passed':True,'compiledARM':True,'caseCount':len(cases),'cases':cases,
 'scope':'Maintained service callbacks with fixture allocators/profile/cache persistence. Actual original ARM profile/DSM and cache-chunk callbacks verify reset/append modes, payload arguments and completion at declared total. No native storage adapter, engine callback execution, synthesis or physical readiness proof.',
 'sourceFilesSHA256':{n:hashlib.sha256((HERE/n).read_bytes()).hexdigest() for n in ('runtime/speech-services.c','runtime/speech-services.h','runtime/speech-engine.h','runtime/speech-assets.h','runtime/protocol.h','validate-speech-services.py')},
 'originalVoiceSHA256':hashlib.sha256(voice.read_bytes()).hexdigest(),'controllerIntegrated':False,'physicalHardwareTested':False,'nativeEngineInitialized':False}
(HERE.parent/'GMarket-replacement-v1-candidate/speech-services-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','caseCount','scope')},indent=2))
