"""ARM retained DLL ownership tests. Native loader coverage is separate."""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import *
import pefile
B=HERE/'build/speech-library-tests';B.mkdir(parents=True,exist_ok=True)
(B/'harness.c').write_text(r'''
#include "../../runtime/speech-library.c"
GM_SPEECH_LIBRARY library;GM_SPEECH_ENGINE owner;GM_U32 fail,missing,error,loads,lookups,frees,names[10];
void*LoadLibraryW(const unsigned short*p){loads++;return fail==1?0:(void*)77;}
void*GetProcAddressW(void*m,const unsigned short*n){GM_U32 i=lookups++;if(m!=(void*)77)return 0;names[i%10]=(GM_U32)n;return missing==i+1?0:(void*)(0x40000+i*4);}
int FreeLibrary(void*m){frees++;return (fail==2||fail==3)?0:m==(void*)77;}
GM_U32 GetLastError(void){return error;}
void Entry(void){gm_library_zero(&owner,sizeof owner);gm_speech_library_init(&library);fail=missing=loads=lookups=frees=0;error=31;}
GM_U32 Open(void){return gm_speech_library_open(&library,&owner,GM_LIBRARY_W("\\DiskA\\Application\\ASR\\Nuance\\SpeechPAK\\speechpak_hyundai_api.dll"));}
GM_U32 Close(void){return gm_speech_library_close(&library);}
GM_U32 Phase(void){return library.phase;}
GM_U32 Error(void){return library.error;}
GM_U32 Cause(void){return library.cause_error;}
GM_U32 Module(void){return (GM_U32)library.module;}
void Fault(GM_U32 f,GM_U32 m,GM_U32 e){fail=f;missing=m;error=e;}
void Owner(GM_U32 i){if(i==0)owner.phase=GM_ENGINE_STARTING;if(i==1)owner.phase=GM_ENGINE_READY;if(i==2)owner.phase=GM_ENGINE_UNKNOWN;if(i==3)owner.root=1;if(i==4)owner.plain=1;if(i==5)owner.ppl=1;if(i==6)owner.vad=1;if(i==7)owner.vde=1;if(i==8)owner.cnc=1;if(i==9)owner.orphaned=1;if(i==10)owner.assets=(void*)1;}
GM_U32 Api(GM_U32 i){return ((GM_U32*)&library.api)[i];}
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
def wide(a):
 out=[]
 for i in range(260):
  n=struct.unpack('<H',cpu.mem_read(a+i*2,2))[0]
  if not n:return ''.join(out)
  out.append(chr(n))
 raise AssertionError('unterminated')
cases=[]
def check(name,ok):
 assert ok,name
 cases.append(name)
call('Entry');check('complete export binding',call('Open')==0 and call('Phase')==1 and call('Module')==77 and value('lookups')==10)
names=[wide(struct.unpack('<I',cpu.mem_read(symbols['names']+i*4,4))[0]) for i in range(10)]
dll=ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/speechpak_hyundai_api.dll';pe=pefile.PE(str(dll));exports={e.name.decode() for e in pe.DIRECTORY_ENTRY_EXPORT.symbols if e.name}
check('exact original exports exist',len(set(names))==10 and all(n in exports for n in names))
for i in range(10):check('correct API slot '+str(i),call('Api',i)==0x40000+i*4)
check('singleton no second DLL load',call('Open')==4 and value('loads')==1)
check('normal unload clears bindings',call('Close')==0 and call('Module')==0 and all(call('Api',i)==0 for i in range(10)))
check('idempotent unload',call('Close')==0 and value('frees')==1)
for i in range(11):
 call('Entry');call('Owner',i);check('live owner refuses bind '+str(i),call('Open')==4 and value('loads')==0)
 call('Entry');call('Open');call('Owner',i);check('live owner refuses unload '+str(i),call('Close')==4 and value('frees')==0 and call('Module')==77)
for missing in range(1,11):
 call('Entry');call('Fault',0,missing,31)
 check('missing export no partial publication '+str(missing),call('Open')==2 and call('Module')==0 and call('Error')==127 and all(call('Api',i)==0 for i in range(10)) and value('frees')==1)
 call('Entry');call('Fault',2,missing,31)
 check('failed missing-export cleanup unknown '+str(missing),call('Open')==7 and call('Module')==77 and call('Phase')==2 and call('Cause')==127)
 check('unknown module no retry '+str(missing),call('Open')==4 and call('Close')==7 and value('frees')==1)
for error in (0,2,31,126):
 call('Entry');call('Fault',1,0,error)
 check('load failure '+str(error),call('Open')==2 and call('Module')==0 and call('Error')==(error or 13) and value('lookups')==0)
 call('Entry');call('Open');call('Fault',3,0,error)
 check('unload uncertainty retains bindings '+str(error),call('Close')==7 and call('Module')==77 and call('Error')==(error or 13) and call('Api',0)==0x40000)
 check('unload failure no retry '+str(error),call('Close')==7 and value('frees')==1)
report={'passed':True,'compiledARM':True,'caseCount':len(cases),'cases':cases,'exports':names,
 'scope':'Compiled native binding with fixture loader APIs, complete exports, missing exports, load/unload failures and engine lifetime guards. Original DLL export names are inspected. Native DLL loading and engine initialization are not exercised by this ARM harness.',
 'sourceFilesSHA256':{n:hashlib.sha256((HERE/n).read_bytes()).hexdigest() for n in ('runtime/speech-library.c','runtime/speech-library.h','runtime/speech-engine.h','runtime/speech-assets.h','runtime/protocol.h','validate-speech-library.py')},
 'originalDLLSHA256':hashlib.sha256(dll.read_bytes()).hexdigest(),'controllerIntegrated':False,'physicalHardwareTested':False,'nativeEngineInitialized':False}
(OUT:=HERE.parent/'GMarket-replacement-v1-candidate').joinpath('speech-library-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','caseCount','scope')},indent=2))
