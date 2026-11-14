"""Production ARM flow planner against original factory ARM row lookup."""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1];sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import *
import pefile
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
names=('runtime/speech-turn.c','runtime/speech-turn.h','runtime/speech-frame.c','runtime/speech-frame.h','runtime/speech-slot-keys.h','runtime/speech-result.c','runtime/speech-history.c','runtime/speech-history.h','runtime/speech-flow.c','runtime/speech-flow.h','runtime/speech-flow-table.h','runtime/speech-result.h','runtime/speech-session.h','runtime/speech-library.h','runtime/speech-engine.h','runtime/speech-assets.h','runtime/protocol.h')
hashes={n:digest(HERE/n) for n in names};BUILD=HERE/'build/speech-turn-tests';BUILD.mkdir(parents=True,exist_ok=True)
partition_path=HERE.parent/'GMarket-replacement-v1-candidate/speech-flow-partition.json';partition=json.loads(partition_path.read_text());rows=partition['rows']
assert partition['producerSHA256']==digest(HERE/'prepare-speech-flow.py') and partition['headerSHA256']==hashes['runtime/speech-flow-table.h']
(BUILD/'harness.c').write_text(r'''
#include "../../runtime/speech-result.c"
#include "../../runtime/speech-flow.c"
#include "../../runtime/speech-frame.c"
#include "../../runtime/speech-turn.c"
GM_SPEECH_TURN turn;GM_SPEECH_ENGINE engine;GM_SPEECH_LIBRARY library;GM_U32 creates,closes,reenter,clear_active;
GM_SPEECH_RESULT result;GM_SPEECH_SESSION session;GM_SPEECH_FRAME frame;GM_SPEECH_SLOT scratch;
GM_U32 row,queries,borrows,fault,keys_ok;const char*raw_choice;const char*values[]={"900","unexpected alternate"};
GM_U32 Borrow(GM_U32 h,const char**p){borrows++;*p=raw_choice;if(fault==4)return 31;return h==33?0:31;}
GM_U32 Slot(GM_U32 h,const char*k,const char***p,GM_U32*n){const char*expected=gm_slot_keys[row].keys[queries];GM_U32 i;(void)h;for(i=0;expected[i]||k[i];i++)if(expected[i]!=k[i])keys_ok=0;queries++;if(fault==1&&queries==2)return 31;if(fault==2){*n=0;*p=0;}else{*n=2;*p=values;}if(fault==3)session.armed=0;return 0;}
void*GetProcAddressW(void*m,const unsigned short*k){(void)m;(void)k;return 0;}
GM_U32 Create(GM_U32 h,GM_U32*out){(void)h;creates++;if(fault!=5)*out=33;return fault==6?31:0;}
GM_U32 Close(GM_U32*out){closes++;reenter=gm_speech_turn_collect(&turn,&result,7,GM_FLOW_MENU,&scratch);clear_active=gm_speech_turn_clear(&turn);*out=0;return fault==7?31:0;}
void Entry(void){gm_speech_turn_init(&turn);gm_frame_zero(&engine,sizeof engine);gm_frame_zero(&library,sizeof library);creates=closes=reenter=clear_active=0;gm_frame_zero(&result,sizeof result);gm_frame_zero(&session,sizeof session);result.phase=GM_RESULT_BOUND;result.create=Create;result.close=Close;result.epoch=7;result.handle=0;result.session=&session;result.borrow=Borrow;result.slot=Slot;session.epoch=7;session.phase=GM_SESSION_LIVE;session.armed=session.completed=1;session.result_live=0;session.handle=99;session.module=(void*)77;session.library=&library;session.engine=&engine;library.phase=GM_LIBRARY_READY;library.module=(void*)77;library.owner=&engine;engine.phase=GM_ENGINE_READY;engine.step=GM_ENGINE_DONE;engine.root=88;engine.vad=66;session.result_owner=&result;values[0]="900";queries=borrows=fault=0;keys_ok=1;row=0;raw_choice=gm_flow_rows[row].event;}
void Row(GM_U32 n){row=n;raw_choice=gm_flow_rows[n].event;}
void Alias(void){row=65;raw_choice=">2.CD_changer_disc_track<";}
void Empty(void){values[0]="";}
void Fault(GM_U32 n){fault=n;}
void Unknown(GM_U32 n){if(n==1)result.phase=GM_RESULT_UNKNOWN;else session.phase=GM_SESSION_UNKNOWN;}
void Revoke(void){session.armed=0;}
void Inflight(GM_U32 n){if(n==1)session.run_active=1;if(n==2)session.stop_active=1;if(n==3)session.completed=0;}
GM_U32 Collect(GM_U32 epoch){return gm_speech_turn_collect(&turn,&result,epoch,GM_FLOW_MENU,&scratch);}
GM_U32 TurnPhase(void){return turn.phase;}
GM_U32 TurnDisposition(void){return turn.disposition;}
GM_U32 TurnError(void){return turn.error;}
GM_U32 ClearTurn(void){return gm_speech_turn_clear(&turn);}
GM_U32 Frame(GM_U32 epoch){return gm_speech_frame_from_result(&result,epoch,GM_FLOW_MENU,&frame,&scratch);}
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
def begin(row=31):call('Entry');call('Row',row)
begin();check('joined result collected and closed',call('Collect',7)==0 and call('TurnPhase')==2 and call('TurnDisposition')==0 and value('creates')==1 and value('closes')==1)
check('active SDK close excludes reentry and clear',value('reenter')==4 and value('clear_active')==4)
check('duplicate completed collection refused',call('Collect',7)==4 and value('creates')==1)
check('explicit clear erases retained frame',call('ClearTurn')==0 and not any(cpu.mem_read(symbols['turn'],6364)))
begin(170);check('navigation choice distinguished from SDK error and result closed',call('Collect',7)==0 and call('TurnDisposition')==2 and call('TurnError')==0 and value('closes')==1)
for n in (1,2,3):
 begin();call('Inflight',n);check('unfinished Run Stop or join refuses '+str(n),call('Collect',7) in (2,4) and not value('creates'))
begin();check('stale collection refused before create',call('Collect',8)==8 and not value('creates'))
for n in (5,6):
 begin();call('Fault',n);check('uncertain result creation retains ownership '+str(n),call('Collect',7)==7 and call('TurnPhase')==3 and not value('closes'))
 check('uncertain turn cannot replay or clear '+str(n),call('Collect',7)==7 and call('ClearTurn')==7 and value('creates')==1)
begin();call('Fault',7);check('ambiguous SDK result close retained',call('Collect',7)==7 and call('TurnPhase')==3 and value('closes')==1)
check('failed close cannot replay',call('Collect',7)==7 and value('closes')==1)
begin();call('Fault',4);check('choice getter error is not promoted to unsupported success',call('Collect',7)==2 and call('TurnError')==31 and value('closes')==1)
begin(65);call('Fault',1);check('partial slot error still closes known SDK result',call('Collect',7)==2 and call('TurnError')==31 and value('closes')==1)
report={'passed':True,'compiledARM':True,'caseCount':len(cases),'cases':cases,'sourceFilesSHA256':hashes,'producerSHA256':digest(Path(__file__)),'partitionSHA256':digest(partition_path),'scope':'Compiled collect/copy/close turn operation with fixture SDK result APIs. Join, duplicate/reentry guards, unsupported choices versus getter errors and ambiguous lifetime retention. No native recognition or physical proof.','physicalHardwareTested':False,'controllerIntegrated':False}
OUT=HERE.parent/'GMarket-replacement-v1-candidate';(OUT/'speech-turn-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({'passed':True,'caseCount':len(cases)},indent=2))
