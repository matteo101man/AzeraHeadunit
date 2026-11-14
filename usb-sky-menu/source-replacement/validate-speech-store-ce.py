"""Production CE namespace enumeration and quota arithmetic in compiled ARM."""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import *
B=HERE/'build/speech-store-ce-tests';B.mkdir(parents=True,exist_ok=True)
(B/'harness.c').write_text(r'''
#include "../../runtime/speech-store-ce.c"
GM_U32 scenario,index,last_error,opens,closes,last,any;
void Fill(void*entry){GM_U8*p=entry;unsigned short*w=(void*)(p+40);const char*name=index%2?"1234567890ABCDEF-00000002.bin":"1234567890ABCDEF-00000001.stage";GM_U32 i;
 *(GM_U32*)p=0;*(GM_U32*)(p+28)=0;for(i=0;name[i];i++)w[i]=name[i];w[i]=0;
 *(GM_U32*)(p+32)=index%2?8192:1;
 if(scenario==1)w[0]='X';if(scenario==2)*(GM_U32*)p=16;if(scenario==3)*(GM_U32*)(p+28)=1;
 if(scenario==4)*(GM_U32*)(p+32)=0xfffff000u;
 if(scenario==11)w[24]='0';if(scenario==12)w[25]='x';
}
void*FindFirstFileW(const unsigned short*p,void*out){opens++;index=0;if(scenario==5||scenario==6||scenario==9||scenario==14){last_error=scenario==5?2:scenario==6?3:scenario==9?18:0;return (void*)0xffffffffu;}if(scenario==13)return 0;Fill(out);return (void*)19;}
int FindNextFileW(void*h,void*out){index++;if(scenario==7){last_error=5;return 0;}if(index>=(scenario==10?4096:2)){last_error=18;return 0;}Fill(out);return 1;}
int FindClose(void*h){closes++;return scenario==8?0:1;}
GM_U32 GetLastError(void){return last_error;}
GM_U32 GetFileAttributesW(const unsigned short*p){return 16;}
int CreateDirectoryW(const unsigned short*p,void*c){return 1;}
void*CreateFileW(const unsigned short*p,GM_U32 a,GM_U32 s,void*c,GM_U32 m,GM_U32 f,void*t){return (void*)0xffffffffu;}
int ReadFile(void*h,void*p,GM_U32 n,GM_U32*g,void*c){return 0;}
int WriteFile(void*h,const void*p,GM_U32 n,GM_U32*g,void*c){return 0;}
int FlushFileBuffers(void*h){return 0;}int CloseHandle(void*h){return 0;}
int MoveFileW(const unsigned short*a,const unsigned short*b){return 0;}
void*LocalAlloc(GM_U32 flags,GM_U32 n){return 0;}void*LocalFree(void*p){return p;}
void Entry(void){scenario=index=last_error=opens=closes=last=any=0;gm_store_ce_context.enumeration=0;gm_store_ce_context.last_error=0;}
void Scenario(GM_U32 s){scenario=s;}
GM_U32 Reserve(GM_U32 n){return gm_store_ce_reserve(&gm_store_ce_context,n);}
GM_U32 Scan(void){return gm_store_ce_scan(&gm_store_ce_context,"1234567890ABCDEF-",&last,&any);}
GM_U32 Enumeration(void){return (GM_U32)gm_store_ce_context.enumeration;}
''')
(B/'layout.ld').write_text('ENTRY(Entry)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
def run(args):
 r=subprocess.run(args,capture_output=True,text=True);assert r.returncode==0,r.stdout+r.stderr
run([str(zig),'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O0','-fshort-wchar','-ffreestanding','-fno-builtin','-c',str(B/'harness.c'),'-o',str(B/'harness.o')])
run([str(zig),'build-exe',str(B/'harness.o'),'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',str(B/'layout.ld'),'-fentry=Entry','-femit-bin='+str(B/'harness.elf')])
with (B/'harness.elf').open('rb') as f:
 e=ELFFile(f);sections=[(s['sh_addr'],s.data()) for s in e.iter_sections() if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS'];symbols={s.name:s['st_value'] for s in e.get_section_by_name('.symtab').iter_symbols()}
cpu=Uc(UC_ARCH_ARM,UC_MODE_ARM);cpu.mem_map(0x10000,0x100000);cpu.mem_map(0x700000,0x20000)
for a,d in sections:cpu.mem_write(a,d)
def call(name,arg=0):
 cpu.reg_write(UC_ARM_REG_R0,arg);cpu.reg_write(UC_ARM_REG_SP,0x71fff0);cpu.reg_write(UC_ARM_REG_LR,0x10fff0);cpu.emu_start(symbols[name],0x10fff0,count=80000000)
 assert cpu.reg_read(UC_ARM_REG_PC)==0x10fff0,(name,hex(cpu.reg_read(UC_ARM_REG_PC)),value('scenario'),value('index'),hex(cpu.reg_read(UC_ARM_REG_SP)))
 return cpu.reg_read(UC_ARM_REG_R0)
def value(name):return struct.unpack('<I',cpu.mem_read(symbols[name],4))[0]
cases=[]
def check(name,ok):
 assert ok,name;cases.append(name)
budget=64*1024*1024
call('Entry');check('normal rounded reservation',call('Reserve',4)==0 and value('opens')==1 and value('closes')==1 and not call('Enumeration'))
call('Entry');check('budget equality allowed',call('Reserve',budget-12288)==0)
call('Entry');check('rounded boundary overrun refused',call('Reserve',budget-12287)==8)
call('Entry');check('candidate exceeds budget before enumeration',call('Reserve',budget+1)==8 and value('opens')==0)
call('Entry');check('native generation selection',call('Scan')==0 and value('last')==2 and value('any')==2)
for scenario in (1,2,3,4,6,7,10,12,14):
 call('Entry');call('Scenario',scenario)
 check('namespace fault '+str(scenario),call('Reserve',4)==8 and not call('Enumeration'))
for scenario in (5,9):
 call('Entry');call('Scenario',scenario);check('empty enumeration '+str(scenario),call('Reserve',4)==0 and value('closes')==0)
for operation in ('Reserve','Scan'):
 call('Entry');call('Scenario',8);check('enumeration close failure retains handle '+operation,call(operation,4)==7 and call('Enumeration')==19)
 call('Entry');call('Scenario',13);check('successful null enumeration is unknown '+operation,call(operation,4)==7)
for scenario in (1,2,6,7,11,12,14):
 call('Entry');call('Scenario',scenario);check('malformed namespace scan '+str(scenario),call('Scan')==8 and not call('Enumeration'))
report={'passed':True,'compiledARM':True,'caseCount':len(cases),'cases':cases,
 'scope':'Production CE namespace parsing, 64 MiB budget arithmetic rounded to 4 KiB, entry bounds and enumeration failure ownership in compiled ARM with fixture find APIs. Actual native file IO is covered separately. Physical allocation granularity and power-loss durability remain unverified.',
 'sourceFilesSHA256':{n:hashlib.sha256((HERE/n).read_bytes()).hexdigest() for n in ('runtime/speech-store.c','runtime/speech-store.h','runtime/speech-store-ce.c','runtime/speech-services.h','runtime/speech-engine.h','runtime/speech-assets.h','runtime/protocol.h','validate-speech-store-ce.py')},
 'controllerIntegrated':False,'physicalHardwareTested':False}
(HERE.parent/'GMarket-replacement-v1-candidate/speech-store-ce-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','caseCount','scope')},indent=2))
