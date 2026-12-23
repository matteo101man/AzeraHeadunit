"""Execute the production clock editor as ARM; CE clock and drawing APIs are fixtures."""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
BUILD=HERE/'build/clock-ui-tests';BUILD.mkdir(parents=True,exist_ok=True)
digest=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
source_hashes={'ui/clock.c':digest(HERE/'ui/clock.c')};producer=digest(Path(__file__))
(BUILD/'harness.c').write_text(r'''
typedef void* H;typedef unsigned short W;typedef unsigned int U32;
#define L(s) ((const W*)L##s)
static int shape(H h,int a,int b,int c,int d,int e,int f,int g,int i,int j){return 0;}
static int label(H h,const W*s,int a,int b,int c,int d,int e,int f,int g){return 0;}
static int rgb(int a,int b,int c){return 0;}
static W*controller_number(W*p,int n){W tmp[12];int i=0;do{tmp[i++]=(W)('0'+n%10);n/=10;}while(n);while(i)*p++=tmp[--i];*p=0;return p;}
static W*controller_copy(W*p,const W*s){while((*p++=*s++)){}return p-1;}
static U32 GetLastError(void){return 5;}
static int gm_clock_format24=1;
static int gm_clock_display_hour(int hour){return hour;}
static const W*gm_clock_period(int hour){return L("");}
#define gm_status_label label   /* scene.c helper; these harnesses compile the page alone */
static int gm_puffy_button(){return 0;}   /* drawing helper stand-in (pixels are not checked here) */
static int gm_action_caption(H dc,const W*t,int x,int y,int w,int h,int e){(void)dc;(void)t;(void)x;(void)y;(void)w;(void)h;(void)e;return 0;}   /* action-icons.c helper */
#include "../../ui/clock.c"
static void gm_clock_save(void){}   /* clock-keep.c writes clock.txt after a set; not part of this page test */
GM_CLOCK_TIME clock_now,forced_readback,requested;
U32 writes,reads,fail,force_readback;
void GetLocalTime(GM_CLOCK_TIME*p){reads++;*p=force_readback&&writes?forced_readback:clock_now;}
int SetLocalTime(const GM_CLOCK_TIME*p){writes++;requested=*p;if(fail)return 0;clock_now=*p;return 1;}
void Entry(void){writes=reads=fail=force_readback=0;gm_clock_dirty=gm_clock_result=gm_clock_error=gm_clock_unavailable=0;}
void Open(void){gm_clock_open();}
int Tap(int x,int y){return gm_clock_tap(x,y);}
void Draw(void){gm_clock_draw(0);}
int Match(void){return gm_clock_matches(&clock_now,&forced_readback);}
int Days(int year,int month){return gm_clock_days(year,month);}
int Valid(void){return gm_clock_valid(&clock_now);}
''')
(BUILD/'layout.ld').write_text('ENTRY(Entry)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
def run(args):
 r=subprocess.run(args,capture_output=True,text=True)
 if r.returncode:raise RuntimeError(r.stdout+r.stderr)
run([str(zig),'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O0','-fshort-wchar','-ffreestanding','-fno-builtin','-c',str(BUILD/'harness.c'),'-o',str(BUILD/'harness.o')])
run([str(zig),'build-exe',str(BUILD/'harness.o'),'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',str(BUILD/'layout.ld'),'-fentry=Entry','-femit-bin='+str(BUILD/'harness.elf')])
with (BUILD/'harness.elf').open('rb') as f:
 elf=ELFFile(f);sections=[(s['sh_addr'],s.data()) for s in elf.iter_sections() if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS'];symbols={s.name:s['st_value'] for s in elf.get_section_by_name('.symtab').iter_symbols()}
cpu=Uc(UC_ARCH_ARM,UC_MODE_ARM);cpu.mem_map(0x10000,0x80000);cpu.mem_map(0x700000,0x20000)
for a,data in sections:cpu.mem_write(a,data)
def call(name,*args):
 for reg,arg in zip((UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3),args):cpu.reg_write(reg,arg&0xffffffff)
 cpu.reg_write(UC_ARM_REG_SP,0x71ef00);cpu.reg_write(UC_ARM_REG_LR,0x71fff0);cpu.emu_start(symbols[name],0x71fff0,count=2000000)
 assert cpu.reg_read(UC_ARM_REG_PC)==0x71fff0,name+' did not return'
 return cpu.reg_read(UC_ARM_REG_R0)
def value(name):return struct.unpack('<I',cpu.mem_read(symbols[name],4))[0]
def setvalue(name,n):cpu.mem_write(symbols[name],struct.pack('<I',n))
def time(name):return struct.unpack('<8H',cpu.mem_read(symbols[name],16))
def settime(name,y,m,d,h=12,minute=34,second=56):cpu.mem_write(symbols[name],struct.pack('<8H',y,m,0,d,h,minute,second,0))
def begin(y=2024,m=2,d=29,h=12,minute=34,second=56):call('Entry');settime('clock_now',y,m,d,h,minute,second);call('Open')
cases=[]
def check(name,ok):
 if not ok:raise AssertionError(name)
 cases.append(name)
begin();original=time('clock_now');call('Tap',700,235)
check('editing minute never writes CE clock',value('writes')==0 and time('clock_now')==original and time('gm_clock_edit')[5]==35 and value('gm_clock_dirty')==1)
call('Draw');check('dirty draw retains pending edits',time('gm_clock_edit')[5]==35 and value('writes')==0)
call('Tap',585,335);check('cancel reload discards edits without writes',value('writes')==0 and time('gm_clock_edit')==original and value('gm_clock_dirty')==0)
settime('clock_now',2025,8,12);call('Draw');check('clean draw follows live system clock',time('gm_clock_edit')==time('clock_now'))
call('Tap',200,335);check('clean apply never writes',value('writes')==0)
for label,y,m,d,x,tap_y,expected in [('leap year clamp',2024,2,29,100,170,(2023,2,28)),('April clamp',2024,3,31,250,235,(2024,4,30)),('February clamp',2023,1,31,250,235,(2023,2,28)),('leap February clamp',2024,1,31,250,235,(2024,2,29)),('400 year leap',2000,2,28,400,235,(2000,2,29))]:
 begin(y,m,d);call('Tap',x,tap_y);t=time('gm_clock_edit');check(label,(t[0],t[1],t[3])==expected and value('writes')==0)
for field,x,start,expected in [('month',250,(2024,12,31,12,34),1),('hour',550,(2024,1,1,23,34),0),('minute',700,(2024,1,1,12,59),0)]:
 begin(*start);call('Tap',x,235);check(field+' wraps',time('gm_clock_edit')[{'month':1,'hour':4,'minute':5}[field]]==expected)
check('century calendar helper remains Gregorian',call('Days',2100,2)==28 and call('Days',2000,2)==29)
for year,y in [(2000,170),(2099,235)]:
 begin(year,1,1);call('Tap',100,y);check('year limit '+str(year),time('gm_clock_edit')[0]==year and value('gm_clock_dirty')==0)
begin();call('Tap',700,235);call('Tap',200,335)
check('explicit apply writes requested date and time',value('writes')==1 and time('requested')==time('clock_now') and time('requested')[5]==35)
check('apply resets seconds and milliseconds',time('requested')[6:]==(0,0))
check('apply verifies readback and clears dirty',value('gm_clock_result')==1 and value('gm_clock_dirty')==0 and time('gm_clock_edit')==time('clock_now'))
call('Tap',200,335);check('second clean apply does not replay write',value('writes')==1)
for advance in (1,2,3):
 begin();call('Tap',700,235);setvalue('force_readback',1);settime('forced_readback',2024,2,29,12,35,advance);call('Tap',200,335)
 check('apply forward readback '+str(advance)+' seconds',value('gm_clock_result')==(1 if advance<=2 else 2) and value('gm_clock_dirty')==(0 if advance<=2 else 1))
begin();original=time('clock_now');call('Tap',700,235);setvalue('fail',1);call('Tap',200,335)
check('API failure preserves original clock and edited snapshot',time('clock_now')==original and time('gm_clock_edit')[5]==35 and value('gm_clock_dirty')==1)
check('API failure exposes real error',value('gm_clock_result')==2 and value('gm_clock_error')==5)
begin();call('Tap',700,235);setvalue('force_readback',1);settime('forced_readback',2024,2,29,12,36,0);call('Tap',200,335)
check('successful write with mismatched readback remains failure',value('writes')==1 and value('gm_clock_result')==2 and value('gm_clock_error')==13 and value('gm_clock_dirty')==1)
for label,a,b,expected in [('midnight month rollover',(2024,2,29,23,59,59),(2024,3,1,0,0,1),1),('year rollover',(2024,12,31,23,59,59),(2025,1,1,0,0,1),1),('three seconds rejected',(2024,2,29,23,59,59),(2024,3,1,0,0,2),0),('backwards rejected',(2024,3,1,0,0,1),(2024,2,29,23,59,59),0),('day drift rejected',(2024,3,1,0,0,0),(2024,3,2,0,0,0),0)]:
 settime('clock_now',*a);settime('forced_readback',*b);check(label,call('Match')==expected)
for label,y,m,d in [('uninitialized ROM clock',1601,1,1),('below OEM year range',1999,12,31),('above OEM year range',2100,1,1),('invalid current date',2024,2,30)]:
 begin(y,m,d);check(label+' produces editable draft without system write',value('writes')==0 and value('gm_clock_dirty')==1 and value('gm_clock_unavailable')==1 and time('gm_clock_edit')==(2000,1,0,1,0,0,0,0))
 check(label+' is rejected as current supported clock',call('Valid')==0)
 call('Draw');call('Tap',700,235);check(label+' draft stays editable without write',value('writes')==0 and time('gm_clock_edit')[5]==1 and value('gm_clock_unavailable')==1)
 call('Tap',585,335);check(label+' cancel reload keeps warning and resets draft',value('writes')==0 and value('gm_clock_unavailable')==1 and time('gm_clock_edit')[5]==0)
 call('Tap',200,335);check(label+' explicit apply initializes and verifies clock',value('writes')==1 and value('gm_clock_result')==1 and value('gm_clock_dirty')==0 and value('gm_clock_unavailable')==0 and time('clock_now')[0]==2000)
begin();settime('clock_now',1601,1,1);call('Draw');check('clean draw detects clock becoming unavailable without writes',value('writes')==0 and value('gm_clock_unavailable')==1 and value('gm_clock_dirty')==1 and time('gm_clock_edit')[0]==2000)
begin();check('touch gaps are inert',call('Tap',175,235)==0 and call('Tap',700,260)==0 and call('Tap',200,360)==0 and value('writes')==0 and value('gm_clock_dirty')==0)
report={'passed':True,'compiledARM':True,'caseCount':len(cases),'cases':cases,'sourceFilesSHA256':source_hashes,'producerScriptSHA256':producer,'physicalHardwareTested':False,'scope':'Production ui/clock.c compiled ARM with fixture CE clock/readback/failure and drawing APIs; covers editing, cancellation, calendar bounds, explicit writes, readback errors and rollover. Does not verify real CE imports, RTC drivers or persistence.'}
assert all(digest(HERE/p)==h for p,h in source_hashes.items()),'Source changed during validation'
assert digest(Path(__file__))==producer,'Producer changed during validation'
out=HERE.parent/'GMarket-replacement-v1-candidate/clock-ui-arm-validation.json';out.write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','compiledARM','caseCount','scope')},indent=2))
