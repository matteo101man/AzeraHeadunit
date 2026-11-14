"""Production ARM backend fault fixtures; native ROM test is separate."""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR
BUILD=HERE/'build/mim-tests';BUILD.mkdir(parents=True,exist_ok=True)
(BUILD/'harness.c').write_text('''#include "../../runtime/core.c"
#include "../../runtime/mim.c"
GM_MIM link;
GM_U32 flags,mutexes,closed,port_closes,releases,reads,stop_set,reader_done,actual,length;
GM_U8 packet[257];
GM_MH CreateMutexW(void*a,int b,const GM_MW*c){(void)a;(void)b;(void)c;return (GM_MH)(++mutexes+10);}
GM_MH CreateEventW(void*a,int b,int c,const GM_MW*d){(void)a;(void)b;(void)c;(void)d;return (GM_MH)13;}
GM_MH CreateThread(void*a,GM_U32 b,GM_U32(*c)(void*),void*d,GM_U32 e,GM_U32*f){(void)a;(void)b;(void)c;(void)d;(void)e;(void)f;return flags&4?0:(GM_MH)14;}
GM_MH CreateFileW(const GM_MW*a,GM_U32 b,GM_U32 c,void*d,GM_U32 e,GM_U32 f,GM_MH g){(void)a;(void)b;(void)c;(void)d;(void)e;(void)f;(void)g;return flags&1?(GM_MH)0xffffffffu:(GM_MH)100;}
GM_U32 WaitForSingleObject(GM_MH h,GM_U32 ms){
 if(h==(GM_MH)11&&flags&2)return 258;
 if(h==(GM_MH)13)return stop_set?0:258;
 if(h==(GM_MH)14)return flags&8?258:(reader_done||ms?0:258);
 return 0;
}
int ReleaseMutex(GM_MH h){(void)h;releases++;return 1;}
int EventModify(GM_MH h,GM_U32 v){if(h==(GM_MH)13&&v==3)stop_set=1;return 1;}
int CloseHandle(GM_MH h){if(h==(GM_MH)100){port_closes++;if(flags&16)return 0;}closed++;return 1;}
GM_U32 GetLastError(void){return 1234;}
int ReadFile(GM_MH h,void*p,GM_U32 n,GM_U32*out,void*x){GM_U8*b=p;(void)h;(void)n;(void)x;reads++;
 if(flags&32){*out=0;return 0;}
 if(flags&64){*out=0;return 1;}
 if(flags&128){b[0]=0xd0;b[1]=0;*out=2;return 1;}
 if(!(flags&256)&&reads>2){stop_set=1;*out=0;return 0;}
 if(reads==1&&!(flags&256)){b[0]=0xd0;b[1]=2;*out=2;}
 else if(reads==2&&!(flags&256)){b[0]=0xb1;b[1]=23;*out=2;}
 else {b[0]=0xd0;b[1]=2;b[2]=0xb1;b[3]=23;*out=4;}
 return 1;
}
int WriteFile(GM_MH h,const void*p,GM_U32 n,GM_U32*out,void*x){(void)h;(void)p;(void)x;*out=flags&512?n-1:n;return !(flags&1024);}
void Entry(void){gm_mim_zero(&link);flags=mutexes=closed=port_closes=releases=reads=stop_set=reader_done=0;}
GM_U32 Open(void){return gm_mim_open(&link);}
GM_U32 Start(void){return gm_mim_start(&link);}
GM_U32 Reader(void){GM_U32 r=gm_mim_reader(&link);reader_done=1;return r;}
GM_U32 Take(void){return gm_mim_take(&link,packet,&length);}
GM_U32 Write(GM_U32 n){return gm_mim_write(&link,packet,n,&actual);}
GM_U32 Close(void){return gm_mim_close(&link);}
GM_U32 Fault(void){return link.fault;}
GM_U32 Error(void){return link.error;}
GM_U32 Count(void){return link.count;}
GM_U32 Retained(void){return !!link.port+!!link.reader+!!link.owner+!!link.lock+!!link.stop;}
''')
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
def call(name,*args):
 for reg,arg in zip((UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3),args):cpu.reg_write(reg,arg&0xffffffff)
 cpu.reg_write(UC_ARM_REG_SP,0x71ef00);cpu.reg_write(UC_ARM_REG_LR,0x8fff0)
 cpu.emu_start(symbols[name],0x8fff0,count=200000);return cpu.reg_read(UC_ARM_REG_R0)
def flag(value):cpu.mem_write(symbols['flags'],struct.pack('<I',value))
def scalar(name):return struct.unpack('<I',cpu.mem_read(symbols[name],4))[0]
cases=[]
def check(name,condition):
 if not condition:raise AssertionError(name)
 cases.append({'name':name,'passed':True})
for flags in (1,2):
 call('Entry');flag(flags);check('failed or duplicate owner open '+str(flags),call('Open')==0 and call('Retained')==0)
call('Entry');check('open acquires context',call('Open')==1 and call('Retained')==4)
check('cannot reset live context',call('Open')==0)
flag(4);check('failed reader creation remains closable',call('Start')==0 and call('Close')==0 and call('Retained')==0)
call('Entry');call('Open');call('Start');check('split reads assembled',call('Reader')==0 and call('Count')==1 and call('Fault')==0)
check('completed packet copied exactly',call('Take')==0 and scalar('length')==4 and bytes(cpu.mem_read(symbols['packet'],4))==bytes([0xd0,2,0xb1,23]))
cpu.mem_write(symbols['stop_set'],struct.pack('<I',0))
# A completed reader with no requested shutdown is an unexpected failure.
check('unexpected reader exit is not reported live',call('Take')==7)
check('normal close releases resources',call('Close')==0 and call('Retained')==0)
for flags,expected in ((32,1),(64,1),(128,2),(256,2)):
 call('Entry');flag(flags);call('Open');call('Start')
 check('reader fails closed '+str(flags),call('Reader')==expected and call('Fault')==1 and call('Take')==7)
 check('failure close cleans context '+str(flags),call('Close')==0 and call('Retained')==0)
call('Entry');call('Open');call('Start');flag(16)
check('failed port close retains live handles',call('Close')==7 and call('Retained')==5 and call('Open')==0)
flag(0);check('explicit close retry retains until complete',call('Close')==0 and call('Retained')==0)
call('Entry');call('Open');call('Start');flag(8)
check('failed join retains context without killing reader',call('Close')==7 and call('Retained')==4 and call('Open')==0 and call('Error')==1460)
flag(0);check('later joined close releases context',call('Close')==0 and call('Retained')==0)
for flags,expected in ((0,5),(512,7),(1024,7)):
 call('Entry');flag(flags);call('Open');cpu.mem_write(symbols['packet'],bytes([0xe0,1,3]))
 check('write submission outcome '+str(flags),call('Write',3)==expected)
 if flags:check('failed write classifies actual outcome '+str(flags),call('Error')==(13 if flags==512 else 1234))
 call('Close')
call('Entry');call('Open');cpu.mem_write(symbols['packet'],bytes([0xe0,0,3]));check('invalid packet cannot reach driver',call('Write',3)==3);call('Close')
report={'passed':True,'compiledARM':True,'caseCount':len(cases),'cases':cases,
 'scope':'Production MIM backend lifecycle, split receive, ring overrun, read/write faults and handle retention; CE API/thread scheduling simulated',
 'productionMimSHA256':hashlib.sha256((HERE/'runtime/mim.c').read_bytes()).hexdigest(),'physicalHardwareTested':False}
(HERE.parent/'GMarket-replacement-v1-candidate/mim-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','compiledARM','caseCount','scope')},indent=2))
