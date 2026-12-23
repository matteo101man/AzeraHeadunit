"""Compiled production ARM timezone UI with fixture CE timezone/drawing APIs."""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
BUILD=HERE/'build/time-zone-tests';BUILD.mkdir(parents=True,exist_ok=True)
digest=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
source_hashes={'ui/time-zone.c':digest(HERE/'ui/time-zone.c')};producer=digest(Path(__file__))
(BUILD/'harness.c').write_text(r'''
typedef void* H;typedef unsigned short W;typedef unsigned int U32;
#define L(s) ((const W*)L##s)
static int shape(H h,int a,int b,int c,int d,int e,int f,int g,int i,int j){return 0;}
static int label(H h,const W*s,int a,int b,int c,int d,int e,int f,int g){return 0;}
static int rgb(int a,int b,int c){return 0;}
static W*controller_copy(W*p,const W*s){while((*p++=*s++)){}return p-1;}
static U32 GetLastError(void){return 5;}
#define gm_status_label label   /* scene.c helper; these harnesses compile the page alone */
static int gm_puffy_button(){return 0;}   /* drawing helper stand-in (pixels are not checked here) */
static int gm_action_caption(H dc,const W*t,int x,int y,int w,int h,int e){(void)dc;(void)t;(void)x;(void)y;(void)w;(void)h;(void)e;return 0;}   /* action-icons.c helper */
#include "../../ui/time-zone.c"
GM_ZONE_INFO backend,requested;
U32 writes,reads,fail_set,fail_get,mismatch,status;
U32 GetTimeZoneInformation(GM_ZONE_INFO*p){reads++;if(fail_get)return 0xffffffffu;*p=backend;if(mismatch&&writes)p->bias++;return status;}
int SetTimeZoneInformation(const GM_ZONE_INFO*p){writes++;requested=*p;if(fail_set)return 0;backend=*p;return 1;}
void Entry(void){writes=reads=fail_set=fail_get=mismatch=status=0;}
void Open(void){gm_time_zone_open();}
int Tap(int x,int y){return gm_time_zone_tap(x,y);}
void Draw(void){gm_time_zone_draw(0);}
U32 Layout(U32 field){GM_ZONE_INFO t;switch(field){case 0:return sizeof t;case 1:return (U32)((char*)t.standard_name-(char*)&t);case 2:return (U32)((char*)&t.standard_date-(char*)&t);case 3:return (U32)((char*)&t.standard_bias-(char*)&t);case 4:return (U32)((char*)t.daylight_name-(char*)&t);case 5:return (U32)((char*)&t.daylight_date-(char*)&t);default:return (U32)((char*)&t.daylight_bias-(char*)&t);}}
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
def blob(name):return bytes(cpu.mem_read(symbols[name],172))
def date(data,offset):return struct.unpack_from('<8H',data,offset)
def number(data,offset):return struct.unpack_from('<i',data,offset)[0]
def name(data,offset):return data[offset:offset+64].decode('utf-16-le').split('\0')[0]
custom=bytearray(172);struct.pack_into('<i',custom,0,-330);custom[4:28]='Custom zone\0'.encode('utf-16-le');struct.pack_into('<8H',custom,68,2026,9,2,8,3,15,0,0);struct.pack_into('<i',custom,84,15);custom[88:110]='Custom DST\0'.encode('utf-16-le');struct.pack_into('<8H',custom,152,2026,4,3,9,4,30,0,0);struct.pack_into('<i',custom,168,-45)
def begin(s=0):call('Entry');cpu.mem_write(symbols['backend'],bytes(custom));setvalue('status',s);call('Open')
def choose(z):return call('Tap',30+(z%4)*190+87,134+(z//4)*56+23)
cases=[]
def check(title,ok):
 if not ok:raise AssertionError(title)
 cases.append(title)
check('CE TZI size and field offsets',[call('Layout',i) for i in range(7)]==[172,4,68,84,88,152,168])
for s in (0,1,2):
 begin(s);check('successful current status '+str(s)+' preserves custom rules',value('gm_time_zone_status')==s and blob('gm_time_zone_current')==bytes(custom) and blob('gm_time_zone_edit')==bytes(custom) and value('gm_time_zone_selected')==0xffffffff and value('writes')==0)
 call('Draw');call('Tap',400,269);call('Tap',200,373);check('unselected draw DST Apply are inert '+str(s),value('reads')==1 and value('writes')==0 and blob('backend')==bytes(custom))
for z,bias in enumerate((300,360,420,480,540,600,0)):
 begin();check('zone '+str(z)+' touchscreen selected',choose(z)==1 and value('gm_time_zone_selected')==z)
 draft=blob('gm_time_zone_edit');check('zone '+str(z)+' draft preserves backend',value('writes')==0 and blob('backend')==bytes(custom) and value('gm_time_zone_dirty')==1)
 check('zone '+str(z)+' bias names and standard bias',number(draft,0)==bias and number(draft,84)==0 and bool(name(draft,4)) and bool(name(draft,88)))
 if z<5:check('zone '+str(z)+' complete recurring US rules',date(draft,68)==(0,11,0,1,2,0,0,0) and date(draft,152)==(0,3,0,2,2,0,0,0) and number(draft,168)==-60)
 else:check('zone '+str(z)+' fixed offset zero transitions',date(draft,68)==(0,)*8 and date(draft,152)==(0,)*8 and number(draft,168)==0 and value('gm_time_zone_dst')==0)
 call('Tap',585,373);check('zone '+str(z)+' cancel preserves custom current exactly',value('writes')==0 and blob('backend')==bytes(custom) and blob('gm_time_zone_edit')==bytes(custom) and value('gm_time_zone_dirty')==0)
for z in range(5):
 begin();choose(z);call('Tap',400,269);off=blob('gm_time_zone_edit');check('zone '+str(z)+' DST off removes both rules and biases',date(off,68)==(0,)*8 and date(off,152)==(0,)*8 and number(off,168)==0 and value('gm_time_zone_dst')==0 and value('writes')==0)
 call('Tap',400,269);on=blob('gm_time_zone_edit');check('zone '+str(z)+' DST on restores recurring rules',date(on,68)==(0,11,0,1,2,0,0,0) and date(on,152)==(0,3,0,2,2,0,0,0) and value('writes')==0)
for z in (5,6):
 begin();choose(z);before=blob('gm_time_zone_edit');call('Tap',400,269);check('fixed zone '+str(z)+' cannot enable US DST',blob('gm_time_zone_edit')==before and value('gm_time_zone_dst')==0)
for s in (0,1,2):
 begin(s);choose(3);draft=blob('gm_time_zone_edit');call('Tap',200,373);check('explicit write readback status '+str(s),value('writes')==1 and blob('requested')==draft and blob('backend')==draft and blob('gm_time_zone_current')==draft and value('gm_time_zone_result')==1 and value('gm_time_zone_dirty')==0)
 call('Tap',200,373);check('clean Apply avoids repeat '+str(s),value('writes')==1)
begin();choose(0);setvalue('fail_set',1);call('Tap',200,373);check('Set failure truthful retained draft',value('writes')==1 and value('gm_time_zone_result')==2 and value('gm_time_zone_error')==5 and value('gm_time_zone_dirty')==1 and blob('backend')==bytes(custom) and blob('gm_time_zone_current')==bytes(custom))
begin();choose(0);setvalue('mismatch',1);call('Tap',200,373);check('successful Set mismatched readback not accepted',value('writes')==1 and value('gm_time_zone_result')==2 and value('gm_time_zone_error')==13 and value('gm_time_zone_dirty')==1 and blob('gm_time_zone_current')==bytes(custom))
begin();choose(0);setvalue('fail_get',1);call('Tap',200,373);check('successful Set failed Get not accepted',value('writes')==1 and value('gm_time_zone_result')==2 and value('gm_time_zone_error')==5 and value('gm_time_zone_dirty')==1)
call('Entry');setvalue('fail_get',1);call('Open');check('opening failed Get retains no false current status',value('gm_time_zone_status')==0xffffffff and value('gm_time_zone_error')==5 and value('gm_time_zone_dirty')==0 and value('writes')==0)
choose(6);setvalue('fail_get',0);call('Tap',200,373);check('unavailable backend recoverable by explicit choice Apply',value('gm_time_zone_result')==1 and value('writes')==1 and number(blob('backend'),0)==0)
begin();check('tile gaps and blank eighth tile inert',call('Tap',212,157)==0 and call('Tap',687,213)==0 and call('Tap',200,396)==0 and value('writes')==0 and value('gm_time_zone_dirty')==0)
report={'passed':True,'compiledARM':True,'caseCount':len(cases),'cases':cases,'sourceFilesSHA256':source_hashes,'producerScriptSHA256':producer,'physicalHardwareTested':False,'scope':'Production timezone editor ARM with fixture CE Get/Set timezone and drawing APIs: 172-byte ABI, custom-rule retention, all presets, explicit choice/Apply/Cancel, recurring US DST on/off, API/readback faults. Does not prove original-ROM timezone semantics, automatic transitions or reboot persistence.'}
assert all(digest(HERE/p)==h for p,h in source_hashes.items()),'Source changed during validation'
assert digest(Path(__file__))==producer,'Producer changed during validation'
(HERE.parent/'GMarket-replacement-v1-candidate/time-zone-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','compiledARM','caseCount','scope')},indent=2))
