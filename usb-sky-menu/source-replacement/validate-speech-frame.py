"""Production ARM flow planner against original factory ARM row lookup."""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1];sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import *
import pefile
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
names=('runtime/speech-frame.c','runtime/speech-frame.h','runtime/speech-slot-keys.h','runtime/speech-result.c','runtime/speech-history.c','runtime/speech-history.h','runtime/speech-flow.c','runtime/speech-flow.h','runtime/speech-flow-table.h','runtime/speech-result.h','runtime/speech-session.h','runtime/speech-library.h','runtime/speech-engine.h','runtime/speech-assets.h','runtime/protocol.h')
hashes={n:digest(HERE/n) for n in names};BUILD=HERE/'build/speech-frame-tests';BUILD.mkdir(parents=True,exist_ok=True)
partition_path=HERE.parent/'GMarket-replacement-v1-candidate/speech-flow-partition.json';partition=json.loads(partition_path.read_text());rows=partition['rows']
assert partition['producerSHA256']==digest(HERE/'prepare-speech-flow.py') and partition['headerSHA256']==hashes['runtime/speech-flow-table.h']
(BUILD/'harness.c').write_text(r'''
#include "../../runtime/speech-result.c"
#include "../../runtime/speech-flow.c"
#include "../../runtime/speech-frame.c"
GM_SPEECH_RESULT result;GM_SPEECH_SESSION session;GM_SPEECH_FRAME frame;GM_SPEECH_SLOT scratch;
GM_U32 row,queries,borrows,fault,keys_ok;const char*raw_choice;const char*values[]={"900","unexpected alternate"};
GM_U32 Borrow(GM_U32 h,const char**p){borrows++;*p=raw_choice;return h==33?0:31;}
GM_U32 Slot(GM_U32 h,const char*k,const char***p,GM_U32*n){const char*expected=gm_slot_keys[row].keys[queries];GM_U32 i;(void)h;for(i=0;expected[i]||k[i];i++)if(expected[i]!=k[i])keys_ok=0;queries++;if(fault==1&&queries==2)return 31;if(fault==2){*n=0;*p=0;}else{*n=2;*p=values;}if(fault==3)session.armed=0;return 0;}
void*GetProcAddressW(void*m,const unsigned short*k){(void)m;(void)k;return 0;}
void Entry(void){gm_frame_zero(&result,sizeof result);gm_frame_zero(&session,sizeof session);result.phase=GM_RESULT_LIVE;result.epoch=7;result.handle=33;result.session=&session;result.borrow=Borrow;result.slot=Slot;session.epoch=7;session.phase=GM_SESSION_LIVE;session.armed=session.result_live=1;session.result_owner=&result;values[0]="900";queries=borrows=fault=0;keys_ok=1;row=0;raw_choice=gm_flow_rows[row].event;}
void Row(GM_U32 n){row=n;raw_choice=gm_flow_rows[n].event;}
void Alias(void){row=65;raw_choice=">2.CD_changer_disc_track<";}
void Empty(void){values[0]="";}
void Fault(GM_U32 n){fault=n;}
void Unknown(GM_U32 n){if(n==1)result.phase=GM_RESULT_UNKNOWN;else session.phase=GM_SESSION_UNKNOWN;}
void Revoke(void){session.armed=0;}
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
def begin(row):call('Entry');call('Row',row)
def fields():return struct.unpack('<III',bytes(cpu.mem_read(symbols['frame']+1176,12)))
def value_text():return bytes(cpu.mem_read(symbols['frame']+1176+52,512)).split(b'\0')[0].decode()
def zero():return not any(cpu.mem_read(symbols['frame'],6348)) and not any(cpu.mem_read(symbols['scratch'],5236))
for row in rows:
 begin(row['index']);e=call('Frame',7)
 if row['allowed']:check('factory choice and exact key lookup '+str(row['index']),e==0 and value('keys_ok') and value('queries')==(1 if row['event'].startswith('>s.') else 2 if row['event'].startswith('>s1.') else 0) and fields()[:2]==(1,7))
 else:check('navigation result denied '+str(row['index']),e==2 and not value('queries') and zero())
begin(31);check('first SDK value selected as factory',call('Frame',7)==0 and value_text()=='900' and fields()[2]==1)
begin(65);call('Alias');check('alias uses matched factory keys rather than raw choice prefix',call('Frame',7)==0 and value('queries')==2 and value('keys_ok') and fields()[2]==3)
begin(65);call('Fault',1);check('second slot failure clears first copied value',call('Frame',7)==2 and value('queries')==2 and zero())
begin(31);call('Fault',2);check('successful empty slot remains absent',call('Frame',7)==0 and fields()[2]==0)
begin(31);call('Empty');check('present empty value remains present',call('Frame',7)==0 and fields()[2]==1 and value_text()=='')
begin(31);call('Fault',3);check('revocation during query clears partial result',call('Frame',7)==8 and zero())
begin(31);check('stale epoch makes no SDK calls',call('Frame',8)==8 and not value('borrows') and not value('queries') and zero())
call('Revoke');check('revoked result makes no SDK calls',call('Frame',7)==2 and not value('borrows') and zero())
for n in (1,2):
 begin(31);call('Unknown',n);check('uncertain result/session refuses SDK calls '+str(n),call('Frame',7)==7 and not value('borrows') and not value('queries') and zero())
report={'passed':True,'compiledARM':True,'caseCount':len(cases),'cases':cases,'sourceFilesSHA256':hashes,'producerSHA256':digest(Path(__file__)),'partitionSHA256':digest(partition_path),'keyManifestSHA256':digest(HERE.parent/'GMarket-replacement-v1-candidate/speech-slot-keys-validation.json'),'scope':'Production owned result/choice/slot-to-frame mapping with fixture SDK exports. Complete factory partition and matched-row key derivation; first value selection, empty/missing values, stale/revoked authority and cleared partial errors. No recognized phrase/populated native result-slot proof.','physicalHardwareTested':False,'controllerIntegrated':False,'nativePopulatedSlotsVerified':False}
OUT=HERE.parent/'GMarket-replacement-v1-candidate';(OUT/'speech-frame-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({'passed':True,'caseCount':len(cases)},indent=2))
