"""Compile the actual v7 controller to ARM and exercise OEM-cache changes."""
from pathlib import Path
import sys,subprocess,struct,json
ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import *
BUILD=ROOT/'analysis/tests/controller-open-v8-build';BUILD.mkdir(exist_ok=True)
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
int transportavailable=1;
H FindWindowW(const W*a,const W*b){return transportavailable?(H)1:0;}
""".replace('\\"','"')
source+=(ROOT/'usb-sky-menu/source-v8/controller.c').read_text()
source+=r"""
int statussent=0;void statusfn(void){statussent++;}
int mockband=0x81,mockvolume=12,mockmute=-1,mockauthority=1,mockbasic=1,audiosent=0;
unsigned char record[128]={0};
int bandfn(void){return mockband;}int volumefn(void){return mockvolume;}
int mutefn(void){return mockmute;}int authorityfn(void){return mockauthority;}
int basicfn(void){return mockbasic;}const unsigned char *recordfn(void){return record;}
void audiofn(void){audiosent++;}
void Entry(void){getband=bandfn;getvolume=volumefn;getmute=mutefn;getauthority=authorityfn;getbasic=basicfn;getradiostatus=recordfn;audioon=audiofn;soundstatusrequest=statusfn;}
void DisableAudio(void){audioon=0;}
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
def count(name):return struct.unpack('<I',u.mem_read(symbols[name],4))[0]
setv('mockauthority',0x20);call('Poll');assert call('Active')==3 and wide('Source')=='Bluetooth'
cases.append(dict(name='verified Bluetooth authority uses fourth source with Bluetooth label',passed=True))
for authority in (0,1,6,10,0x12,0x13,0x14,0xff):
 for mute in (-1,-2,-3):
  setv('controller_default_started',0);setv('mockauthority',authority);setv('mockmute',mute);setv('mockbasic',1)
  before=count('audiosent');refresh=count('statussent');call('Start');call('Start')
  for i in range(5):call('Poll')
  assert count('audiosent')==before+1 and count('statussent')==refresh+1
  assert signed(count('controller_mute'))==mute
  cases.append(dict(name='explicit opening enable authority '+hex(authority)+' mute '+str(mute),audioRequests=1,statusRequests=1,cacheUnchanged=True,passed=True))
setv('controller_default_started',0);setv('mockbasic',0);before=count('audiosent');call('Start');assert count('audiosent')==before+1
cases.append(dict(name='opening enable when cached status absent',passed=True))
setv('controller_default_started',0);setv('transportavailable',0);before=count('audiosent');refresh=count('statussent');call('Start');assert count('audiosent')==before and count('statussent')==refresh
cases.append(dict(name='missing transport sends neither command nor status',passed=True));setv('transportavailable',1)
setv('controller_default_started',0);call('DisableAudio');before=count('audiosent');call('Start');assert count('audiosent')==before
cases.append(dict(name='missing export sends no request',passed=True));call('Entry')
setv('mockbasic',1);setv('mockmute',-2);call('Poll');assert signed(count('controller_mute'))==-2
setv('mockmute',-1);call('Poll');assert signed(count('controller_mute'))==-1
cases.append(dict(name='MCU cached acknowledgement changes state only when getter changes',passed=True))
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
# Original OEM audio-on and basic-status request packet proof.
from unicorn import UC_HOOK_CODE
pe=pefile.PE(str(next((ROOT/'My Device').rglob('LibSound.dll'))));image=pe.get_memory_mapped_image();base=pe.OPTIONAL_HEADER.ImageBase
native=Uc(UC_ARCH_ARM,UC_MODE_ARM);native.mem_map(base,(len(image)+4095)&~4095);native.mem_write(base,image);native.mem_map(0x500000,0x10000);native.mem_map(0x700000,0x20000)
imports={};nextstub=0x500000
for lib in pe.DIRECTORY_ENTRY_IMPORT:
 for imp in lib.imports:
  imports[nextstub]=imp.name.decode() if imp.name else str(imp.ordinal);native.mem_write(imp.address,struct.pack('<I',nextstub));nextstub+=4
packets=[];queued_register=0
def packet_hook(cpu,address,size,data):
 name=imports[address];assert name=='lCommSendData',name
 args=[cpu.reg_read(r) for r in (UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)]
 packets.append(dict(device=args[0],function=args[1],payload=bytes(cpu.mem_read(args[3],args[2])).hex() if args[2] else ''))
 cpu.reg_write(UC_ARM_REG_R0,queued_register);cpu.reg_write(UC_ARM_REG_PC,cpu.reg_read(UC_ARM_REG_LR))
native.hook_add(UC_HOOK_CODE,packet_hook,begin=0x500000,end=0x50ffff)
exports={e.name.decode():base+e.address for e in pe.DIRECTORY_ENTRY_EXPORT.symbols if e.name}
for queued_register in (0,0xfeed):
 for name,expected in [('lSoundSendAudioOnCode',dict(device=0xd0,function=0xa2,payload='01')),('lSoundRequestBasicStatus',dict(device=0xd0,function=0x49,payload=''))]:
  native.reg_write(UC_ARM_REG_SP,0x71fff0);native.reg_write(UC_ARM_REG_LR,0x71f000);native.emu_start(exports[name],0x71f000,count=1000);assert packets[-1]==expected
  cases.append(dict(name='Original OEM '+name+' queue-register '+hex(queued_register),packet=packets[-1],passed=True))
report=dict(method='Actual v8controller source compiled to ARMv4T; explicit opening enable and asynchronous cached state validated; original OEM getter/export code executed separately',physicalDeviceTested=False,cases=cases)
(ROOT/'analysis/tests/v8-controller-open-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
