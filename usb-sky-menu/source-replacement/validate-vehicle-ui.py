"""Actual ARM vehicle page with production stream/decode/expiry/disconnect."""
from pathlib import Path
import hashlib,json,re,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
BUILD=HERE/'build/vehicle-ui-tests';BUILD.mkdir(parents=True,exist_ok=True)
transport_enum=re.search(r'enum \{ GM_TRANSPORT_DISABLED.*?\};',(HERE/'runtime/ce-runtime.c').read_text(),re.S).group()
harness=r'''
typedef unsigned int U32;typedef unsigned short W;typedef void*H;
#define L(s) ((const W*)L##s)
#include "../../runtime/core.c"
GM_CORE core;GM_SNAPSHOT gm_ui_snapshot;GM_U8 packet[257];
TRANSPORT_ENUM
U32 gm_transport_view,now,label_calls,draw_calls,reverse_label,illumination_label;
static W*controller_copy(W*out,const W*in){while((*out++=*in++));return out-1;}
static W*controller_number(W*out,int v){W tmp[12];int n=0;do{tmp[n++]='0'+v%10;v/=10;}while(v);while(n)*out++=tmp[--n];*out=0;return out;}
static U32 rgb(int a,int b,int c){return a|b<<8|c<<16;}
static int same(const W*a,const W*b){while(*a&&*a==*b){a++;b++;}return *a==*b;}
static void shape(H h,int a,int b,int c,int d,int e,int f,U32 g,U32 i,int j){draw_calls++;}
static U32 label_value(const W*s){return same(s,L("Off"))?1:same(s,L("On"))?2:same(s,L("Stale / unavailable"))?3:same(s,L("Connection unavailable"))?4:same(s,L("Invalid / unavailable"))?5:same(s,L("Unavailable"))?0:99;}
static void label(H h,const W*s,int x,int y,int a,int b,int c,U32 d,int e){label_calls++;if(x==360&&y==80)reverse_label=label_value(s);if(x==360&&y==188)illumination_label=label_value(s);}
U32 GetTickCount(void){return now;}
#define gm_status_label label   /* scene.c helper; these harnesses compile the page alone */
static int gm_action_caption(H dc,const W*t,int x,int y,int w,int h,int e){(void)dc;(void)t;(void)x;(void)y;(void)w;(void)h;(void)e;return 0;}   /* action-icons.c helper */
#include "../../ui/vehicle-status.c"
void Entry(void){}
void Reset(void){gm_reset(&core,123);gm_ui_snapshot=core.state;gm_transport_view=GM_TRANSPORT_DISABLED;now=label_calls=draw_calls=0;reverse_label=illumination_label=99;}
void Attached(void){gm_transport_view=GM_TRANSPORT_ATTACHED;}
void Transport(U32 state){gm_transport_view=state;}
void Time(U32 value){now=value;}
U32 Receive(U32 n,U32 at){U32 r=gm_receive(&core,packet,n,at);gm_ui_snapshot=core.state;return r;}
U32 Ingest(U32 n,U32 at){U32 observed=0,r=gm_ingest(&core,packet,n,at,&observed);gm_ui_snapshot=core.state;return r==0?observed:0xffffffff;}
void Tick(U32 at){now=at;gm_tick(&core,at);gm_ui_snapshot=core.state;}
void Disconnect(U32 at){now=at;gm_disconnected(&core,at);gm_ui_snapshot=core.state;gm_transport_view=GM_TRANSPORT_STOPPED;}
void Draw(void){gm_vehicle_status_draw(0);}
U32 Tap(U32 x,U32 y){return gm_vehicle_status_tap(x,y);}
void Corrupt(U32 field,U32 value,U32 valid){if(field)gm_ui_snapshot.illumination=(int)value;else gm_ui_snapshot.reverse=(int)value;gm_ui_snapshot.valid=valid;}
U32 Value(U32 n){switch(n){case 0:return gm_vehicle_reverse_view;case 1:return gm_vehicle_illumination_view;case 2:return gm_vehicle_age;case 3:return gm_vehicle_transport;case 4:return reverse_label;case 5:return illumination_label;case 6:return core.state.valid;case 7:return core.state.reverse;case 8:return core.state.illumination;case 9:return core.state.ignition;case 10:return core.state.hardware_ready|core.state.initialization_ready;case 11:return label_calls;case 12:return draw_calls;case 13:return sizeof core;}return 0;}
'''.replace('TRANSPORT_ENUM',transport_enum)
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
def views():return tuple(val(n) for n in (0,1,4,5))
def send(raw,at=100,ingest=False):
 cpu.mem_write(symbols['packet'],raw);return call('Ingest' if ingest else 'Receive',len(raw),at)
def core():return bytes(cpu.mem_read(symbols['core'],val(13)))
def draw(at):call('Time',at);call('Draw')
cases=[]
def check(name,ok):
 if not ok:raise AssertionError(name+' views='+str(views()))
 cases.append(name)
call('Reset');draw(0);check('disabled connection shows no invented values',views()==(4,4,4,4) and val(2)==0xffffffff and val(9)==0xffffffff and val(10)==0)
call('Attached');draw(0);check('connected without data shows unavailable',views()==(0,0,0,0))
for first in range(256):
 call('Reset');call('Attached');check('production decode '+str(first),send(bytes([0xe0,3,0x95,first,0]))==1)
 draw(101);expected=(2 if first&4 else 1,2 if first&1 else 1)
 check('actual drawn observations '+str(first),views()==expected+expected and val(2)==1 and val(9)==0xffffffff and val(10)==0)
for first in (0,1,4,5):
 for start in (0,100,0xfffffff0):
  call('Reset');call('Attached');send(bytes([0xe0,3,0x95,first,0]),start)
  call('Tick',(start+3000)&0xffffffff);call('Draw');check('production boundary fresh '+str((first,start)),views()[:2]==(2 if first&4 else 1,2 if first&1 else 1) and val(6)&160==160)
  call('Tick',(start+3001)&0xffffffff);call('Draw');check('production expiry renders stale '+str((first,start)),views()==(3,3,3,3) and val(6)&160==0)
  call('Disconnect',(start+3002)&0xffffffff);call('Draw');check('production disconnect clears and hides observations '+str((first,start)),views()==(4,4,4,4) and val(7)==val(8)==0xffffffff and val(6)==0 and val(2)==0xffffffff)
call('Reset');call('Attached');send(b'\xe0\x03\x95\x05\x00',100);draw(3101)
check('paint freshness guard before next core tick',views()==(3,3,3,3) and val(6)&160==160)
for transport in (0,1,3,4,5):
 call('Reset');send(b'\xe0\x03\x95\x05\x00',100);call('Transport',transport);draw(101)
 check('nonattached transport hides retained observations '+str(transport),views()==(4,4,4,4) and val(3)==transport)
for malformed in (b'\xe0\x02\x95\x05',b'\xe0\x03\x95\x05',b'\xd0\x03\x95\x05\x00',b'\xe0\x03\x94\x05\x00'):
 call('Reset');call('Attached');before=core();check('malformed packet not accepted '+malformed.hex(),send(malformed)==0 and core()==before);draw(100);check('malformed packet cannot create a displayed value '+malformed.hex(),views()==(0,0,0,0))
call('Reset');call('Attached');check('fragment1 remains unavailable',send(b'\xe0\x03',100,True)==0);draw(100);check('no partial stream observation drawn',views()==(0,0,0,0))
check('fragment2 completes production stream',send(b'\x95\x05\x00',101,True)==1);draw(101);check('complete production stream updates drawn fields',views()==(2,2,2,2))
before=core();draw(102);check('paint cannot change core or readiness',core()==before and val(10)==0)
for x,y in ((200,120),(585,220),(0,0),(799,423)):
 before=core();check('read-only tap has no controller actions '+str((x,y)),call('Tap',x,y)==0 and core()==before)
for field,bit in ((0,32),(1,128)):
 call('Reset');call('Attached');call('Corrupt',field,2,bit);draw(100);check('invalid snapshot value refused '+str(field),views()[field]==5 and views()[field+2]==5)
 call('Corrupt',field,2,0);draw(100);check('invalid unflagged value stays unknown '+str(field),views()[field]==0)
call('Reset');call('Attached');send(b'\xe0\x03\x95\x00\x00',100);call('Tick',3101);send(b'\xe0\x03\x95\x05\x00',3102);draw(3102);check('fresh receipt recovers expired UI',views()==(2,2,2,2) and val(2)==0)
report={'passed':True,'compiledARM':True,'caseCount':len(cases),'cases':cases,
 'sourceFilesSHA256':{n:hashlib.sha256((HERE/n).read_bytes()).hexdigest() for n in ('ui/vehicle-status.c','runtime/core.c','runtime/core.h','runtime/protocol.h','runtime/bootstrap.c','runtime/bootstrap.h','runtime/stream.c','runtime/stream.h','runtime/lifecycle.c','runtime/lifecycle.h')},
 'transportEnumSHA256':hashlib.sha256(transport_enum.encode()).hexdigest(),
 'producerSHA256':hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
 'scope':'Actual UI labels compiled ARMv4T, production MCU packet decode/fragmented stream/expiry/disconnect used to create snapshots. Transport state and drawing APIs are fixtures. No camera/audio/display actions or ignition inference. Queued real MIM delivery and physical vehicle state remain separate evidence.',
 'nativeQueuedMimDelivery':False,'physicalReadiness':False}
(HERE.parent/'GMarket-replacement-v1-candidate/vehicle-ui-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({'passed':True,'caseCount':len(cases),'nativeQueuedMimDelivery':False}))
