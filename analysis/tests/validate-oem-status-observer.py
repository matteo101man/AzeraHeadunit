"""Compile production read-only observer to ARM and execute bounded ring fixtures."""
from pathlib import Path
import sys,struct,subprocess,json
ROOT=Path(__file__).resolve().parents[2];sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import *
build=ROOT/'analysis/tests/status-observer-build';build.mkdir(exist_ok=True)
src=r"""
typedef unsigned int U32;typedef unsigned short W;typedef void*H;
#define L(s) ((const W*)L##s)
static int controller_authority=1,controller_band=-1,controller_frequency=-1,controller_active_source=-1;
static int controller_seek_active,controller_seek_direction=-1,controller_volume=-1,controller_mute=-1,controller_basic_received;
static void logline(const W*s){}
static W *controller_copy(W*out,const W*src){while(*src)*out++=*src++;*out=0;return out;}
static W *controller_number(W*out,U32 value){W tmp[10];int n=0;do{tmp[n++]=(W)('0'+value%10);value/=10;}while(value);while(n)*out++=tmp[--n];*out=0;return out;}
static W *controller_signed_number(W*out,int value){if(value<0){*out++='-';value=-value;}return controller_number(out,(U32)value);}
static U32 GetTickCount(void){return 1234;}
static H GetModuleHandleW(const W*s){return (H)1;}
static unsigned char packet[259];static int reads,lastslot,missing;
static const unsigned char *Get(int slot){reads++;lastslot=slot;return missing?0:packet;}
static void *oemexport(H h,const W*s){return Get;}
"""
src+=(ROOT/'usb-sky-menu/source-safe-scene/oem-status-observer.c').read_text(encoding='utf-8')
src+=r"""
void Init(void){controller_observer_init();reads=0;controller_band=controller_frequency=controller_volume=controller_mute=-1;controller_basic_received=0;controller_authority=1;}
void Observe(unsigned int m,unsigned int e){controller_observe(m,e);}
void Apply(void){controller_observer_apply();}
"""
(build/'harness.c').write_text(src,encoding='utf-8');(build/'layout.ld').write_text('ENTRY(Init)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
z=ROOT/'analysis/collector-tools/ziglang/zig.exe'
subprocess.run([str(z),'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O0','-fshort-wchar','-ffreestanding','-fno-builtin','-c',str(build/'harness.c'),'-o',str(build/'harness.o')],check=True,capture_output=True)
subprocess.run([str(z),'build-exe',str(build/'harness.o'),'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',str(build/'layout.ld'),'-fentry=Init','-femit-bin='+str(build/'harness.elf')],check=True,capture_output=True)
with (build/'harness.elf').open('rb') as f:
 elf=ELFFile(f);sections=[(s['sh_addr'],s.data()) for s in elf.iter_sections() if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS'];symbols={s.name:s['st_value'] for s in elf.get_section_by_name('.symtab').iter_symbols()}
u=Uc(UC_ARCH_ARM,UC_MODE_ARM);u.mem_map(0x10000,0x50000);u.mem_map(0x700000,0x20000)
for a,d in sections:u.mem_write(a,d)
def call(n,*args):
 u.reg_write(UC_ARM_REG_SP,0x71fff0);u.reg_write(UC_ARM_REG_LR,0x5fff0)
 for r,v in zip((UC_ARM_REG_R0,UC_ARM_REG_R1),args):u.reg_write(r,v)
 u.emu_start(symbols[n],0x5fff0,count=10000)
def setv(n,v):u.mem_write(symbols[n],struct.pack('<I',v&0xffffffff))
def get(n):
 v=struct.unpack('<I',u.mem_read(symbols[n],4))[0];return v if v<0x80000000 else v-0x100000000
def feed(dev,op,data,length=None,event=None,message=0xb003):
 raw=bytes([dev,len(data)+1 if length is None else length,op])+bytes(data)
 u.mem_write(symbols['packet'],raw+bytes(259-len(raw)));before=bytes(u.mem_read(symbols['packet'],259));call('Observe',message,0x500|dev if event is None else event);assert bytes(u.mem_read(symbols['packet'],259))==before;call('Apply')
cases=[]
def done(name):cases.append(dict(name=name,passed=True))
for band,channel,half,expected in [(0x71,0,0,530),(0x71,35,0,880),(0x81,0,0,8750),(0x81,56,1,9875),(0x82,128,0,11310)]:
 call('Init');data=[band,channel,0x40,half<<1]+[0]*11;feed(band,0x59,data);assert get('controller_frequency')==expected;assert get('controller_seek_active')==1;assert get('observer_radio_at')==1234;done('AM/FM59 '+hex(band)+' frequency '+str(expected))
call('Init');feed(0x81,0x59,[0x81,1,0,0]+[0]*11);assert get('controller_seek_active')==0;done('Nonseeking packet clears seeking')
for label,kwargs in [('Wrongmessage',dict(message=0x4a)),('Slot80',dict(event=0x5081)),('Non16bit',dict(event=0x100581)),('Eventdevice mismatch',dict(event=0x571)),('Truncated radio',dict(length=15))]:
 call('Init');feed(0x81,0x59,[0x81,1,0,0]+[0]*11,**kwargs);assert get('controller_frequency')==-1;done(label)
call('Init');setv('missing',1);feed(0x81,0x59,[0x81]*15);assert get('controller_frequency')==-1;setv('missing',0);done('Missing ring slot safe')
call('Init');feed(0x81,0x59,[0x82,1,0,0]+[0]*11);assert get('controller_frequency')==8770;done('Outer radio device may differ from native payload band')
call('Init');feed(0x70,0x59,[0x81,1,0,0]+[0]*11);assert get('controller_frequency')==8770;done('Generic outer radio device uses payload band')
call('Init');setv('controller_authority',6);feed(0x81,0x59,[0x81,1,0,0]+[0]*11);assert get('controller_frequency')==-1;setv('controller_authority',1);call('Apply');assert get('controller_frequency')==-1;done('Satellite does not become radio or retain stale session')
call('Init');feed(0xd0,0xb1,[0x4e]);assert get('controller_volume')==14 and get('controller_basic_received')==0;done('Volume event independent from latched basic cache')
for raw,expected in [(1,-1),(0,-2),(2,-2),(0x99,-3)]:
 call('Init');feed(0xd0,0xb2,[raw]);assert get('controller_mute')==expected;done('Mute enum '+hex(raw))
call('Init');feed(0xd0,0xb2,[0x99]);feed(0xd0,0xb1,[15]);assert get('controller_mute')==-3;done('Recognition mute preserved on volume')
call('Init');feed(0xd0,0xb2,[2]);feed(0xd0,0xb1,[15]);assert get('controller_mute')==-1;done('Ordinary mute clears on volume as OEM does')
call('Init');feed(0xd0,0x59,[21,1]+[0]*10);assert get('controller_volume')==21 and get('controller_mute')==-1 and get('controller_basic_received')==1;done('Sound basic59')
call('Init');feed(0xd0,0x59,[21,1]+[0]*10,length=12);assert get('controller_basic_received')==0;done('Truncated sound basic refused')
call('Init');feed(0xd0,0xb2,[0x77]);assert get('controller_mute')==-1 and get('observer_mute_valid')==0;done('Unknown mute enum stays unknown')
# Independently execute original LibRadio frequency arithmetic, not a mirror model.
import pefile
radio=pefile.PE(str(next((ROOT/'My Device').rglob('LibRadio.dll'))));img=radio.get_memory_mapped_image();base=radio.OPTIONAL_HEADER.ImageBase
native=Uc(UC_ARCH_ARM,UC_MODE_ARM);native.mem_map(base,(len(img)+4095)&~4095);native.mem_write(base,img);native.mem_map(0x700000,0x30000)
obj=0x700000;records=0x710000;native.mem_write(obj+0x28,struct.pack('<I',records))
for band,channel,half,expected in [(0x71,0,0,530),(0x71,35,0,880),(0x81,0,0,8750),(0x81,56,1,9875),(0x82,128,0,11310)]:
 for reg,val in [(UC_ARM_REG_R4,channel),(UC_ARM_REG_R5,half),(UC_ARM_REG_R6,obj),(UC_ARM_REG_R8,1),(UC_ARM_REG_R9,band)]:native.reg_write(reg,val)
 native.emu_start(0x103808,0x10385c,count=100)
 actual=struct.unpack('<I',native.mem_read(records+128,4))[0];assert actual==expected,(band,actual,expected)
 done('Original ARM frequency arithmetic '+str(expected))
native.mem_write(obj+0x1c,struct.pack('<I',0));native.reg_write(UC_ARM_REG_R0,obj);native.reg_write(UC_ARM_REG_LR,0x72fff0)
native.emu_start(0x102308,0x72fff0,count=100);assert native.reg_read(UC_ARM_REG_R0)==records
done('Original getter selects active index independently of incoming record index')
report=dict(method='Production observer compiled ARMv4T, executing queued ring getter fixtures with original packet immutability assertions',physicalDeviceTested=False,noOemWrites=True,cases=cases)
(ROOT/'analysis/tests/oem-status-observer-validation.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8');print(str(len(cases))+' observer ARM cases passed')

