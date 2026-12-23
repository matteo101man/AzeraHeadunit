"""Execute production ARM dimmer UI, shared async worker and policy.
CE thread/driver APIs and UI snapshot inputs are controlled fixtures, not native.
"""
from pathlib import Path
import hashlib,json,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
BUILD=HERE/'build/dimmer-control-tests';BUILD.mkdir(parents=True,exist_ok=True)
paths=['ui/dimmer-control.c','ui/brightness.c','runtime/brightness-ce.c','runtime/brightness-ce.h','runtime/dimmer.c','runtime/dimmer.h','runtime/protocol.h','validate-brightness-ui.py']
pins={n:hashlib.sha256((HERE/n).read_bytes()).hexdigest() for n in paths}
# Reuse the existing CE boundary fixture; production files compile unchanged.
base=(HERE/'validate-brightness-ui.py').read_text().split("harness=r'''",1)[1].split("'''",1)[0]
base=base.replace('void Reset(void)', 'void BaseReset(void)')
base=base.replace('static void label(H h,const W*s,int a,int b,int c,int d,int e,U32 f,int g){brightness_draw_labels++;if((U32)(b+d)>brightness_draw_bottom)brightness_draw_bottom=b+d;}','U32 draw_bad,draw_bottom,draw_labels;static void label(H h,const W*s,int a,int b,int c,int d,int e,U32 f,int g){draw_labels++;if(b+d>424)draw_bad++;if((U32)(b+d)>draw_bottom)draw_bottom=b+d;}')
base=base.replace('U32 config[13]', '''GM_SNAPSHOT gm_ui_snapshot;
enum{GM_TRANSPORT_ATTACHED=3};U32 gm_transport_view;
#define gm_status_label label   /* scene.c helper; these harnesses compile the page alone */
#include "../../ui/dimmer-control.c"
U32 config[13]''')
harness=base+'''
void Reset(void){BaseReset();gm_brightness_job_revision=gm_brightness_joined_revision=0;gm_dimmer_mode=gm_dimmer_draft_mode=1;gm_dimmer_level=gm_dimmer_draft_level=5;gm_dimmer_enabled=gm_dimmer_owned_pending=gm_dimmer_job_revision=gm_dimmer_wanted=gm_dimmer_confirmed=gm_dimmer_confirmed_valid=gm_dimmer_status=gm_dimmer_error=0;gm_dimmer_policy_result=GM_DIMMER_UNKNOWN;gm_transport_view=0;gm_ui_snapshot.valid=0;gm_ui_snapshot.illumination=0;gm_ui_snapshot.system_at=0;}
void Observe(U32 attached,U32 known,U32 illum,U32 tick){gm_transport_view=attached?GM_TRANSPORT_ATTACHED:0;gm_ui_snapshot.valid=known?GM_VALID_ILLUMINATION:0;gm_ui_snapshot.illumination=(int)illum;gm_ui_snapshot.system_at=tick;gm_ui_snapshot.revision++;}
void DOpen(void){gm_dimmer_control_open((H)100);}
void DPoll(void){gm_brightness_poll();gm_dimmer_control_poll();}
void DDraw(void){gm_dimmer_control_draw(0);}
void DrawReset(void){draw_bad=draw_bottom=draw_labels=0;}
U32 DrawValue(U32 n){return n==0?draw_bad:n==1?draw_bottom:draw_labels;}
U32 DTap(U32 x,U32 y){return gm_dimmer_control_tap((int)x,(int)y);}
void Disable(void){gm_dimmer_control_disable();}
void Steal(void){gm_brightness_job_revision++;}
U32 DValue(U32 n){switch(n){case 0:return gm_dimmer_mode;case 1:return gm_dimmer_level;case 2:return gm_dimmer_draft_mode;case 3:return gm_dimmer_draft_level;case 4:return gm_dimmer_enabled;case 5:return gm_dimmer_owned_pending;case 6:return gm_dimmer_wanted;case 7:return gm_dimmer_confirmed;case 8:return gm_dimmer_confirmed_valid;case 9:return gm_dimmer_status;case 10:return gm_dimmer_error;case 11:return gm_dimmer_policy_result;case 12:return gm_brightness_job_revision;case 13:return gm_brightness_joined_revision;}return 0;}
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
 for reg,arg in zip((UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3),args):cpu.reg_write(reg,arg&0xffffffff)
 cpu.reg_write(UC_ARM_REG_SP,0x71fff0);cpu.reg_write(UC_ARM_REG_LR,0x8fff0);cpu.emu_start(symbols[name],0x8fff0,count=100000)
 assert cpu.reg_read(UC_ARM_REG_PC)==0x8fff0
 return cpu.reg_read(UC_ARM_REG_R0)
def value(n):return call('Value',n)
def d(n):return call('DValue',n)
def tap(x,y):call('DTap',x,y)
def finish():call('Complete');call('DPoll')
def ready():call('Reset');call('DOpen');finish()
checks=[]
def check(name,ok):
 assert ok and not value(12),name+' state='+str([d(i) for i in range(14)])
 checks.append(name)
ready();check('Cold open reads only and remains disabled',value(2)==1 and not d(4) and value(21)==0 and value(23)==1)
call('DDraw');call('DPoll');check('Draw and idle poll never enable/write',value(21)==0 and not d(4))
tap(145,174);tap(295,242);check('Mode and logical edits never write',d(2)==0 and d(3)==6 and value(21)==0)
tap(645,310);check('Cancel restores process preference only',d(2)==1 and d(3)==5 and value(21)==0)
for mode,x,expected in [(0,145,105),(2,645,30)]:
 ready();tap(x,174);tap(145,310);check('Explicit apply queues existing worker '+str(mode),d(4)==1 and d(5)==1 and d(6)==expected and value(21)==0)
 finish();check('Actual join/readback confirms '+str(mode),d(7)==expected and d(8)==1 and value(21)==1 and d(12)==d(13))
 for _ in range(3):call('DPoll')
 check('Day/night no repeat jobs '+str(mode),value(21)==1)
ready();call('Observe',1,1,0,1000);call('Config',10,1000);tap(145,310);finish();check('Auto fresh off confirms day',d(7)==105 and value(21)==1)
call('Observe',1,1,1,1100);call('Config',10,1100);call('DPoll');check('Fresh on starts dimmed update',d(5)==1 and d(6)==30)
call('Observe',1,1,0,1200);call('Config',10,1200);call('DPoll');check('Pending update cannot start another job',value(23)==3)
finish();check('Newest observation reevaluated only after join',d(5)==1 and d(6)==105 and value(21)==2)
finish();check('Newest target confirmed',d(7)==105 and value(21)==3)
ready();call('Observe',1,1,1,1000);call('Config',10,1000);tap(145,310);call('Config',10,4001);finish()
check('Expiry during pending joins actual job but never queues fallback',d(7)==30 and d(11)==4 and d(9)==4 and value(21)==1)
for attached,known,illum,expected in [(0,1,1,2),(1,0,0,3),(1,1,2,1),(1,0,0xffffffff,3),(0,0,0xffffffff,2)]:
 ready();call('Observe',attached,known,illum,1000);call('Config',10,1000);tap(145,310)
 check('Auto unavailable does not write '+str((attached,known,illum)),d(4)==1 and not d(5) and d(11)==expected and value(21)==0)
 call('Observe',1,1,1,1100);call('Config',10,1100);call('DPoll');finish()
 check('Fresh recovery computes current target '+str((attached,known,illum)),d(7)==30 and value(21)==1)
ready();call('Observe',1,1,1,0);call('Config',10,3000);tap(145,310);check('Fresh inclusive boundary queues',d(5)==1);finish()
call('Config',10,3001);call('DPoll');check('Fresh boundary expires without new writes',d(11)==4 and value(21)==1)
ready();call('Observe',1,1,1,0xfffffff0);call('Config',10,32);tap(145,310);finish();check('Clock wrap keeps valid observation',d(7)==30)
ready();tap(645,174);tap(145,310);tap(395,310);finish();check('Disable pending joins but never enables/follows',not d(4) and not d(5) and d(7)==30 and d(9)==0)
ready();tap(645,174);tap(145,310);call('Observe',1,1,0,100);tap(295,242);tap(145,310);check('Repeated Apply while pending cannot overwrite job',d(1)==5 and d(3)==6 and value(23)==2);finish()
for index,setting in [(3,0),(1,0xffffffff),(4,1),(5,1),(8,1)]:
 ready();tap(645,174);call('Config',index,setting);tap(145,310);finish()
 check('Driver/readback/cleanup failure halts '+str(index),not d(4) and not d(8) and d(9)==6)
 before=value(23)
 for _ in range(4):call('DPoll')
 check('Failure has no retry loop '+str(index),value(23)==before)
ready();tap(645,174);call('Config',6,1);tap(145,310);check('Thread creation failure halts',not d(4) and d(9)==6 and not d(5))
ready();tap(645,174);tap(145,310);call('Steal');call('DPoll');check('Foreign job revision cannot confirm own update',d(9)==7 and not d(4) and not d(8))
call('Reset');call('DOpen');tap(645,174);tap(145,310);check('Initial pending read cannot be confused with apply',not d(4) and not d(5) and value(21)==0);finish()
ready();call('Config',1,0);call('Open');finish();tap(145,310);check('Invalid driver prevents enabling',not d(4) and d(9)==5 and value(21)==0)
ready()
for _ in range(20):tap(110,242)
check('Logical decrement bounded',d(3)==0)
for _ in range(20):tap(295,242)
check('Logical increment bounded',d(3)==10 and value(21)==0)
for mode,x in [(0,145),(1,395)]:
 ready();call('Observe',1,1,0,1000);call('Config',10,1000);tap(x,174);tap(145,310);finish()
 started=value(23);tap(295,242);call('DOpen');call('DPoll')
 check('Reenter active page preserves enabled policy without getter '+str(mode),d(4)==1 and d(3)==5 and value(23)==started and value(21)==1)
ready();tap(645,174);tap(145,310);started=value(23);call('DOpen')
check('Reenter pending page preserves worker identity',d(4)==1 and d(5)==1 and value(23)==started)
finish();check('Reentered pending update still confirms',d(4)==1 and d(8)==1 and d(7)==30)
call('DrawReset');call('DDraw');check('All actual dimmer content labels remain above navigation',call('DrawValue',0)==0 and call('DrawValue',1)==418 and call('DrawValue',2)>=10)
report={'passed':True,'cases':len(checks),'checks':checks,'producerSHA256':hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),'source_sha256':pins,'compiledARM':True,'controllerIntegrated':True,'nativeDriverTested':False,'physicalHardwareTested':False,'boundaries':['Production UI/policy/shared worker executed ARM; CE driver/thread imports simulated','Snapshot freshness inputs are fixtures, not original MIM/native UI proof','No persistence or LCD power implementation']}
data=json.dumps(report,indent=2)+'\n';(BUILD/'dimmer-control-validation.json').write_text(data)
(HERE.parent/'GMarket-replacement-v1-candidate/dimmer-control-arm-validation.json').write_text(data)
print(json.dumps({'passed':True,'cases':len(checks),'report':str(BUILD/'dimmer-control-validation.json')}))
