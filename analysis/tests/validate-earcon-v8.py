"""Execute the actual experimental earcon state machine as ARMv4T."""
from pathlib import Path
import sys,subprocess,struct,json
ROOT=Path(__file__).resolve().parents[2];sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import *
BUILD=ROOT/'analysis/tests/earcon-v8-build';BUILD.mkdir(exist_ok=True)
source=r"""
typedef unsigned int U32;typedef unsigned short W;typedef void *H;typedef int(*GETTER)(void);
#define L(s) ((const W*)L##s)
U32 now=100,transport=1;W lastlog[220];int logcount;
static void logline(const W *s){int i=0;while(s[i]&&i<219){lastlog[i]=s[i];i++;}lastlog[i]=0;logcount++;}
static H GetModuleHandleW(const W *n){return (H)1;}
static void *GetProcAddressW(H,const W*);
static void *oemexport(H m,const W*n){return m?GetProcAddressW(m,n):0;}
static int controller_transport(void){return transport;}
static U32 GetTickCount(void){return now;}
"""
source+=(ROOT/'usb-sky-menu/source-v8/earcon.c').read_text()
source+=r"""
int knownsound=1,knowncall=1,voicebusy=0,callbusy=0,countdev=2,queryfail=0,failstage=0,missing=0;
int querycount,opencount,preparecount,writecount,resetcount,closecount,badabi,firstsample;
int sendcount,lastdevice,lastfunction,lastlength,lastpayload;
short input[22001]={10,20,30};
unsigned char packet[4]={0xd0,1,0x13,0};EARCONCOPY envelope={0,3,packet};
U32 countfn(void){return countdev;}
U32 capsfn(U32 d,void*p,U32 size){if(d!=1||size!=84)badabi++;return 0;}
U32 openfn(H*h,U32 d,const void*p,U32 cb,U32 instance,U32 flags){const EARCONFMT*f=p;if(d!=1||f->tag!=1||f->channels!=1||f->rate!=22000||f->bits!=16||f->align!=2||f->bytes!=44000||cb||instance)badabi++;if(flags==1){querycount++;return queryfail;}if(flags)badabi++;opencount++;if(failstage==1)return 1;*h=(H)900;return 0;}
U32 preparefn(H h,void*p,U32 n){if(h!=(H)900||n!=32)badabi++;preparecount++;((EARCONHDR*)p)->flags=2;return failstage==2;}
U32 writefn(H h,void*p,U32 n){EARCONHDR*header=p;if(h!=(H)900||n!=32)badabi++;firstsample=((short*)header->data)[0];writecount++;return failstage==3;}
U32 unpreparefn(H h,void*p,U32 n){if(h!=(H)900||n!=32)badabi++;return 0;}
U32 resetfn(H h){if(h!=(H)900)badabi++;resetcount++;ear_header.flags|=1;return 0;}
U32 closefn(H h){if(h!=(H)900)badabi++;closecount++;return failstage==4;}
void sendfn(U32 d,U32 f,U32 n,const void*p){sendcount++;lastdevice=d;lastfunction=f;lastlength=n;lastpayload=*(const unsigned char*)p;}
int voicefn(void){return voicebusy;}int callfn(void){return callbusy;}int soundknownfn(void){return knownsound;}int callknownfn(void){return knowncall;}
int equal(const W*a,const W*b){while(*a&&*a==*b){a++;b++;}return *a==*b;}
static void *GetProcAddressW(H h,const W*n){if(missing)return 0;
#define MATCH(s,fn) if(equal(n,L(s)))return (void*)fn;
MATCH("waveOutGetNumDevs",countfn) MATCH("waveOutGetDevCaps",capsfn) MATCH("waveOutOpen",openfn)
MATCH("waveOutPrepareHeader",preparefn) MATCH("waveOutUnprepareHeader",unpreparefn) MATCH("waveOutWrite",writefn)
MATCH("waveOutReset",resetfn) MATCH("waveOutClose",closefn) MATCH("lCommSendData",sendfn)
MATCH("lSoundGetVUIStatus",voicefn) MATCH("lSoundGetBasicStatusReceived",soundknownfn)
MATCH("ITMUGetIsBTCall",callfn) MATCH("lTMUGetReceiveBasicStatus",callknownfn)
return 0;}
void Entry(void){earcon_init();}void Request(void){earcon_request(input,3);}void Oversize(void){earcon_request(input,22001);}
void Observe(void){earcon_observe(0x4a,(U32)&envelope);}void Update(void){earcon_update(now);}void Close(void){earcon_close();}
void Done(void){ear_header.flags|=1;}
"""
(BUILD/'harness.c').write_text(source)
(BUILD/'layout.ld').write_text('ENTRY(Entry)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
subprocess.run([str(zig),'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O0','-fshort-wchar','-ffreestanding','-fno-builtin','-c',str(BUILD/'harness.c'),'-o',str(BUILD/'harness.o')],check=True,capture_output=True)
subprocess.run([str(zig),'build-exe',str(BUILD/'harness.o'),'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',str(BUILD/'layout.ld'),'-fentry=Entry','-femit-bin='+str(BUILD/'harness.elf')],check=True,capture_output=True)
with (BUILD/'harness.elf').open('rb') as f:
 elf=ELFFile(f);sections=[(s['sh_addr'],s.data()) for s in elf.iter_sections() if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS'];symbols={s.name:s['st_value'] for s in elf.get_section_by_name('.symtab').iter_symbols()}
class Fixture:
 def __init__(self):
  self.u=Uc(UC_ARCH_ARM,UC_MODE_ARM);self.u.mem_map(0x10000,0x50000);self.u.mem_map(0x700000,0x20000)
  for a,d in sections:self.u.mem_write(a,d)
 def call(self,name):
  self.u.reg_write(UC_ARM_REG_SP,0x71fff0);self.u.reg_write(UC_ARM_REG_LR,0x5fff0);self.u.emu_start(symbols[name],0x5fff0,count=200000)
  assert not self.get('badabi')
 def set(self,name,v):self.u.mem_write(symbols[name],struct.pack('<I',v&0xffffffff))
 def get(self,name):return struct.unpack('<I',self.u.mem_read(symbols[name],4))[0]
 def ack(self,fn):self.u.mem_write(symbols['packet'],bytes([0xd0,1,fn,0]));self.call('Observe')
 def packet(self):return [self.get(n) for n in ('lastdevice','lastfunction','lastlength','lastpayload')]
cases=[]
def passed(name):cases.append(dict(name=name,passed=True))
f=Fixture();f.call('Entry');assert f.get('querycount')==1 and f.get('ear_ready')==1 and f.get('opencount')==0
f.call('Request');assert f.get('sendcount')==0;passed('Read-only explicit device1 query; unknown initial route suppresses playback')
f.ack(0x12);f.call('Request');assert f.get('sendcount')==0;passed('Observed external START holds earcons')
f.ack(0x13);f.call('Request');assert f.packet()==[0xd0,0xfd,1,2] and f.get('writecount')==0
f.u.mem_write(symbols['input'],struct.pack('<h',99));f.ack(0x12);assert f.get('writecount')==1 and f.get('firstsample')==10 and f.get('ear_owned')==1
f.call('Request');assert f.get('sendcount')==1;passed('START ACK precedes playback; PCM copied; rapid request cannot overwrite owned sample')
f.call('Done');f.call('Update');assert f.packet()==[0xd0,0xfd,1,3] and f.get('resetcount')==1 and f.get('closecount')==1
f.ack(0x13);assert f.get('ear_state')==0 and f.get('ear_nav_known')==1 and f.get('ear_owned')==0;passed('WAVE_DONE resets/closes PCM and releases acknowledged lease')
for flag in ('voicebusy','callbusy','knownsound','knowncall','transport'):
 f=Fixture();f.call('Entry');f.ack(0x13);f.set(flag,1 if flag.endswith('busy') else 0);f.call('Request');assert not f.get('sendcount');passed('Suppressed by '+flag)
for option,value in [('missing',1),('countdev',1),('queryfail',1)]:
 f=Fixture();f.set(option,value);f.call('Entry');f.ack(0x13);f.call('Request');assert not f.get('sendcount') and not f.get('opencount');passed('Unavailable device/API '+option)
f=Fixture();f.call('Entry');f.ack(0x13);f.call('Oversize');assert not f.get('sendcount');passed('Oversized PCM is rejected before lease')
f=Fixture();f.call('Entry');f.ack(0x13);f.call('Request');f.set('now',4000);f.call('Update');assert f.get('sendcount')==1 and not f.get('ear_owned') and not f.get('ear_nav_known');passed('Unacknowledged START timeout never sends foreign END')
f=Fixture();f.call('Entry');f.ack(0x13);f.call('Request');f.call('Close');assert f.get('sendcount')==1;f.ack(0x12);assert f.packet()==[0xd0,0xfd,1,3] and not f.get('writecount');passed('Closing while START pending releases on late ACK without playing')
f=Fixture();f.call('Entry');f.ack(0x13);f.call('Request');f.ack(0x12);f.call('Close');assert f.packet()==[0xd0,0xfd,1,3] and f.get('closecount')==1;passed('Closing active playback cleans PCM and releases own lease')
for fail in (1,2,3):
 f=Fixture();f.set('failstage',fail);f.call('Entry');f.ack(0x13);f.call('Request');f.ack(0x12);assert f.packet()==[0xd0,0xfd,1,3] and f.get('ear_state')==3;passed('PCM error releases acknowledged route stage '+str(fail))
f=Fixture();f.call('Entry');f.ack(0x13);f.call('Request');f.ack(0x12);f.set('callbusy',1);f.call('Update');assert f.packet()==[0xd0,0xfd,1,3];passed('New call aborts owned playback and releases route')
f.set('now',4000);f.call('Update');assert not f.get('ear_nav_known') and f.get('sendcount')==2;passed('END timeout becomes unknown without repeated writes')
f=Fixture();f.call('Entry');f.ack(0x13);f.call('Request');f.ack(0x12);f.set('failstage',4);f.call('Close');assert f.packet()==[0xd0,0xfd,1,3] and not f.get('ear_ready') and f.get('ear_wave')==900
f.ack(0x13);f.call('Request');assert f.get('sendcount')==2;f.set('failstage',0);f.call('Close');assert not f.get('ear_wave');passed('Close failure retains handle and disables reuse until successful cleanup')
f=Fixture();f.call('Entry');f.u.mem_write(symbols['packet'],bytes([0xd0,2,0x13,0]));f.call('Observe');assert not f.get('ear_nav_known');passed('Malformed COPYDATA framing does not establish idle')
report=dict(physicalDeviceTested=False,method='Actual source-v8/earcon.c ARMv4T code with explicit device1 multimedia and native-route fixtures',limitations=['Unknown navigation state suppresses sounds until observed END','ACKs lack request IDs; simultaneous owner requests cannot be distinguished','Closing unacknowledged START relies on continuing observer for late ACK cleanup'],cases=cases)
(ROOT/'analysis/tests/v8-earcon-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
