"""Integrated production ARM worker fault tests. CE APIs and reader scheduling
are fixtures; the worker, ownership preflight, MIM backend and core run unchanged.
"""
from pathlib import Path
import hashlib,json,re,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
BUILD=HERE/'build/controller-tests';BUILD.mkdir(parents=True,exist_ok=True)
def capture_sources(path,seen=None):
 seen=set() if seen is None else seen;path=path.resolve()
 if path in seen:return seen
 seen.add(path)
 for include in re.findall(r'^#include "([^"]+)"',path.read_text(),re.M):capture_sources(path.parent/include,seen)
 return seen
source_hashes={p.relative_to(HERE).as_posix():hashlib.sha256(p.read_bytes()).hexdigest() for p in capture_sources(HERE/'runtime/ce-runtime.c')}
(BUILD/'harness.c').write_text(r'''#include "../../runtime/ce-runtime.c"
#define LIBRARY 1
#define FACTORY 2
#define PORT 4
#define READER 8
#define WRITE 16
#define SHORT 32
#define NO_PEER 64
#define DISCONNECT 128
#define CLOSE 256
#define JOIN 512
#define LOCK 1024
#define OWNER 2048
#define API 4096
#define FIRST 8192
#define QUERY_WRITE 16384
#define QUERY_SHORT 32768
#define RADIO 2097152
#define RADIO_EARLY 4194304
#define RADIO_OFF 8388608
#define RADIO_SHORT 16777216
#define RADIO_LONG 33554432
GM_U32 radio_late_capable,radio_recall_result,radio_store_result,radio_source=0x81,radio_stage,radio_capable_seen,radio_seek_result,radio_off_at,wlog_n;GM_U8 wlog[160][8];
GM_U32 flags,now,next_handle=10,kind[128],signaled[128],locked[128],writes,opens,closes,violations,lock_fault,worker_result,init_completed,vui_started,vui_writes,vui_begin_result;
static GM_H handle(GM_U32 k){GM_U32 h=++next_handle;kind[h]=k;return (GM_H)h;}
static void io(void){if(gm_lock&&locked[(GM_U32)gm_lock])violations++;}
static void inject(const GM_U8*p,GM_U32 n){GM_MIM_PACKET*q=&gm_link.ring[(gm_link.head+gm_link.count)%GM_MIM_RING];GM_U32 i;q->size=n;for(i=0;i<n;i++)q->bytes[i]=p[i];gm_link.count++;}
GM_H CreateMutexW(void*a,int b,const GM_W*c){(void)a;(void)b;if(c&&gm_owner_eq(c,GM_L("GMarket-MIM1-owner-v1"))&&(flags&OWNER))return 0;return handle(1);}
GM_H CreateEventW(void*a,int b,int c,const GM_W*d){GM_H h;(void)a;(void)b;(void)d;h=handle(2);signaled[(GM_U32)h]=c;return h;}
GM_H CreateThread(void*a,GM_U32 b,GM_U32(*c)(void*),void*d,GM_U32 e,GM_U32*f){(void)a;(void)b;(void)d;(void)e;(void)f;io();if(c==gm_mim_reader&&(flags&READER))return 0;return handle(3);}
GM_U32 WaitForSingleObject(GM_H h,GM_U32 ms){GM_U32 id=(GM_U32)h;
 if(h==gm_wake){now+=ms?ms:1;
  if(flags&RADIO){
   if(radio_stage==0&&(flags&RADIO_EARLY)&&gm_core.boot.phase==GM_BOOT_HANDOFF&&gm_status_init.phase!=GM_INIT_SUBMITTED){GM_U8 on[7]={0xe0,5,0x14,0x81,0,0,0};inject(on,7);radio_stage=10;}
   if((radio_stage==0||radio_stage==11)&&gm_status_init.phase==GM_INIT_SUBMITTED){GM_U8 on[7]={0xe0,5,0x14,(GM_U8)radio_source,0,0,0};inject(on,7);radio_stage=1;}
   if(radio_stage==10&&gm_status_init.phase==GM_INIT_SUBMITTED&&now>=gm_status_init.started_at+60)radio_stage=11;
   if(gm_radio_capable(&gm_radio,now))radio_capable_seen=1;
   if(radio_stage==1&&gm_radio_capable(&gm_radio,now)){radio_stage=2;gm_runtime_command(GM_SEEK,1);}
   if(radio_stage==2&&gm_radio.result==GM_RADIO_OBSERVED){radio_seek_result=gm_radio.result;radio_stage=3;radio_off_at=now;}
   if(radio_stage==3&&(flags&RADIO_LONG)){radio_stage=5;gm_runtime_preset(3,0);}
   if(radio_stage==5&&gm_radio.operation==GM_RADIO_RECALL&&gm_radio.result==GM_RADIO_OBSERVED){radio_recall_result=gm_radio.result;radio_stage=6;gm_runtime_preset(1,1);}
   if(radio_stage==6&&gm_radio.operation==GM_RADIO_STORE&&gm_radio.result==GM_RADIO_OBSERVED){radio_store_result=gm_radio.result;radio_stage=7;}
   if((flags&RADIO_LONG)&&now>=5500&&gm_radio_capable(&gm_radio,now))radio_late_capable=1;
   if(radio_stage==3&&(flags&RADIO_OFF)&&now>=radio_off_at+40){GM_U8 off[5]={0xe0,3,0x15,0,1};inject(off,5);radio_stage=4;}
  }
  if((flags&65536)&&!vui_started&&gm_status_init.phase==GM_INIT_SUBMITTED){vui_started=1;gm_runtime_vui_display(5,3);vui_begin_result=gm_runtime_vui_request(0);}
  return signaled[id]?0:258;}
 if(gm_status_init.phase==GM_INIT_SUBMITTED&&gm_status_init.submitted==3)init_completed=1;
 if(h==gm_stop)return now>=(flags&NO_PEER?6000u:flags&RADIO_LONG?6000u:flags&RADIO?900u:400u)?0:258;
 if(h==gm_lock){if((flags&LOCK)&&writes&&!lock_fault){lock_fault=1;return 258;}locked[id]=1;return 0;}
 if(h==gm_link.reader){if(ms){io();return flags&JOIN?258:0;}return (flags&DISCONNECT)&&now>=200?0:258;}
 if(kind[id]==1){locked[id]=1;return 0;}
 if(kind[id]==2)return signaled[id]?0:258;
 return 0;
}
int ReleaseMutex(GM_H h){locked[(GM_U32)h]=0;return 1;}
int EventModify(GM_H h,GM_U32 v){signaled[(GM_U32)h]=v==3;return 1;}
int CloseHandle(GM_H h){if(h==gm_link.port){io();closes++;if(flags&CLOSE)return 0;}kind[(GM_U32)h]=0;return 1;}
GM_U32 GetTickCount(void){return now;}
GM_U32 GetLastError(void){return 777;}
void ExitThread(GM_U32 code){(void)code;}
GM_H CreateFileW(const GM_W*a,GM_U32 b,GM_U32 c,void*d,GM_U32 e,GM_U32 f,GM_H g){(void)a;(void)b;(void)c;(void)d;(void)e;(void)f;(void)g;io();opens++;return flags&PORT?(GM_H)0xffffffffu:handle(4);}
int ReadFile(GM_H h,void*p,GM_U32 n,GM_U32*out,void*x){(void)h;(void)p;(void)n;(void)x;io();*out=0;return 0;}
int WriteFile(GM_H h,const void*p,GM_U32 n,GM_U32*out,void*x){const GM_U8*b=p;static const GM_U8 ready[3]={0xe0,1,0x13},acc[4]={0xe0,2,0x12,1},volume[4]={0xd0,2,0xb1,23};GM_U32 i;(void)h;(void)x;io();writes++;*out=flags&SHORT?n-1:n;
 if(wlog_n<160){for(i=0;i<8;i++)wlog[wlog_n][i]=i<n?b[i]:0;wlog_n++;}
 if((flags&RADIO)&&(b[0]==0x71||b[0]==0x81||b[0]==0x82)){
  if((flags&RADIO_SHORT)&&b[2]==0x64){*out=n-1;return 1;}
  if(b[2]==0x49||b[2]==0x27||b[2]==0x2a){GM_U8 basic[18]={0};basic[0]=b[0];basic[1]=16;basic[2]=0x59;basic[3]=b[0];basic[4]=b[2]==0x27?24:b[2]==0x2a?2:20;basic[6]=2;inject(basic,18);}
  if(b[2]==0x4a||b[2]==0x29){GM_U8 pre[75]={0};pre[0]=b[0];pre[1]=73;pre[2]=0x5a;pre[3]=b[0];for(i=0;i<6;i++)pre[4+i]=(GM_U8)i;pre[10]=42;inject(pre,75);}
 }
 if((flags&65536)&&b[0]==0xeb&&b[2]==0xfe){GM_U8 info[6]={0xeb,4,0x74,0x71,0x81,1};vui_writes++;if(!(flags&131072))inject(info,6);}
 if((flags&65536)&&b[0]==0xd0&&b[2]==0xfd){GM_U8 ack[3]={0xd0,1,b[3]==4?0x14:0x15};vui_writes++;
  if(n!=(b[3]==4?6u:4u)||(b[3]==4&&(b[4]!=5||b[5]!=3)))violations++;
  if(!((flags&262144)&&b[3]==4)&&!((flags&524288)&&b[3]==5))inject(ack,3);
  if((flags&1048576)&&b[3]==4){*out=n-1;return 1;}}
 if(!(flags&(WRITE|SHORT|NO_PEER))&&b[2]==3){inject(ready,3);inject(acc,4);}
 if(!(flags&(WRITE|SHORT|NO_PEER))&&b[2]==2)inject(volume,4);
 if(writes==4&&(flags&QUERY_SHORT))*out=n-1;
 return !(flags&WRITE)&&!(writes==4&&(flags&QUERY_WRITE));
}
static GM_H snap(GM_U32 f,GM_U32 p){(void)f;(void)p;io();return (GM_H)100;}
static int first(GM_H h,void*x){GM_OP*p=x;const GM_W*s=flags&FACTORY?GM_L("HGAMedia.exe"):GM_L("Fixture.exe");GM_U32 i=0;(void)h;io();if(flags&FIRST)return 0;while((p->exe[i]=s[i]))i++;return 1;}
static int more(GM_H h,void*x){(void)h;(void)x;return 0;}
static int close_snapshot(GM_H h){(void)h;io();return 1;}
GM_H LoadLibraryW(const GM_W*p){(void)p;io();return flags&LIBRARY?0:(GM_H)101;}
int FreeLibrary(GM_H h){(void)h;io();return 1;}
void* GetProcAddressW(GM_H h,const GM_W*p){(void)h;io();if(flags&API)return 0;if(gm_owner_eq(p,GM_L("CreateToolhelp32Snapshot")))return (void*)snap;if(gm_owner_eq(p,GM_L("Process32First")))return (void*)first;if(gm_owner_eq(p,GM_L("Process32Next")))return (void*)more;return (void*)close_snapshot;}
void Entry(void){GM_U32 i;gm_zero(&gm_core,sizeof gm_core);gm_mim_zero(&gm_link);gm_lock=gm_wake=gm_stop=gm_thread=gm_singleton=gm_media_event=0;gm_sequence=0;flags=now=writes=opens=closes=violations=lock_fault=worker_result=init_completed=vui_started=vui_writes=vui_begin_result=0;next_handle=10;for(i=0;i<128;i++)kind[i]=signaled[i]=locked[i]=0;radio_source=0x81;radio_stage=radio_capable_seen=radio_seek_result=radio_off_at=wlog_n=radio_late_capable=radio_recall_result=radio_store_result=0;}
GM_U32 Start(GM_U32 mode){GM_U32 r=gm_runtime_start_mode(mode);if(r)gm_runtime_media_ready();return r;}
void ClearMediaReady(void){EventModify(gm_media_event,2);}
GM_U32 Run(void){worker_result=gm_worker(0);return worker_result;}
GM_U32 Transport(void){return gm_transport;}
GM_U32 Error(void){return gm_transport_error;}
GM_U32 Gates(void){return gm_core.state.hardware_ready|gm_core.state.initialization_ready;}
GM_U32 Valid(void){return gm_core.state.valid;}
GM_U32 Retained(void){return !!gm_link.port+!!gm_link.reader+!!gm_link.owner+!!gm_link.lock+!!gm_link.stop;}
GM_U32 Boot(void){return gm_core.boot.phase;}
GM_U32 VuiDetached(void){return !gm_vui_route.attached&&!gm_vui_route.display_valid&&gm_vui_route.use.detached&&gm_vui_route.use.submitted==0;}
GM_U32 VuiCause(void){return gm_vui_route.use.cause_error;}
GM_U32 Request(void){return gm_runtime_vui_request(0);}
GM_U32 RadioPhase(void){return gm_radio.phase;}
GM_U32 ModeSelected(void){return (GM_U32)gm_mode.selected;}
GM_U32 ViewPhase(void){return gm_radio_view.phase;}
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
regs=(UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)
def call(name,*args):
 for reg,arg in zip(regs,args):cpu.reg_write(reg,arg&0xffffffff)
 cpu.reg_write(UC_ARM_REG_SP,0x71ef00);cpu.reg_write(UC_ARM_REG_LR,0x71fff0)
 cpu.emu_start(symbols[name],0x71fff0,count=5000000)
 assert cpu.reg_read(UC_ARM_REG_PC)==0x71fff0,name+' did not return'
 return cpu.reg_read(UC_ARM_REG_R0)
def value(name):return struct.unpack('<I',cpu.mem_read(symbols[name],4))[0]
def setvalue(name,v):cpu.mem_write(symbols[name],struct.pack('<I',v))
cases=[]
def check(name,ok):
 if not ok:raise AssertionError(name)
 cases.append(name)
def scenario(name,flags,mode=1,media_ready=True):
 call('Entry');setvalue('flags',flags);check(name+' start',call('Start',mode)==1)
 if not media_ready:call('ClearMediaReady')
 result=call('Run')
 check(name+' all IO outside UI mutex',value('violations')==0)
 check(name+' readiness never inferred',call('Gates')==0)
 check(name+' VUI idle route detached with no writes',call('VuiDetached')==1)
 return result
check('normal mode worker completes',scenario('disabled',0,0)==0 and call('Transport')==0 and value('opens')==0 and value('writes')==0)
check('healthy worker closes',scenario('healthy',0)==0 and call('Transport')==5 and value('writes')==5 and value('init_completed')==1 and call('Retained')==0)
check('healthy close invalidates observations',call('Valid')==0 and call('Boot')==0)
check('media readiness required before status queries',scenario('media not ready',0,media_ready=False)==0 and value('writes')==2 and value('init_completed')==0 and call('Retained')==0)
for name,flags in (('status query write failure',16384),('status query short write',32768)):
 check(name+' closes without retry or readiness',scenario(name,flags)==0 and call('Transport')==3 and value('writes')==4 and value('init_completed')==0 and call('Retained')==0 and call('Error')==(13 if flags==32768 else 777))
for name,flags in (('library missing',1),('factory owner present',2),('process API missing',4096),('enumeration failed',8192),('owner mutex unavailable',2048)):
 check(name+' refuses hardware',scenario(name,flags)==0 and call('Transport')==3 and value('opens')==0 and value('writes')==0)
for name,flags in (('port failure',4),('reader creation failure',8)):
 check(name+' fails cleanly',scenario(name,flags)==0 and call('Transport')==3 and value('writes')==0 and call('Retained')==0)
for name,flags in (('write failure',16),('short write',32)):
 check(name+' stops without resend',scenario(name,flags)==0 and call('Transport')==3 and value('writes')==1 and call('Retained')==0 and call('Error')==(13 if flags==32 else 777))
check('bootstrap timeout closes without retry',scenario('timeout',64)==0 and call('Transport')==3 and value('writes')==1 and call('Error')==1460 and call('Retained')==0)
check('disconnect invalidates observations',scenario('disconnect',128)==0 and call('Transport')==3 and call('Valid')==0 and call('Retained')==0)
check('core contention faults connection',scenario('contention',1024)==0 and call('Transport')==3 and call('Retained')==0 and value('writes')==1)
for name,flags in (('failed close',256),('reader join timeout',512),('disconnect failed close',128|256)):
 check(name+' retains context and unknown result',scenario(name,flags)==3 and call('Transport')==4 and call('Retained')>0 and value('closes')==1)
 if flags==512:check('join timeout reason retained',call('Error')==1460)
call('Entry');check('invalid start mode refused',call('Start',3)==0 and value('opens')==0) # mode 2 is Media mode (validate-ucomh-media.py)
call('Entry');call('Start',0);check('VUI cannot request before live handoff',call('Request')==2)
for name,extra,expected_result,expected_writes in (('active grant shutdown release',0,0,3),('info pending shutdown',131072,0,1),('acquisition pending shutdown release',262144,0,3),('missing release on shutdown',524288,3,5),('short acquisition on shutdown',1048576,3,2)):
 call('Entry');setvalue('flags',65536|extra);check(name+' starts',call('Start',1)==1)
 check(name+' worker terminal result',call('Run')==expected_result)
 check(name+' exact VUI submission count',value('vui_started')==1 and value('vui_begin_result')==1 and value('vui_writes')==expected_writes)
 check(name+' no IO under mutex or bad acquisition bytes',value('violations')==0)
 check(name+' closes port without opening speech gates',call('Retained')==0 and call('Gates')==0)
 if extra==524288:check(name+' timeout retained',call('Error')==1460)
 if extra==1048576:check(name+' short-write first cause retained',call('VuiCause')==13)
def wlog():return [bytes(cpu.mem_read(symbols['wlog']+8*i,8)) for i in range(value('wlog_n'))]
def radio_writes():
 out=[]
 for w in wlog():
  if w[0]==0xe0 and w[1]==2 and w[2] in (1,4,5):out.append(w[:4].hex())
  elif w[0] in (0x71,0x81,0x82):out.append(w[:w[1]+2].hex())
 return out
call('Entry');setvalue('flags',2097152);check('radio scenario starts',call('Start',1)==1);check('radio worker stops cleanly',call('Run')==0)
check('radio: coordinator ACK then exact OEM startup, then seek',radio_writes()==['e0020481','810160','8103640000','81024981','81024a81','810127'])
check('radio: capability reached and seek outcome is observation only',value('radio_capable_seen')==1 and value('radio_seek_result')==10)
check('radio: coordinator state reset after shutdown',call('ModeSelected')==0xffffffff)
check('radio: shutdown revokes and closes',call('RadioPhase')==5 and call('ViewPhase')==5 and call('Transport')==5 and call('Retained')==0 and value('violations')==0 and call('Gates')==0)
call('Entry');setvalue('flags',2097152|4194304);call('Start',1);check('early radio source stops cleanly',call('Run')==0)
check('radio: source before initialization gets no ModeStart/ACK, later source starts',radio_writes()==['e0020481','810160','8103640000','81024981','81024a81','810127'] and value('radio_capable_seen')==1)
call('Entry');setvalue('flags',2097152|8388608);call('Start',1);check('radio power-off scenario stops cleanly',call('Run')==0)
check('radio: power-off ModeEnd(0) then E0:05 source70',radio_writes()[-2:]==['810127','e0020570'])
check('radio: power-off revokes capability',call('RadioPhase')==5 and value('violations')==0)
call('Entry');setvalue('flags',2097152);setvalue('radio_source',0xa5);call('Start',1);check('non-radio source stops cleanly',call('Run')==0)
check('radio: unavailable iPod mode gets no ACK and no radio writes',radio_writes()==[] and call('ModeSelected')==0xffffffff and value('radio_capable_seen')==0)
call('Entry');setvalue('flags',2097152|16777216);call('Start',1);check('radio short write ends worker',call('Run')==0)
check('radio: short startup write faults transport, no further radio writes',radio_writes()==['e0020481','810160','8103640000'] and call('Transport')==3 and value('radio_capable_seen')==0 and call('Retained')==0)
call('Entry');setvalue('flags',2097152|33554432);check('long radio scenario starts',call('Start',1)==1);check('long radio worker stops cleanly',call('Run')==0)
w=radio_writes();core=[x for x in w if x not in ('81024981','81024a81')]
check('long radio: startup then seek, preset recall 3 and store 1 in order',w[:5]==['e0020481','810160','8103640000','81024981','81024a81'] and core==['e0020481','810160','8103640000','810127','81022a03','81022901'])
check('long radio: periodic basic and preset refresh queries issued',w.count('81024981')>=4 and w.count('81024a81')>=2)
check('long radio: recall and store outcomes observed',value('radio_recall_result')==10 and value('radio_store_result')==10)
check('long radio: capability sustained past 5s without new source events',value('radio_late_capable')==1)
check('long radio: shutdown revokes and closes',call('RadioPhase')==5 and call('Transport')==5 and call('Retained')==0 and value('violations')==0 and call('Gates')==0)
report={'passed':True,'compiledARM':True,'caseCount':len(cases),'cases':cases,
 'scope':'Integrated worker, ownership preflight, MIM backend, core, idle VUI lifecycle and active VUI scheduling/shutdown with simulated CE APIs and queued MCU replies; no concurrent-reader or physical-hardware proof',
 'sourceFilesSHA256':source_hashes,'physicalHardwareTested':False}
assert all(hashlib.sha256((HERE/name).read_bytes()).hexdigest()==digest for name,digest in source_hashes.items()),'Source changed during validation'
(HERE.parent/'GMarket-replacement-v1-candidate/controller-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','compiledARM','caseCount','scope')},indent=2))
