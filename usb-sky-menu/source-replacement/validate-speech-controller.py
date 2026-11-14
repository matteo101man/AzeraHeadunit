"""Compiled ARM voice controller with deterministic thread/session fixtures."""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1];sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import *
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
names=tuple(n for n in ('runtime/speech-controller.c','runtime/speech-controller.h','runtime/speech-collection.h','runtime/speech-collection.h','runtime/speech-worker.h','runtime/speech-turn.h','runtime/speech-frame.h','runtime/speech-result.h','runtime/speech-history.h','runtime/speech-flow.h','runtime/speech-session.h','runtime/speech-library.h','runtime/speech-engine.h','runtime/speech-assets.h','runtime/protocol.h'))
hashes={n:digest(HERE/n) for n in names};BUILD=HERE/'build/speech-controller-tests';BUILD.mkdir(parents=True,exist_ok=True)
(BUILD/'harness.c').write_text(r'''
#include "../../runtime/speech-controller.c"
GM_SPEECH_CONTROLLER ctl;GM_SPEECH_SESSION session;GM_SPEECH_RESULT result;GM_SPEECH_THREADS api;
GM_U32 runs,collections,cancels,revokes,run_terminal,collect_terminal,fault;
void*Start(void*c,GM_U32(*f)(void*),void*p){return 0;}GM_U32 Poll(void*c,void*h){return GM_BUSY;}GM_U32 Close(void*c,void*h){return GM_OK;}
GM_U32 Gate(void*p){return GM_OK;}void Leave(void*p){}
GM_U32 gm_speech_worker_start(GM_SPEECH_WORKER*w,GM_SPEECH_SESSION*s,const GM_SPEECH_THREADS*t){runs++;w->phase=GM_WORKER_ACTIVE;w->session=s;w->epoch=s->epoch;w->threads=*t;return GM_ACCEPTED;}
GM_U32 gm_speech_worker_poll(GM_SPEECH_WORKER*w){if(fault==1){w->phase=GM_WORKER_UNKNOWN;return GM_UNKNOWN;}if(!run_terminal)return GM_BUSY;w->phase=GM_WORKER_JOINED;return fault==2?GM_UNAVAILABLE:GM_OK;}
GM_U32 gm_speech_worker_cancel(GM_SPEECH_WORKER*w,GM_U32 epoch){cancels++;return GM_ACCEPTED;}
GM_U32 gm_speech_worker_clear(GM_SPEECH_WORKER*w){w->phase=GM_WORKER_EMPTY;return GM_OK;}
GM_U32 gm_speech_collection_start(GM_SPEECH_COLLECTION*c,const GM_SPEECH_WORKER*w,GM_SPEECH_RESULT*r,GM_U32 context){collections++;if(fault==3)return GM_UNAVAILABLE;c->phase=GM_WORKER_ACTIVE;return GM_ACCEPTED;}
GM_U32 gm_speech_collection_poll(GM_SPEECH_COLLECTION*c){if(fault==4)return GM_UNKNOWN;if(!collect_terminal)return GM_BUSY;c->phase=GM_WORKER_JOINED;c->turn.phase=GM_TURN_READY;c->turn.frame.plan.valid=1;return fault==5?GM_UNAVAILABLE:GM_OK;}
GM_U32 gm_speech_collection_clear(GM_SPEECH_COLLECTION*c){c->phase=GM_WORKER_EMPTY;c->turn.frame.plan.valid=0;return GM_OK;}
void gm_speech_session_revoke(GM_SPEECH_SESSION*s){revokes++;s->armed=0;}
void Entry(void){GM_U32 i;gm_speech_controller_init(&ctl);for(i=0;i<sizeof session;i++)((GM_U8*)&session)[i]=0;for(i=0;i<sizeof result;i++)((GM_U8*)&result)[i]=0;session.phase=GM_SESSION_LIVE;session.armed=1;session.epoch=7;session.handle=99;session.enter=Gate;session.leave=Leave;session.result_owner=&result;result.phase=GM_RESULT_BOUND;result.session=&session;result.epoch=7;api.start=Start;api.poll=Poll;api.close=Close;runs=collections=cancels=revokes=run_terminal=collect_terminal=fault=0;}
GM_U32 Bind(void){return gm_speech_controller_bind(&ctl,&session,&result,&api);}
GM_U32 StartJob(void){return gm_speech_controller_start(&ctl,GM_FLOW_MENU);}
GM_U32 Tick(void){return gm_speech_controller_poll(&ctl);}
GM_U32 Shutdown(void){return gm_speech_controller_shutdown(&ctl);}
GM_U32 Ack(void){return gm_speech_controller_acknowledge(&ctl);}
GM_U32 Cancel(void){return gm_speech_controller_cancel(&ctl);}
GM_U32 Phase(void){return ctl.phase;}
GM_U32 Frame(void){return ctl.collection.turn.frame.plan.valid;}
void Terminal(GM_U32 n){if(n==1)run_terminal=1;else collect_terminal=1;}
void Fault(GM_U32 n){fault=n;}
void Stale(void){session.epoch=8;}
''')
(BUILD/'layout.ld').write_text('ENTRY(Entry)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
for cmd in ([str(zig),'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O0','-ffreestanding','-fno-builtin','-fshort-wchar','-c',str(BUILD/'harness.c'),'-o',str(BUILD/'harness.o')],
 [str(zig),'build-exe',str(BUILD/'harness.o'),'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',str(BUILD/'layout.ld'),'-fentry=Entry','-femit-bin='+str(BUILD/'harness.elf')]):
 r=subprocess.run(cmd,capture_output=True,text=True);assert r.returncode==0,r.stdout+r.stderr
with (BUILD/'harness.elf').open('rb') as f:
 elf=ELFFile(f);sections=[(s['sh_addr'],s.data()) for s in elf.iter_sections() if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS'];symbols={s.name:s['st_value'] for s in elf.get_section_by_name('.symtab').iter_symbols()}
cpu=Uc(UC_ARCH_ARM,UC_MODE_ARM);cpu.mem_map(0x10000,0x80000);cpu.mem_map(0x700000,0x20000)
for a,d in sections:cpu.mem_write(a,d)
regs=(UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)
def call(n,*args):
 for r,v in zip(regs,args):cpu.reg_write(r,v)
 cpu.reg_write(UC_ARM_REG_SP,0x71fff0);cpu.reg_write(UC_ARM_REG_LR,0x8fff0);cpu.emu_start(symbols[n],0x8fff0,count=5000000)
 assert cpu.reg_read(UC_ARM_REG_PC)==0x8fff0,n
 return cpu.reg_read(UC_ARM_REG_R0)
def value(n):return struct.unpack('<I',bytes(cpu.mem_read(symbols[n],4)))[0]

cases=[]
def check(n,ok):assert ok,n;cases.append(n)
def begin():call('Entry');assert call('Bind')==0
begin();check('bound owner starts one recognition job',call('StartJob')==1 and value('runs')==1)
check('active start and acknowledge refused',call('StartJob')==4 and call('Ack')==4)
check('poll before join never launches collection',call('Tick')==4 and not value('collections'))
check('cancel queues onto recognition worker',call('Cancel')==1 and value('cancels')==1)
call('Terminal',1);check('confirmed Run Stop joins automatically launch collection',call('Tick')==4 and value('collections')==1 and call('Phase')==3)
check('collection excludes another recognition job',call('StartJob')==4 and call('Tick')==4 and value('runs')==1)
call('Terminal',2);check('collection join publishes owned frame',call('Tick')==0 and call('Phase')==4 and call('Frame')==1)
check('ready repeated poll never replays',call('Tick')==0 and value('collections')==1 and call('StartJob')==4)
check('acknowledge erases frame and returns idle',call('Ack')==0 and call('Frame')==0 and call('Phase')==1)
check('acknowledged owner permits next job',call('StartJob')==1 and value('runs')==2)
begin();check('idle shutdown revokes and quiesces',call('Shutdown')==0 and call('Phase')==5 and value('revokes')==1 and call('StartJob')==8)
check('quiesced poll and shutdown idempotent',call('Tick')==0 and call('Shutdown')==0 and value('revokes')==1)
begin();call('StartJob');check('listening shutdown waits and requests cancellation',call('Shutdown')==4 and value('cancels')==1 and not value('revokes'))
check('shutdown does not revoke live callbacks',call('Tick')==4 and not value('revokes'));call('Terminal',1);check('joined shutdown skips SDK collection',call('Tick')==0 and call('Phase')==5 and not value('collections') and value('revokes')==1)
begin();call('StartJob');call('Terminal',1);call('Tick');check('shutdown waits for active collection',call('Shutdown')==4 and call('Tick')==4 and not value('revokes'));call('Terminal',2);check('collection shutdown joins discards result and revokes',call('Tick')==0 and call('Phase')==5 and not call('Frame') and value('revokes')==1)
begin();call('StartJob');call('Terminal',1);call('Fault',3);check('known collection launch failure retries after joined recognition',call('Tick')==4 and call('Phase')==2 and value('collections')==1);call('Fault',0);check('later poll retries collection only',call('Tick')==4 and value('collections')==2 and value('runs')==1)
for n in (1,4):
 begin();call('StartJob');call('Terminal',1)
 if n==4:call('Tick')
 call('Fault',n);check('uncertain worker retained '+str(n),call('Tick')==7 and call('Phase')==6 and call('Shutdown')==7 and call('Ack')==7 and not value('revokes'))
begin();call('StartJob');call('Stale');check('changed epoch retains controller without teardown',call('Tick')==7 and not value('revokes'))
for n in (2,5):
 begin();call('StartJob');call('Terminal',1)
 if n==5:call('Tick');call('Terminal',2)
 call('Fault',n);check('known failed job returned for acknowledgment '+str(n),call('Tick')==2 and call('Phase')==4 and call('Ack')==0)
report={'passed':True,'compiledARM':True,'caseCount':len(cases),'cases':cases,'sourceFilesSHA256':hashes,'producerSHA256':digest(Path(__file__)),'scope':'Production ARM controller with deterministic worker fixtures. Native coordinated controller and app integration pending.','controllerIntegrated':False,'physicalHardwareTested':False}
OUT=HERE.parent/'GMarket-replacement-v1-candidate';(OUT/'speech-controller-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({'passed':True,'caseCount':len(cases)},indent=2))
