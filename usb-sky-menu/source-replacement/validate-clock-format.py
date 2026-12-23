"""Compile the real clock-format UI module; inject registry API outcomes on ARM."""
from pathlib import Path
import hashlib,json,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
BUILD=HERE/'build/clock-format-tests';BUILD.mkdir(parents=True,exist_ok=True)
harness=r'''
typedef unsigned int U32;typedef unsigned short W;typedef void*H;
#define L(s) ((const W*)L##s)
static W*controller_copy(W*out,const W*in){while((*out++=*in++));return out-1;}
static W*controller_number(W*out,int v){W tmp[12];int n=0;do{tmp[n++]='0'+v%10;v/=10;}while(v);while(n)*out++=tmp[--n];*out=0;return out;}
static U32 rgb(int a,int b,int c){return a|b<<8|c<<16;}
static void shape(H h,int a,int b,int c,int d,int e,int f,U32 g,U32 i,int j){}
static void label(H h,const W*s,int a,int b,int c,int d,int e,U32 f,int g){}
#define gm_status_label label   /* scene.c helper; these harnesses compile the page alone */
static int gm_puffy_button(){return 0;}   /* drawing helper stand-in (pixels are not checked here) */
static int gm_action_caption(H dc,const W*t,int x,int y,int w,int h,int e){(void)dc;(void)t;(void)x;(void)y;(void)w;(void)h;(void)e;return 0;}   /* action-icons.c helper */
#include "../../ui/clock-format.c"
U32 config[13],counts[6],bad_contract;
static int equal(const W*a,const W*b){while(*a&&*a==*b){a++;b++;}return *a==*b;}
int RegOpenKeyExW(H h,const W*p,U32 opt,U32 access,H*out){counts[0]++;if((U32)h!=0x80000001u||!equal(p,L("Software\\GMarketStandalone\\v1"))||opt||access)bad_contract++;if(config[4])return config[4];if(!config[0])return 2;*out=config[11]?0:(H)42;return 0;}
int RegCreateKeyExW(H h,const W*p,U32 reserved,W*cls,U32 opt,U32 access,void*security,H*out,U32*disposition){counts[1]++;if((U32)h!=0x80000001u||!equal(p,L("Software\\GMarketStandalone\\v1"))||reserved||cls||opt||access||security)bad_contract++;if(config[5])return config[5];config[0]=1;*out=config[11]?0:(H)42;*disposition=1;return 0;}
int RegQueryValueExW(H h,const W*n,U32*reserved,U32*type,unsigned char*out,U32*size){counts[2]++;if((U32)h!=42||!equal(n,L("HourFormat24"))||reserved||*size!=4)bad_contract++;if(config[8])return config[8];*type=config[12]==1?1:config[1];*size=config[12]==2?3:config[2];*(U32*)out=config[12]==3?2:config[10]?1-config[3]:config[3];return 0;}
int RegSetValueExW(H h,const W*n,U32 reserved,U32 type,const unsigned char*data,U32 size){counts[3]++;if((U32)h!=42||!equal(n,L("HourFormat24"))||reserved||type!=4||size!=4)bad_contract++;if(config[6])return config[6];config[1]=4;config[2]=4;config[3]=*(const U32*)data;return 0;}
int RegFlushKey(H h){counts[4]++;if((U32)h!=42)bad_contract++;return config[7];}
int RegCloseKey(H h){counts[5]++;if((U32)h!=42)bad_contract++;return config[9];}
void Entry(void){}
void Reset(void){U32 i;for(i=0;i<13;i++)config[i]=0;for(i=0;i<6;i++)counts[i]=0;config[1]=4;config[2]=4;config[3]=1;bad_contract=0;gm_clock_format24=1;gm_clock_format_draft=1;gm_clock_format_saved=gm_clock_format_dirty=gm_clock_format_result=0;gm_clock_format_error=gm_clock_format_close_error=gm_clock_format_wrote=0;}
void Config(U32 index,U32 value){config[index]=value;}
void Load(void){gm_clock_format_load();}
void Choose(U32 value){gm_clock_format_choose(value);}
void Apply(void){gm_clock_format_apply();}
U32 Tap(U32 x,U32 y){return gm_clock_format_tap(x,y);}
void Draw(void){gm_clock_format_draw(0);}
void InvalidDraft(void){gm_clock_format_draft=2;gm_clock_format_dirty=1;}
U32 Value(U32 n){switch(n){case 0:return gm_clock_format24;case 1:return gm_clock_format_draft;case 2:return gm_clock_format_dirty;case 3:return gm_clock_format_saved;case 4:return gm_clock_format_result;case 5:return gm_clock_format_error;case 6:return gm_clock_format_close_error;case 7:return gm_clock_format_wrote;case 8:return config[3];case 9:return bad_contract;}return counts[n-10];}
U32 Hour(U32 h){return gm_clock_display_hour((int)h);}
U32 Period(U32 h){const W*s=gm_clock_period((int)h);return *s=='A'?1:*s=='P'?2:0;}
'''
(BUILD/'harness.c').write_text(harness)
(BUILD/'layout.ld').write_text('ENTRY(Entry)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
for command in [[str(zig),'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-fshort-wchar','-O1','-ffreestanding','-fno-builtin','-c',str(BUILD/'harness.c'),'-o',str(BUILD/'harness.o')],[str(zig),'build-exe',str(BUILD/'harness.o'),'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',str(BUILD/'layout.ld'),'-fentry=Entry','-femit-bin='+str(BUILD/'harness.elf')]]:
 r=subprocess.run(command,capture_output=True,text=True)
 if r.returncode:raise RuntimeError(r.stdout+r.stderr)
cpu=Uc(UC_ARCH_ARM,UC_MODE_ARM);cpu.mem_map(0x10000,0x80000);cpu.mem_map(0x700000,0x20000)
with (BUILD/'harness.elf').open('rb') as f:
 elf=ELFFile(f);symbols={s.name:s['st_value'] for s in elf.get_section_by_name('.symtab').iter_symbols()}
 for section in elf.iter_sections():
  if section['sh_flags']&2 and section['sh_type']!='SHT_NOBITS':cpu.mem_write(section['sh_addr'],section.data())
def call(name,*args):
 for r,a in zip((UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2),args):cpu.reg_write(r,a&0xffffffff)
 cpu.reg_write(UC_ARM_REG_SP,0x71fff0);cpu.reg_write(UC_ARM_REG_LR,0x8fff0);cpu.emu_start(symbols[name],0x8fff0,count=100000)
 assert cpu.reg_read(UC_ARM_REG_PC)==0x8fff0
 return cpu.reg_read(UC_ARM_REG_R0)
def val(n):return call('Value',n)
def state():return tuple(val(n) for n in range(10))
def counts():return tuple(val(n) for n in range(10,16))
def reset(**cfg):
 call('Reset')
 for key,value in cfg.items():call('Config',int(key[1:]),value)
cases=[]
def check(name,ok):
 if not ok or val(9):raise AssertionError(name+' state='+str(state())+' counts='+str(counts()))
 cases.append(name)
reset();call('Load');check('missing key uses unsaved 24-hour default without creation',state()[:6]==(1,1,0,0,0,2) and counts()==(1,0,0,0,0,0))
call('Draw');check('painting makes no registry calls',counts()==(1,0,0,0,0,0))
call('Choose',0);check('editing makes no registry writes or accepted-format change',state()[:4]==(1,0,1,0) and counts()==(1,0,0,0,0,0))
call('Tap',585,318);check('cancel reloads without creation or write',state()[:4]==(1,1,0,0) and counts()==(2,0,0,0,0,0))
for value in (0,1):
 reset(c0=1,c3=value);call('Load');check('valid DWORD loaded '+str(value),state()[:6]==(value,value,0,1,1,0) and counts()==(1,0,1,0,0,1))
 for h in range(24):check('hour rendering '+str(value)+':'+str(h),call('Hour',h)==(h if value else h%12 or 12) and call('Period',h)==(0 if value else 1 if h<12 else 2))
for config_value,index,label in [(1,1,'wrong type'),(0,2,'zero size'),(3,2,'short size'),(8,2,'oversized result'),(2,3,'invalid DWORD2'),(0xffffffff,3,'invalid DWORDmax')]:
 reset(c0=1);call('Config',index,config_value);call('Load');check('load rejects '+label,state()[:6]==(1,1,0,0,2,13) and counts()==(1,0,1,0,0,1))
for index,error,label in [(4,5,'open access failure'),(8,2,'missing value'),(8,234,'oversized API error'),(9,6,'close failure')]:
 reset(c0=1);call('Config',index,error);call('Load');check('load '+label,val(0)==1 and val(3)==0 and val(5)==error and val(4)==(0 if error==2 else 2))
reset(c0=1,c3=0);call('Load');call('Choose',1);call('Apply');check('explicit verified save updates accepted and closes handle',state()[:8]==(1,1,0,1,1,0,0,1) and counts()==(1,1,2,1,1,2) and val(8)==1)
before=counts();call('Apply');check('unchanged apply performs no write',counts()==before)
reset();call('Load');call('Choose',1);call('Apply');check('explicit default selection can be saved',val(0)==1 and val(3)==1 and val(2)==0 and counts()[3:]==(1,1,1))
for index,error,label,expected in [(5,5,'create failure',(0,0,0,0)),(6,5,'set failure',(0,1,0,1)),(7,50,'flush failure',(1,1,1,1)),(8,5,'readback failure',(1,1,1,1)),(9,6,'close failure',(1,1,1,1))]:
 reset(c0=1,c3=1);call('Load');call('Choose',0);call('Config',index,error);call('Apply')
 check('save '+label+' retains draft and accepted format',val(0)==1 and val(1)==0 and val(2)==1 and val(5)==error and val(7)==expected[0] and val(4)==(3 if expected[0] else 2))
 check('save '+label+' closes every acquired handle',counts()[5]==(1 if index==5 else 2) and counts()[4]==expected[2])
reset(c0=1);call('Load');call('Choose',0);call('Config',10,1);call('Apply');check('mismatched readback refused after write',val(0)==1 and val(1)==0 and val(2)==1 and val(4)==3 and val(5)==13 and val(8)==0)
for malformed in (1,2,3):
 reset(c0=1);call('Load');call('Choose',0);call('Config',12,malformed);call('Apply');check('malformed save readback '+str(malformed)+' refused',val(0)==1 and val(1)==0 and val(2)==1 and val(4)==3 and val(5)==13 and counts()[5]==2)
reset(c0=1);call('Load');call('Choose',0);call('Config',7,50);call('Config',9,6);call('Apply');check('first save error retained alongside close error',val(5)==50 and val(6)==6 and val(4)==3)
reset(c0=1,c11=1);call('Load');check('null success open handle rejected without API misuse',val(5)==6 and counts()==(1,0,0,0,0,0))
call('Choose',0);call('Apply');check('null success create handle rejected',val(5)==6 and val(7)==0 and counts()==(1,1,0,0,0,0))
reset();call('InvalidDraft');call('Apply');check('invalid draft refused before registry access',val(5)==87 and counts()==(0,0,0,0,0,0))
reset(c0=1);call('Load');before=counts();check('outside button ignored',call('Tap',790,200)==0 and counts()==before)
check('12-hour hit selects draft',call('Tap',200,148)==1 and val(1)==0 and val(0)==1)
check('24-hour hit restores original draft',call('Tap',585,148)==1 and val(1)==1 and val(2)==0)
for h in (-1,24,0xffffffff):check('invalid hour rejected '+str(h),call('Hour',h)==0xffffffff and call('Period',h)==0)
check('all registry calls use owned path and exact CE types',val(9)==0)
report={'passed':True,'compiledARM':True,'caseCount':len(cases),'cases':cases,
 'sourceFilesSHA256':{'ui/clock-format.c':hashlib.sha256((HERE/'ui/clock-format.c').read_bytes()).hexdigest()},
 'producerSHA256':hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
 'scope':'Actual standalone clock-format module compiled ARMv4T; controlled CE registry API responses verify typed loads, owned paths, explicit save/flush/readback/close, partial writes, cancellation and hour display. Registry APIs are fixtures; native persistence and physical power-loss storage not established.',
 'nativeRegistryPersistence':False,'physicalReadiness':False}
(HERE.parent/'GMarket-replacement-v1-candidate/clock-format-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({'passed':True,'caseCount':len(cases),'nativeRegistryPersistence':False}))
