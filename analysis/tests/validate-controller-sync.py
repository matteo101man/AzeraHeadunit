"""Compile the actual v7 controller to ARM and exercise OEM-cache changes."""
from pathlib import Path
import sys,subprocess,struct,json
ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import *
BUILD=ROOT/'analysis/tests/controller-sync-build';BUILD.mkdir(exist_ok=True)
source=r"""
typedef unsigned int U32;typedef unsigned short W;typedef void *H;
#define L(s) ((const W*)L##s)
static H app,parent;
static void logline(const W*s){}
static H GetModuleHandleW(const W*n){return 0;}
static void *GetProcAddressW(H h,const W*n){return 0;}
static int GetWindowTextW(H h,W*t,int n){return 0;}
static int same(const W*a,const W*b){return 0;}
static int DestroyWindow(H h){return 0;}
H FindWindowW(const W*a,const W*b){return (H)1;}
""".replace('\\"','"')
source+=(ROOT/'usb-sky-menu/source-v7/controller.c').read_text()
source+=r"""
int mockband=0x81,mockvolume=12,mockmute=-1,mockauthority=1,mockbasic=1,audiosent=0;
unsigned char record[128]={0};
int bandfn(void){return mockband;}int volumefn(void){return mockvolume;}
int mutefn(void){return mockmute;}int authorityfn(void){return mockauthority;}
int basicfn(void){return mockbasic;}const unsigned char *recordfn(void){return record;}
void audiofn(void){audiosent++;}
void Entry(void){getband=bandfn;getvolume=volumefn;getmute=mutefn;getauthority=authorityfn;getbasic=basicfn;getradiostatus=recordfn;audioon=audiofn;}
void Poll(void){controller_poll();}
void Start(void){controller_start_default();}
const W *Frequency(void){return controller_frequency_text();}
const W *Volume(void){return controller_volume_text();}
const W *Source(void){return controller_source_text();}
int Seeking(void){return controller_seek_active;}int Direction(void){return controller_seek_direction;}
int Active(void){return controller_active_source;}int Freq(void){return controller_frequency;}int Vol(void){return controller_volume;}
""".replace('\\"','"')
(BUILD/'harness.c').write_text(source)
(BUILD/'layout.ld').write_text('ENTRY(Entry)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
cmd=[str(zig),'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O0','-fshort-wchar','-ffreestanding','-fno-builtin','-c',str(BUILD/'harness.c'),'-o',str(BUILD/'harness.o')]
subprocess.run(cmd,check=True,capture_output=True)
subprocess.run([str(zig),'build-exe',str(BUILD/'harness.o'),'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',str(BUILD/'layout.ld'),'-fentry=Entry','-femit-bin='+str(BUILD/'harness.elf')],check=True,capture_output=True)
with (BUILD/'harness.elf').open('rb') as f:
 elf=ELFFile(f);sections=[(s['sh_addr'],s.data()) for s in elf.iter_sections() if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS'];symbols={s.name:s['st_value'] for s in elf.get_section_by_name('.symtab').iter_symbols()}
u=Uc(UC_ARCH_ARM,UC_MODE_ARM);u.mem_map(0x10000,0x40000);u.mem_map(0x700000,0x20000)
for a,d in sections:u.mem_write(a,d)
def call(name):
 u.reg_write(UC_ARM_REG_SP,0x71fff0);u.reg_write(UC_ARM_REG_LR,0x4fff0);u.emu_start(symbols[name],0x4fff0,count=10000);return u.reg_read(UC_ARM_REG_R0)
def setv(name,v):u.mem_write(symbols[name],struct.pack('<I',v&0xffffffff))
def signed(v):return v if v<0x80000000 else v-0x100000000
def wide(name):
 a=call(name);data=bytes(u.mem_read(a,100));return data.split(b'\x00\x00')[0].decode('utf-16le',errors='ignore') if False else ''.join(chr(struct.unpack_from('<H',data,i)[0]) for i in range(0,next(i for i in range(0,100,2) if data[i:i+2]==b'\x00\x00'),2))
def record(freq,band,state=0):u.mem_write(symbols['record'],struct.pack('<IBB',freq,band,state)+bytes(122))
call('Entry');cases=[]
def check(name,source,frequency,volume):
 call('Poll');actual=[signed(call(x)) for x in ('Active','Freq','Vol')];assert actual==[source,frequency,volume],(name,actual)
 cases.append(dict(name=name,actual=actual,frequencyText=wide('Frequency'),volumeText=wide('Volume'),sourceText=wide('Source'),passed=True))
record(10170,0x81);check('OEM FM cache',1,10170,12);assert wide('Frequency')=='101.70 MHz'
for state in (0,1,4,5,6,7,8):
 record(10170,0x81,state);call('Poll');assert call('Seeking')==int(state in (4,5));assert signed(call('Direction'))==-1
 cases.append(dict(name='reported seek operation state '+str(state),seekActive=bool(call('Seeking')),direction=signed(call('Direction')),passed=True))
setv('mockauthority',6);record(10170,0x81,4);call('Poll');assert call('Seeking')==0
cases.append(dict(name='old radio seeking cache is ignored on satellite',passed=True));setv('mockauthority',1)
setv('mockvolume',23);record(9950,0x81);check('physical volume and station cache change',1,9950,23)
setv('mockband',0x71);record(880,0x71);check('physical AM switch',0,880,23);assert wide('Frequency')=='880 kHz'
setv('mockauthority',0);check('unknown source clears old radio frequency',-1,-1,23)
setv('mockauthority',6);check('physical satellite switch',2,-1,23)
setv('mockauthority',10);check('physical CD media switch',3,-1,23)
for authority in range(0x13,0x17):
 setv('mockauthority',authority);check('physical USB media switch '+hex(authority),3,-1,23)
setv('mockauthority',1);setv('mockband',0x81);record(880,0x71);check('band acknowledgement mismatch clears frequency',1,-1,23)
record(0,0x81);check('uninitialized frequency is unavailable',1,-1,23)
setv('mockbasic',0);check('unreceived sound status is unavailable',1,-1,-1)
setv('mockbasic',1);setv('mockvolume',64);check('invalid volume is unavailable',1,-1,-1)
setv('mockvolume',0);check('volume zero remains real',1,-1,0)
setv('mockmute',1);call('Start');call('Start');assert struct.unpack('<I',u.mem_read(symbols['audiosent'],4))[0]==0
cases.append(dict(name='opening preserves physical mute',passed=True))
setv('controller_default_started',0);setv('mockmute',-2);call('Start');assert struct.unpack('<I',u.mem_read(symbols['audiosent'],4))[0]==0
cases.append(dict(name='opening preserves indistinguishable physical off or mute',passed=True))
setv('controller_default_started',0);setv('mockmute',-1);call('Start');call('Start');assert struct.unpack('<I',u.mem_read(symbols['audiosent'],4))[0]==1
for i in range(20):call('Poll')
assert struct.unpack('<I',u.mem_read(symbols['audiosent'],4))[0]==1
cases.append(dict(name='default audio on once and polling never sends audio',passed=True))
for authority in (6,10,0x13,0x14,0x15,0x16):
 setv('controller_default_started',0);setv('mockauthority',authority);before=struct.unpack('<I',u.mem_read(symbols['audiosent'],4))[0];call('Start');call('Start');assert struct.unpack('<I',u.mem_read(symbols['audiosent'],4))[0]==before+1
 cases.append(dict(name='default audio once for native source '+hex(authority),passed=True))
for authority in (0,0x12,0xff):
 setv('controller_default_started',0);setv('mockauthority',authority);before=struct.unpack('<I',u.mem_read(symbols['audiosent'],4))[0];call('Start');assert struct.unpack('<I',u.mem_read(symbols['audiosent'],4))[0]==before
 cases.append(dict(name='default audio not sent for unclassified source '+hex(authority),passed=True))
# Execute the recovered OEM getter machine code itself, including pointer ABI.
import pefile
for dll,obj,fields,expected in [
 ('LibRadio.dll',0x10708c,[(0x18,0x81,1),(0x1c,1,4),(0x28,0x710000,4)],{'lRadioGetBand':0x81,'lRadioGetRadioStatusData':0x710080}),
 ('LibSound.dll',0x104060,[(8,1,4),(0x3c,23,4),(0x2c,-1,4),(0x50,1,4)],{'lSoundGetSoundAuthority':1,'lSoundGetVolumeValue':23,'lSoundGetMuteValue':0xffffffff,'lSoundGetBasicStatusReceived':1})]:
 pe=pefile.PE(str(next((ROOT/'My Device').rglob(dll))));image=pe.get_memory_mapped_image();base=pe.OPTIONAL_HEADER.ImageBase
 native=Uc(UC_ARCH_ARM,UC_MODE_ARM);native.mem_map(base,(len(image)+4095)&~4095);native.mem_write(base,image);native.mem_map(0x700000,0x20000)
 for off,val,size in fields:native.mem_write(obj+off,(val&((1<<(size*8))-1)).to_bytes(size,'little'))
 exports={e.name.decode():base+e.address for e in pe.DIRECTORY_ENTRY_EXPORT.symbols if e.name}
 actual={}
 for name,result in expected.items():
  native.reg_write(UC_ARM_REG_SP,0x71fff0);native.reg_write(UC_ARM_REG_LR,0x71f000);native.emu_start(exports[name],0x71f000,count=100);actual[name]=native.reg_read(UC_ARM_REG_R0);assert actual[name]==result,(name,actual[name])
 cases.append(dict(name='Original OEM '+dll+' cached getter ABI',actual=actual,passed=True))
# OEM UI operation-label selection itself: both4/5 select English string003.Seek.
from unicorn import UC_HOOK_CODE
pe=pefile.PE(str(ROOT/'My Device/DiskA/application/AV/HGAMedia.exe'));image=pe.get_memory_mapped_image();base=pe.OPTIONAL_HEADER.ImageBase
native=Uc(UC_ARCH_ARM,UC_MODE_ARM);native.mem_map(base,(len(image)+4095)&~4095);native.mem_write(base,image)
labels=[]
def string_hook(cpu,address,size,data):
 labels.append(cpu.reg_read(UC_ARM_REG_R0));cpu.reg_write(UC_ARM_REG_PC,cpu.reg_read(UC_ARM_REG_LR))
native.hook_add(UC_HOOK_CODE,string_hook,begin=0x93cb4,end=0x93cb4)
for state,label in ((4,3),(5,3),(6,12),(7,1),(8,4)):
 native.reg_write(UC_ARM_REG_R3,state);native.emu_start(0x5c678,0x5c6c4,count=100);assert labels[-1]==label
 cases.append(dict(name='original OEM operation label state '+str(state),labelIndex=label,passed=True))
assert '003.Seek' in (ROOT/'My Device/DiskA/application/AV/0x0409.txt').read_text(encoding='utf-16')
report=dict(method='Actual v7controller source compiled to ARMv4T and executed in Unicorn with changing OEM-cache getters',physicalDeviceTested=False,cases=cases)
(ROOT/'analysis/tests/v7-controller-sync-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
