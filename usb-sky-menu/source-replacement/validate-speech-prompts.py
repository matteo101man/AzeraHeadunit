"""Composed generic prompt table and real maintained dialogue policy as ARM."""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import *
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
names=('runtime/speech-prompts.c','runtime/speech-prompts.h','runtime/speech-dialogue.c','runtime/speech-dialogue.h','runtime/speech-dialogue-table.h','runtime/protocol.h','validate-speech-prompts.py')
hashes={n:digest(HERE/n) for n in names};BUILD=HERE/'build/speech-prompt-tests';BUILD.mkdir(parents=True,exist_ok=True)
(BUILD/'harness.c').write_text(r'''
#include "../../runtime/speech-dialogue.c"
#include "../../runtime/speech-prompts.c"
GM_SPEECH_PROMPTS owner;GM_SPEECH_DIALOGUE policy;GM_SPEECH_PROMPT_RECORD captured[2];
char prompt[512],name[512],slot[512];const char*slots[10];
GM_U32 messages[2],subtypes[2],notifications,borrowed,log[8],logs,fault,mode,inner,policy_fault,blank_name,name_fault;
GM_U32 Emit(void*c,const char*e){(void)c;(void)e;log[logs++]=2;return policy_fault;}
GM_U32 Borrow(void*c,const char**out){(void)c;borrowed++;if(mode==1)inner=gm_prompt_begin(&owner,prompt,slots,1);if(mode==2)gm_speech_prompts_revoke(&owner);*out=blank_name?0:name;return name_fault;}
GM_U32 Notify(void*c,GM_U32 m,GM_U32 sub,const GM_SPEECH_PROMPT_RECORD*r){
 if(c!=(void*)99||notifications>=2)return GM_INVALID;
 captured[notifications]=*r;messages[notifications]=m;subtypes[notifications++]=sub;log[logs++]=m==0x8010?1:m==0x8009?3:4;
 if(mode==3)inner=gm_prompt_begin(&owner,prompt,slots,1);if(mode==4)gm_speech_prompts_revoke(&owner);return fault;}
GM_SPEECH_PROMPT_API api={(void*)99,Borrow,Notify};
void Entry(void){GM_U32 i;gm_speech_prompts_init(&owner);gm_speech_dialogue_init(&policy);gm_speech_dialogue_bind(&policy,Emit,0,7,1);
 policy.suppressed=1;notifications=borrowed=logs=fault=mode=inner=policy_fault=blank_name=name_fault=0;owner.press_pti=1;
 gm_prompt_zero(captured,sizeof captured);for(i=0;i<10;i++)slots[i]=slot;}
GM_U32 Bind(void){return gm_speech_prompts_bind(&owner,&policy,&api,7);}
GM_U32 Op(GM_U32 begin,GM_U32 count){return ((GM_U32(*)(void*,const char*,const char*const*,GM_U32))owner.table[begin?2:3])(&owner,prompt,slots,count);}
GM_U32 Null(GM_U32 n){return gm_prompt_begin(&owner,n==0?0:prompt,n==1?0:slots,1);}
GM_U32 NullEnd(void){return gm_prompt_end(&owner,0,0,0);}
void Muted(GM_U32 n){owner.muted=n;}void Fault(GM_U32 f,GM_U32 m,GM_U32 p){fault=f;mode=m;policy_fault=p;}
void Blank(void){blank_name=1;}void NullSlot(void){slots[0]=0;}void Limit(void){owner.sequence=0xffffffffu;}
void NameFault(GM_U32 e){name_fault=e;}
void Revoke(void){gm_speech_prompts_revoke(&owner);}
GM_U32 Stream(GM_U32 epoch,GM_U32 msg){return gm_speech_prompts_stream(&owner,epoch,msg);}
GM_U32 PTI(void){return owner.press_pti;}GM_U32 Suppressed(void){return policy.suppressed;}GM_U32 Cause(void){return owner.cause_error;}
GM_U32 Unknown(void){return owner.unknown;}GM_U32 Busy(void){return owner.busy;}GM_U32 Table(void){return (GM_U32)owner.table;}GM_U32 Context(void){return (GM_U32)&owner;}
GM_U32 Record(void){return (GM_U32)&owner.record;}
''')
(BUILD/'layout.ld').write_text('ENTRY(Entry)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
for cmd in ([str(zig),'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O0','-ffreestanding','-fno-builtin','-c',str(BUILD/'harness.c'),'-o',str(BUILD/'harness.o')],
 [str(zig),'build-exe',str(BUILD/'harness.o'),'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',str(BUILD/'layout.ld'),'-fentry=Entry','-femit-bin='+str(BUILD/'harness.elf')]):
 r=subprocess.run(cmd,capture_output=True,text=True);assert r.returncode==0,r.stdout+r.stderr
with (BUILD/'harness.elf').open('rb') as f:
 elf=ELFFile(f);sections=[(s['sh_addr'],s.data()) for s in elf.iter_sections() if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS'];symbols={s.name:s['st_value'] for s in elf.get_section_by_name('.symtab').iter_symbols()}
cpu=Uc(UC_ARCH_ARM,UC_MODE_ARM);cpu.mem_map(0x10000,0x80000);cpu.mem_map(0x700000,0x20000)
for a,d in sections:cpu.mem_write(a,d)
regs=(UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)
def call(n,*args):
 for r,v in zip(regs,args):cpu.reg_write(r,v)
 cpu.reg_write(UC_ARM_REG_SP,0x71fff0);cpu.reg_write(UC_ARM_REG_LR,0x8fff0);cpu.emu_start(symbols[n],0x8fff0,count=2000000)
 assert cpu.reg_read(UC_ARM_REG_PC)==0x8fff0,n
 return cpu.reg_read(UC_ARM_REG_R0)
def value(n):return struct.unpack('<I',bytes(cpu.mem_read(symbols[n],4)))[0]
def words(n,count):return struct.unpack('<'+'I'*count,bytes(cpu.mem_read(symbols[n],count*4)))
def text(n,s):cpu.mem_write(symbols[n],s.encode()+b'\0')
def record(a):
 raw=bytes(cpu.mem_read(a,6164));head=struct.unpack('<5I',raw[:20]);texts=[raw[20+i*512:20+(i+1)*512].split(b'\0')[0].decode() for i in range(12)]
 return head,texts
cases=[]
def check(n,ok):assert ok,n;cases.append(n)
def begin():call('Entry');assert call('Bind')==0;text('name','DialogTraining');text('prompt','<ordinary>');text('slot','a dynamic slot')
begin();table=struct.unpack('<4I',bytes(cpu.mem_read(call('Table'),16)))
check('16-byte generic table stable context',table[0]==16 and table[1]==call('Context') and all(table[2:]))
check('table rebind refused',call('Bind')==4)
contract=ROOT/'analysis/bluetooth-re/speech-generic-contract-validation.json';original=json.loads(contract.read_text())
assert original['passed'] and original['originalSHA256']==digest(ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/HGAVoiceHandler.exe')
assert original['producerSHA256']==digest(ROOT/'analysis/bluetooth-re/validate_speech_generic_contract.py')
for index,expected in enumerate(original['observations']):
 begin();text('prompt',expected['prompt']);call('Muted',expected['muted']);b=int(expected['begin']);n=expected['count'];label=str(index)
 check('original callback success '+label,call('Op',b,n)==0)
 count=2 if b and n else 1
 check('original notification types and subtypes '+label,value('notifications')==count and words('messages',count)==((0x8010,0x8009) if b and n else (0x8009 if b else 0x800a,)) and words('subtypes',count)==((2,0) if b and n else (0,)))
 check('original PTI/beep flags '+label,call('PTI')==expected['pressPTI'] and call('Suppressed')==expected['suppressed'])
 head,texts=record(call('Record'));check('copied prompt/slots exact '+label,head==(7,1,n,(1<<n)-1,1) and texts[1]==expected['prompt'] and all(x=='a dynamic slot' for x in texts[2:2+n]))
 check('dialogue borrowed only for begin '+label,value('borrowed')==b and texts[0]==('DialogTraining' if b else ''))
begin();text('name','DialogDialNumber');text('prompt','<connect>');call('Op',1,1)
check('slot notification then real dialogue event then begin',words('log',value('logs'))==(1,2,3))
before=bytes(cpu.mem_read(call('Record'),6164));text('prompt','changed');text('slot','changed');text('name','changed')
check('SDK mutations cannot change retained record',bytes(cpu.mem_read(call('Record'),6164))==before)
begin();call('NullSlot');call('Op',1,1);check('null slot preserved distinctly',record(call('Record'))[0][3]==0 and record(call('Record'))[1][2]=='')
begin();text('slot','');call('Op',1,1);check('empty slot preserved distinctly',record(call('Record'))[0][3]==1 and record(call('Record'))[1][2]=='')
begin();text('slot','Renée 東京');call('Op',1,1);check('UTF-8 slot bytes preserved',record(call('Record'))[1][2]=='Renée 東京')
begin();call('Blank');call('Op',1,0);check('null borrowed dialogue factory fallback',record(call('Record'))[1][0]=='<null>')
for e in (2,7):
 begin();call('NameFault',e);check('name failure stops notifications '+str(e),call('Op',1,1)==1 and not value('notifications') and call('Unknown')==(e==7))
begin();check('null end prompt accepted with presence bit',call('NullEnd')==0 and record(call('Record'))[0][4]==0)
for count in (11,0xffffffff):begin();check('slot count bounded '+str(count),call('Op',1,count)==1 and not value('notifications') and not value('borrowed'))
for n in (0,1):begin();check('null required callback input '+str(n),call('Null',n)==1 and not value('notifications'))
for target in ('prompt','slot','name'):
 begin();cpu.mem_write(symbols[target],b'x'*512)
 check('unterminated string refused '+target,call('Op',1,1)==1 and call('Cause')==87 and not value('notifications') and not call('Busy'))
begin();text('prompt','x'*511);text('slot','y'*511);text('name','z'*511)
check('maximum bounded copies accepted',call('Op',1,10)==0 and len(record(call('Record'))[1][11])==511)
for fault,mode,pfault in ((8,0,0),(7,0,0),(0,1,0),(0,2,0),(0,3,0),(0,4,0),(0,0,7)):
 begin();text('name','DialogDialNumber');text('prompt','<connect>');call('Fault',fault,mode,pfault)
 check('bounded provider fault '+str((fault,mode,pfault)),call('Op',1,1)==1 and not call('Busy'))
 before=value('notifications');check('failed callback never replayed '+str((fault,mode,pfault)),call('Op',1,1)==1 and value('notifications')==before)
 if fault==7 or pfault==7:check('unknown provider outcome retained '+str((fault,mode,pfault)),call('Unknown')==1)
begin();call('Limit');check('sequence cannot wrap',call('Op',1,0)==1 and not value('notifications'))
for msg in (0x8007,0x8008):begin();check('non-clearing lifecycle '+str(msg),call('Stream',7,msg)==0 and call('Suppressed')==1)
begin();check('stale lifecycle cannot clear suppression',call('Stream',8,0x8006)==8 and call('Suppressed')==1)
check('8006 clears suppression',call('Stream',7,0x8006)==0 and call('Suppressed')==0)
check('unrelated message invalid',call('Stream',7,0x8010)==3)
call('Revoke');check('revoked table refuses callbacks',call('Op',1,0)==1 and call('Op',0,0)==1 and call('Stream',7,0x8006)==8)
check('retired table remains stable',struct.unpack('<4I',bytes(cpu.mem_read(call('Table'),16)))==table and call('Bind')==4)
assert hashes=={n:digest(HERE/n) for n in names}
report={'passed':True,'compiledARM':True,'caseCount':len(cases),'originalReplayCases':original['caseCount'],'cases':cases,'sourceFilesSHA256':hashes,
 'producerSHA256':digest(Path(__file__)),'originalContractSHA256':digest(contract),'originalVoiceHandlerSHA256':original['originalSHA256'],
 'scope':'Actual generic prompt table composed with maintained dialogue policy as ARM. Provider notifications/name lookup fixtures; no live SDK, native callback threading, controller UI sink or physical evidence.',
 'speechEngineInitialized':False,'controllerIntegrated':False,'physicalHardwareTested':False}
OUT=HERE.parent/'GMarket-replacement-v1-candidate';(OUT/'speech-prompts-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','caseCount','originalReplayCases','scope')},indent=2))
