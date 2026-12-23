"""Production ARM brightness UI and worker; controlled CE driver/thread APIs."""
from pathlib import Path
import hashlib,json,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
BUILD=HERE/'build/brightness-ui-tests';BUILD.mkdir(parents=True,exist_ok=True)
harness=r'''
typedef unsigned int U32;typedef unsigned short W;typedef void*H;
#define L(s) ((const W*)L##s)
static W*controller_copy(W*out,const W*in){while((*out++=*in++));return out-1;}
static W*controller_number(W*out,int v){W tmp[12];int n=0;do{tmp[n++]='0'+v%10;v/=10;}while(v);while(n)*out++=tmp[--n];*out=0;return out;}
static U32 rgb(int a,int b,int c){return a|b<<8|c<<16;}
static void shape(H h,int a,int b,int c,int d,int e,int f,U32 g,U32 i,int j){}
U32 brightness_draw_bottom,brightness_draw_labels;
static void label(H h,const W*s,int a,int b,int c,int d,int e,U32 f,int g){brightness_draw_labels++;if((U32)(b+d)>brightness_draw_bottom)brightness_draw_bottom=b+d;}
extern U32 GetTickCount(void);
#define gm_status_label label   /* scene.c helper; these harnesses compile the page alone */
static int gm_puffy_button(){return 0;}   /* drawing helper stand-in (pixels are not checked here) */
static int gm_action_caption(H dc,const W*t,int x,int y,int w,int h,int e){(void)dc;(void)t;(void)x;(void)y;(void)w;(void)h;(void)e;return 0;}   /* action-icons.c helper */
#include "../../ui/brightness.c"
U32 config[13],counts[6],api_error,bad_contract,done;
U32(*entry)(void*);void*entry_arg;
H GetDC(H window){counts[0]++;if((U32)window!=100)bad_contract++;if(config[0]){api_error=config[9];return 0;}return(H)200;}
int ReleaseDC(H window,H dc){counts[2]++;if((U32)window!=100||(U32)dc!=200)bad_contract++;if(config[5]){api_error=config[9];return 0;}return 1;}
int ExtEscape(H dc,int code,int in,const void*input,int out,void*output){
 if((U32)dc!=200)bad_contract++;
 if(code==0x18a94){counts[1]++;if(in!=4||!input||out||output||*(const U32*)input>255)bad_contract++;if((int)config[3]>0||config[11]){if(!config[4])config[2]=*(const U32*)input;}if((int)config[3]<=0)api_error=config[9];return config[3];}
 if(code==0x18a95){counts[0]+=100;if(in||input||out!=4||!output)bad_contract++;*(U32*)output=config[2];if((int)config[1]<=0)api_error=config[9];return config[1];}
 bad_contract++;return 0;
}
U32 GetLastError(void){return api_error;}
void SetLastError(U32 value){api_error=value;}
U32 GetTickCount(void){return config[10];}
H CreateThread(void*security,U32 stack,U32(*fn)(void*),void*arg,U32 flags,U32*id){counts[3]++;if(security||stack||flags||id||!fn||!arg||gm_brightness_thread)bad_contract++;if(config[6]){api_error=config[9];return 0;}entry=fn;entry_arg=arg;done=0;return(H)42;}
U32 WaitForSingleObject(H thread,U32 ms){counts[4]++;if((U32)thread!=42||ms)bad_contract++;if(config[7]){api_error=config[9];return 0xffffffff;}return done?0:258;}
int CloseHandle(H thread){counts[5]++;if((U32)thread!=42||!done)bad_contract++;if(config[8]){api_error=config[9];return 0;}return 1;}
void Entry(void){}
void Reset(void){U32 i;for(i=0;i<13;i++)config[i]=0;for(i=0;i<6;i++)counts[i]=0;config[1]=config[3]=1;config[2]=140;config[9]=5;api_error=bad_contract=done=0;entry=0;entry_arg=0;gm_brightness_window=gm_brightness_thread=0;gm_brightness_value=gm_brightness_draft=gm_brightness_valid=gm_brightness_dirty=gm_brightness_pending=gm_brightness_closing=gm_brightness_error=gm_brightness_close_error=gm_brightness_started=gm_brightness_result=gm_brightness_write_attempted=0;}
void Config(U32 index,U32 value){config[index]=value;}
void Open(void){gm_brightness_open((H)100);}
void Poll(void){gm_brightness_poll();}
void Complete(void){if(entry&&!done){entry(entry_arg);done=1;}}
void Close(void){gm_brightness_close();}
U32 Drained(void){return gm_brightness_drained();}
void Draw(void){gm_brightness_draw(0);}
void DrawBoundsReset(void){brightness_draw_bottom=brightness_draw_labels=0;}
U32 DrawBoundsValue(U32 n){return n?brightness_draw_labels:brightness_draw_bottom;}
U32 Tap(U32 x,U32 y){return gm_brightness_tap(x,y);}
void Change(U32 delta){gm_brightness_change((int)delta);}
U32 Value(U32 n){switch(n){case 0:return gm_brightness_value;case 1:return gm_brightness_draft;case 2:return gm_brightness_valid;case 3:return gm_brightness_dirty;case 4:return gm_brightness_pending;case 5:return gm_brightness_closing;case 6:return gm_brightness_error;case 7:return gm_brightness_close_error;case 8:return gm_brightness_result;case 9:return gm_brightness_write_attempted;case 10:return gm_brightness_thread!=0;case 11:return config[2];case 12:return bad_contract;case 13:return gm_brightness_job.error;case 14:return gm_brightness_job.valid;}return counts[n-20];}
U32 Raw(U32 action,U32 value,U32 window){GM_BRIGHTNESS_JOB j;j.window=(H)window;j.action=action;j.wanted=value;return gm_brightness_ce_run(&j);}
U32 RawNull(void){return gm_brightness_ce_run(0);}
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
def state():return tuple(val(n) for n in range(15))
def counts():return tuple(val(n) for n in range(20,26))
def reset(**cfg):
 call('Reset')
 for key,value in cfg.items():call('Config',int(key[1:]),value)
def loaded():
 reset();call('Open');call('Complete');call('Poll')
cases=[]
def check(name,ok):
 if not ok or val(12):raise AssertionError(name+' state='+str(state())+' counts='+str(counts()))
 cases.append(name)
reset();call('Open');check('open only schedules driver query',val(4)==1 and val(2)==0 and counts()==(0,0,0,1,0,0))
call('Draw');call('Change',16);check('painting and pending editing cannot access driver',counts()==(0,0,0,1,0,0) and val(1)==0)
call('Poll');check('pending thread polled without wait or close',counts()==(0,0,0,1,1,0) and call('Drained')==0)
call('Complete');check('worker completion does not mutate UI snapshot',val(2)==0 and val(4)==1 and val(0)==0 and counts()[0:3]==(101,0,1))
call('Poll');check('actual terminal join publishes query and closes handle',val(0)==140 and val(1)==140 and val(2)==1 and val(4)==0 and val(8)==2 and counts()[5]==1 and call('Drained')==1)
call('Change',16);check('editing retains driver current and makes no writes',val(0)==140 and val(1)==156 and val(3)==1 and counts()[1]==0)
call('Tap',200,278);check('apply is asynchronous and snapshots owned draft',val(4)==1 and counts()[1]==0)
check('pending cancel refused',call('Tap',585,278)==0)
call('Complete');check('worker set and readback happen without publishing UI',val(0)==140 and val(1)==156 and counts()[1]==1)
call('Poll');check('verified set plus readback accepted after join',val(0)==156 and val(1)==156 and val(2)==1 and val(3)==0 and val(8)==3 and val(9)==1)
before=counts();call('Tap',200,278);check('unchanged Apply is no-op',counts()==before)
for current in (0,1,15,16,127,239,240,254,255):
 reset(c2=current);call('Open');call('Complete');call('Poll');call('Change',16)
 check('increase clamps '+str(current),val(1)==min(current+16,255) and counts()[1]==0)
 call('Change',-255);check('minimum clamps '+str(current),val(1)==0 and val(0)==current)
 call('Change',255);check('maximum clamps '+str(current),val(1)==255 and val(0)==current)
for current in range(256):
 reset(c2=current);call('Open');call('Complete');call('Poll');check('driver byte accepted '+str(current),val(0)==current and val(2)==1)
for index,value,label in [(0,1,'GetDC failed'),(1,0,'getter unsupported'),(1,0xffffffff,'getter failed'),(2,256,'getter out of range'),(2,0xffffffff,'getter untouched'),(5,1,'ReleaseDC failed')]:
 reset();call('Config',index,value);call('Open');call('Complete');call('Poll')
 check(label+' invalidates query',val(2)==0 and val(8)==4 and val(6)!=0)
 before=counts();call('Tap',200,278);check(label+' cannot enable setter',counts()==before and counts()[1]==0)
 check(label+' releases acquired DC',counts()[2]==(0 if index==0 else 1))
for index,value,label in [(3,0,'setter unsupported'),(3,0xffffffff,'setter failed'),(4,1,'setter no-op readback mismatch'),(1,0,'readback failed'),(2,256,'readback out of range'),(5,1,'release after setter failed')]:
 loaded();call('Change',16);call('Config',index,value)
 if index==2:call('Config',4,1)
 call('Tap',200,278);call('Complete');call('Poll')
 check(label+' retains draft and prior value',val(0)==140 and val(1)==156 and val(3)==1 and val(2)==0 and val(8)==4 and val(9)==1 and counts()[2]==2)
reset(c6=1);call('Open');check('create failure never calls driver',val(8)==4 and val(6)==5 and counts()==(0,0,0,1,0,0) and call('Drained')==1)
loaded();call('Change',16);call('Config',6,1);call('Tap',200,278);check('create failure on Apply retains usable draft without write',val(0)==140 and val(1)==156 and val(3)==1 and val(2)==1 and counts()[1]==0)
reset();call('Open');call('Config',10,3500);call('Poll');check('observation deadline is still pending not failed',val(8)==5 and val(4)==1 and val(6)==0 and counts()[5]==0 and call('Drained')==0)
call('Close');call('Poll');check('close waits for live driver without force termination',val(8)==6 and val(5)==1 and counts()[5]==0 and call('Drained')==0)
call('Complete');call('Poll');check('close drains only after terminal join',call('Drained')==1 and val(4)==0 and val(2)==0 and counts()[5]==1)
before=counts();call('Open');check('closing lifecycle cannot restart',counts()==before)
reset();call('Open');call('Config',7,1);call('Poll');check('failed wait retains live worker ownership',val(8)==5 and val(4)==1 and val(10)==1 and counts()[5]==0)
call('Config',7,0);call('Complete');call('Poll');check('recovered wait can join actual worker',val(2)==1 and call('Drained')==1)
reset(c8=1);call('Open');call('Complete');call('Poll');check('terminal CloseHandle failure retains handle without publish',val(8)==7 and val(7)==5 and val(2)==0 and val(10)==1 and val(4)==0)
before=counts();call('Poll');call('Tap',585,278);check('failed terminal close not retried or replayed',counts()[5]==before[5] and counts()[3]==before[3] and call('Drained')==0)
loaded();call('Change',16);call('Tap',585,278);check('cancel schedules fresh read only',val(2)==0 and val(4)==1 and counts()[1]==0)
call('Complete');call('Poll');check('cancel restores driver actual value',val(0)==140 and val(1)==140 and val(3)==0 and val(2)==1)
loaded();call('Change',16);call('Config',3,0);call('Config',11,1);call('Tap',200,278);call('Complete');call('Poll');check('setter failure can still change device and is not accepted',val(11)==156 and val(0)==140 and val(1)==156 and val(2)==0 and val(9)==1)
loaded();call('Change',16);call('Config',4,1);call('Config',5,1);call('Tap',200,278);call('Complete');call('Poll');check('first mismatch retained despite later release failure',val(6)==13)
reset(c9=0,c1=0);call('Open');call('Complete');call('Poll');check('missing API error gets fallback failure',val(6)==31 and val(2)==0)
reset(c10=0xfffffff0);call('Open');call('Config',10,3484);call('Poll');check('observation timer handles DWORD wrap',val(8)==5 and val(4)==1)
for action,value,window in [(2,140,100),(1,256,100),(0,140,0)]:
 reset();check('raw worker rejects invalid request '+str((action,value,window)),call('Raw',action,value,window)==87 and counts()==(0,0,0,0,0,0))
check('null worker context refused',call('RawNull')==87)
loaded();call('DrawBoundsReset');call('Draw');check('Manual display labels stay above dimmer/settings controls',call('DrawBoundsValue',0)<=372 and call('DrawBoundsValue',1)>=7)
report={'passed':True,'compiledARM':True,'caseCount':len(cases),'cases':cases,
 'sourceFilesSHA256':{n:hashlib.sha256((HERE/n).read_bytes()).hexdigest() for n in ('ui/brightness.c','runtime/brightness-ce.c','runtime/brightness-ce.h','runtime/protocol.h')},
 'producerSHA256':hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
 'scope':'Actual brightness UI/CE worker compiled ARMv4T; driver/DC/thread functions are controlled fixtures. Tests asynchronous scheduling, real terminal witness before UI publish/handle close, 256 bytes, typed escape arguments, draft-only edits, mandatory readback, driver failures, ambiguous writes, pending deadlines and close ownership. Original DDI/SPI behavior and physical brightness require separate native evidence.',
 'nativeDisplayDriverVerified':False,'physicalReadiness':False}
(HERE.parent/'GMarket-replacement-v1-candidate/brightness-ui-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({'passed':True,'caseCount':len(cases),'nativeDisplayDriverVerified':False}))
