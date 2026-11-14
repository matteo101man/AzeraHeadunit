"""Execute production ARM result/session ownership with faulting SDK boundaries."""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1];sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import *
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
names=('runtime/speech-result.c','runtime/speech-result.h','runtime/speech-session.c','runtime/speech-session.h','runtime/speech-library.h','runtime/speech-engine.h','runtime/speech-assets.h','runtime/protocol.h')
hashes={n:digest(HERE/n) for n in names};BUILD=HERE/'build/speech-result-tests';BUILD.mkdir(parents=True,exist_ok=True)
(BUILD/'harness.c').write_text(r'''
#include "../../runtime/speech-session.c"
#include "../../runtime/speech-result.c"
GM_SPEECH_RESULT result;GM_SPEECH_SESSION session;GM_SPEECH_LIBRARY library;GM_SPEECH_ENGINE engine;GM_SPEECH_CHOICE choice;
GM_U32 fault,resolves,creates,borrows,closes,runs,dialogue_seen,result_seen,create_reentry,close_reentry,slots,slot_count;char text[512];const char*items[10];GM_SPEECH_SLOT slot_record;
GM_U32 Slot(GM_U32 h,const char*key,const char***out,GM_U32*count){(void)key;slots++;result_seen=h;*count=fault==15?11:slot_count;if(fault!=13)*out=items;return fault==12?31:0;}
GM_U32 CreateResult(GM_U32 d,GM_U32*h){creates++;dialogue_seen=d;create_reentry=gm_speech_session_run(&session);if(fault!=3)*h=299;return fault==2?31:0;}
GM_U32 Borrow(GM_U32 h,const char**p){borrows++;result_seen=h;if(fault!=5)*p=text;return fault==4?31:0;}
GM_U32 CloseResult(GM_U32*h){GM_U32 i;closes++;result_seen=*h;close_reentry=gm_speech_session_close_dialogue(&session);if(fault!=7&&fault!=8)*h=0;for(i=0;i<512;i++)text[i]=0;return fault==6||fault==7?31:0;}
void*GetProcAddressW(void*m,const unsigned short*p){resolves++;if(m!=(void*)77||fault==1)return 0;return p[8]=='l'?(void*)CreateResult:p[10]=='B'?(p[16]=='S'?(void*)Slot:(void*)Borrow):(void*)CloseResult;}
void*LoadLibraryW(const unsigned short*p){(void)p;return (void*)77;}int FreeLibrary(void*m){(void)m;return 1;}GM_U32 GetLastError(void){return 31;}
GM_U32 gm_speech_engine_close(GM_SPEECH_ENGINE*e){gm_result_zero(e,sizeof *e);return GM_OK;}
GM_U32 Run(GM_U32 h){(void)h;runs++;return 0;}GM_U32 DialogueClose(GM_U32*h){*h=0;return 0;}
void Entry(void){GM_U32 i;gm_speech_result_init(&result);gm_speech_session_init(&session);gm_result_zero(&engine,sizeof engine);gm_result_zero(&library,sizeof library);gm_result_zero(&choice,sizeof choice);
 library.phase=GM_LIBRARY_READY;library.module=(void*)77;library.owner=&engine;session.module=(void*)77;session.library=&library;session.engine=&engine;session.epoch=7;session.phase=GM_SESSION_BOUND;session.armed=1;session.run=Run;session.close=DialogueClose;
 fault=resolves=creates=borrows=closes=runs=dialogue_seen=result_seen=create_reentry=close_reentry=slots=0;slot_count=1;for(i=0;i<10;i++)items[i]=text;for(i=0;i<512;i++)text[i]='x';text[0]='>';text[1]='c';text[2]='a';text[3]='n';text[4]='c';text[5]='e';text[6]='l';text[7]='<';text[8]=0;}
GM_U32 SlotCopy(void){return gm_speech_result_slot(&result,"s0.number",&slot_record);}GM_U32 SlotRecord(void){return (GM_U32)&slot_record;}void SlotCount(GM_U32 n){slot_count=n;}void NullItem(GM_U32 n){items[n]=0;}
GM_U32 BadKey(GM_U32 n){char key[65];GM_U32 i;for(i=0;i<64;i++)key[i]='x';key[64]=0;return gm_speech_result_slot(&result,n==0?0:n==1?"":key,&slot_record);}
GM_U32 Bind(void){return gm_speech_result_bind(&result,&session);}void Ready(void){session.phase=GM_SESSION_LIVE;session.handle=199;session.completed=1;engine.phase=GM_ENGINE_READY;engine.step=GM_ENGINE_DONE;engine.root=99;engine.vad=88;}
GM_U32 Create(GM_U32 epoch){return gm_speech_result_create(&result,epoch);}GM_U32 Choice(void){gm_result_zero(&choice,sizeof choice);return gm_speech_result_choice(&result,&choice);}
GM_U32 Close(void){return gm_speech_result_close(&result);}GM_U32 Clear(void){return gm_speech_result_clear(&result);}void Fault(GM_U32 f){fault=f;}
GM_U32 RunAgain(void){return gm_speech_session_run(&session);}GM_U32 DialogueCloseNow(void){session.armed=0;return gm_speech_session_close_dialogue(&session);}GM_U32 ModuleClose(void){return gm_speech_session_close(&session);}
void State(GM_U32 mode){if(mode==1)session.completed=0;if(mode==2)session.run_active=1;if(mode==3)session.stop_active=1;if(mode==4)session.epoch=8;if(mode==5)session.armed=0;if(mode==6)session.phase=GM_SESSION_UNKNOWN;if(mode==7)session.run_error=31;}
void EngineFault(GM_U32 mode){if(mode==1)library.phase=GM_LIBRARY_EMPTY;if(mode==2)library.module=(void*)88;if(mode==3)library.owner=0;if(mode==4)engine.phase=GM_ENGINE_STARTING;if(mode==5)engine.root=0;if(mode==6)engine.vad=0;if(mode==7)engine.orphaned=1;}
void Text(GM_U32 length){GM_U32 i;for(i=0;i<512;i++)text[i]='x';if(length<512)text[length]=0;}
GM_U32 ResultPhase(void){return result.phase;}GM_U32 Handle(void){return result.handle;}GM_U32 Live(void){return session.result_live;}GM_U32 Pinned(void){return session.result_owner!=0;}GM_U32 Cause(void){return result.cause_error;}GM_U32 SessionPhase(void){return session.phase;}GM_U32 Record(void){return (GM_U32)&choice;}
''')
(BUILD/'layout.ld').write_text('ENTRY(Entry)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
for cmd in ([str(zig),'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O0','-ffreestanding','-fno-builtin','-fshort-wchar','-c',str(BUILD/'harness.c'),'-o',str(BUILD/'harness.o')],[str(zig),'build-exe',str(BUILD/'harness.o'),'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',str(BUILD/'layout.ld'),'-fentry=Entry','-femit-bin='+str(BUILD/'harness.elf')]):
 r=subprocess.run(cmd,capture_output=True,text=True);assert r.returncode==0,r.stdout+r.stderr
with (BUILD/'harness.elf').open('rb') as f:
 elf=ELFFile(f);sections=[(s['sh_addr'],s.data()) for s in elf.iter_sections() if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS'];symbols={s.name:s['st_value'] for s in elf.get_section_by_name('.symtab').iter_symbols()}
cpu=Uc(UC_ARCH_ARM,UC_MODE_ARM);cpu.mem_map(0x10000,0x80000);cpu.mem_map(0x700000,0x20000)
for a,d in sections:cpu.mem_write(a,d)
def call(n,*args):
 for r,v in zip((UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3),args):cpu.reg_write(r,v)
 cpu.reg_write(UC_ARM_REG_SP,0x71fff0);cpu.reg_write(UC_ARM_REG_LR,0x8fff0);cpu.emu_start(symbols[n],0x8fff0,count=1000000);assert cpu.reg_read(UC_ARM_REG_PC)==0x8fff0,n
 return cpu.reg_read(UC_ARM_REG_R0)
def value(n):return struct.unpack('<I',cpu.mem_read(symbols[n],4))[0]
cases=[]
def check(n,ok):assert ok,n;cases.append(n)
def begin():call('Entry');assert call('Bind')==0;call('Ready')
call('Entry');check('binding pins exact session module and resolves four exports',call('Bind')==0 and value('resolves')==4 and call('Pinned')==1)
check('duplicate binding refused',call('Bind')==4 and value('resolves')==4)
check('pre-run result refused',call('Create',7)==2 and not value('creates'))
call('Entry');call('Fault',1);check('missing result export leaves module unpinned',call('Bind')==2 and not call('Pinned') and call('ResultPhase')==0)
for mode,expected in ((1,2),(2,4),(3,4),(4,8),(5,2),(6,2),(7,2)):
 begin();call('State',mode);check('result guarded state '+str(mode),call('Create',7)==expected and not value('creates'))
for mode in range(1,8):
 begin();call('EngineFault',mode);check('result requires matching ready engine '+str(mode),call('Create',7)==2 and not value('creates'))
for mode in range(1,4):
 call('Entry');call('EngineFault',mode);check('binding rejects invalid library '+str(mode),call('Bind')==2 and not call('Pinned') and not value('resolves'))
begin();check('stale result request refused',call('Create',8)==8 and not value('creates'))
check('owned dialogue result creation ABI',call('Create',7)==0 and value('dialogue_seen')==199 and call('Handle')==299 and call('Live')==1)
check('creating result forbids reentrant Run',value('create_reentry')==4 and not value('runs'))
check('live result forbids duplicate create or Run',call('Create',7)==4 and call('RunAgain')==4 and value('creates')==1)
check('live result cannot clear binding',call('Clear')==4)
check('copy user choice ABI',call('Choice')==0 and value('result_seen')==299 and value('borrows')==1)
record=call('Record');copied=bytes(cpu.mem_read(record,524));check('owned terminated choice bytes',copied[:12]==struct.pack('<3I',1,7,8) and copied[12:21]==b'>cancel<\0')
check('result closes before dialogue and clears pin',call('Close')==0 and call('Handle')==0 and not call('Live') and value('close_reentry')==4)
check('owned copy survives SDK close',bytes(cpu.mem_read(record,524))==copied and not any(cpu.mem_read(symbols['text'],512)))
check('result close is not replayed',call('Close')==0 and value('closes')==1)
check('binding released without borrowed pointers',call('Clear')==0 and not call('Pinned') and call('ResultPhase')==0)
for fault in (2,3):
 begin();call('Fault',fault);check('ambiguous result constructor '+str(fault),call('Create',7)==7 and call('Live')==1 and call('SessionPhase')==4)
 check('ambiguous result never replays or clears '+str(fault),call('Create',7)==7 and call('Close')==7 and call('Clear')==7 and value('creates')==1 and not value('closes'))
for fault in (4,5):
 begin();call('Create',7);call('Fault',fault);check('failed choice publishes no record '+str(fault),call('Choice')==2 and not any(cpu.mem_read(call('Record'),524)))
 check('failed borrow can close known owned result '+str(fault),call('Close')==0 and not call('Live'))
for length in (0,1,511,512):
 begin();call('Create',7);call('Text',length);status=call('Choice');check('bounded choice length '+str(length),status==(0 if 0<length<512 else 2))
 if status:check('invalid bounded choice clears partial copy '+str(length),not any(cpu.mem_read(call('Record'),524)))
for fault in (6,7,8):
 begin();call('Create',7);call('Fault',fault);check('uncertain close retains original token '+str(fault),call('Close')==7 and call('Handle')==299 and call('Live')==1 and call('SessionPhase')==4)
 check('uncertain close never replayed '+str(fault),call('Close')==7 and call('Clear')==7 and value('closes')==1)
begin();call('Create',7);check('revoked live result prevents dialogue close',call('DialogueCloseNow')==4 and call('Handle')==299)
check('revoked result cannot publish stale choice',call('Choice')==2 and not value('borrows'))
check('revoked result still closes owned token',call('Close')==0)
for count in (0,1,10):
 begin();call('Create',7);call('SlotCount',count)
 check('bounded slot array copy '+str(count),call('SlotCopy')==0 and value('result_seen')==299 and value('slots')==1)
 address=call('SlotRecord');record=bytes(cpu.mem_read(address,5236));check('owned slot header '+str(count),record[:12]==struct.pack('<3I',1,7,count) and record[52:62]==b's0.number\0')
 if count:check('each returned slot string copied '+str(count),all(record[116+i*512:125+i*512]==b'>cancel<\0' for i in range(count)))
 call('Close');check('slot storage survives SDK close '+str(count),bytes(cpu.mem_read(address,5236))==record)
for mode in (12,13,15):
 begin();call('Create',7);call('Fault',mode);check('malformed slot array rejected '+str(mode),call('SlotCopy')==2 and not any(cpu.mem_read(call('SlotRecord'),5236)))
begin();call('Create',7);call('SlotCount',10);call('NullItem',5);check('null later slot clears partial copy',call('SlotCopy')==2 and not any(cpu.mem_read(call('SlotRecord'),5236)))
begin();call('Create',7);call('Text',512);check('unterminated slot string rejected',call('SlotCopy')==2 and not any(cpu.mem_read(call('SlotRecord'),5236)))
begin();call('Create',7);call('Text',511);check('maximum terminated slot string copied',call('SlotCopy')==0)
begin();call('Create',7);call('Text',0);check('empty slot string retained as present value',call('SlotCopy')==0 and struct.unpack('<I',cpu.mem_read(call('SlotRecord')+8,4))[0]==1)
for mode in (0,1,2):
 begin();call('Create',7);check('invalid slot key refused before SDK '+str(mode),call('BadKey',mode)==3 and not value('slots'))
begin();call('Create',7);call('State',5);check('revoked slot cannot publish data',call('SlotCopy')==2 and not value('slots'))
# Execute unmodified SDK exports with bounded fixture virtual methods. This
# proves output-pointer and close-error ABI independently of maintained stubs.
import pefile
sdk_path=ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/speechpak_hyundai_api.dll'
sdk=pefile.PE(str(sdk_path));image=sdk.get_memory_mapped_image();base=sdk.OPTIONAL_HEADER.ImageBase
cpu.mem_map(base,(len(image)+4095)&~4095);cpu.mem_write(base,image)
exports={e.name.decode():base+e.address for e in sdk.DIRECTORY_ENTRY_EXPORT.symbols if e.name}
symbols.update(SdkCreate=exports['lhs_pakDlgCreateResult'],SdkBorrow=exports['lhs_pakResBorrowUserChoice'],SdkClose=exports['lhs_pakResClose'],SdkSlot=exports['lhs_pakResBorrowSlotStringValue'])
DIALOGUE=0x710400;OBJECT=0x710500;DVT=0x710600;RESULT=0x710800;RVT=0x710900;OUT=0x710c00
CREATE=0x700400;BORROW=0x700404;CLOSE=0x700408;SLOT=0x70040c;sdk_fault=0;sdk_seen=[]
def word(a,v):cpu.mem_write(a,struct.pack('<I',v))
word(DIALOGUE+4,OBJECT);word(OBJECT,DVT);word(DVT+0x20,0);word(DVT+0x18,CREATE)
word(RESULT,RVT);word(RVT+0x28,0);word(RVT,BORROW);word(RVT+0x20,CLOSE);word(RVT+4,SLOT)
def sdk_method(u,pc,size,unused):
 a=u.reg_read(UC_ARM_REG_R0);b=u.reg_read(UC_ARM_REG_R1);sdk_seen.append((pc,a))
 if pc==CREATE:word(b,RESULT);status=31 if sdk_fault else 0
 elif pc==BORROW:status=0 if sdk_fault else symbols['text']
 elif pc==SLOT:word(u.reg_read(UC_ARM_REG_R2),symbols['items']);word(u.reg_read(UC_ARM_REG_R3),3);status=31 if sdk_fault else 0
 else:status=31 if sdk_fault else 0
 u.reg_write(UC_ARM_REG_R0,status);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
cpu.hook_add(UC_HOOK_CODE,sdk_method,begin=CREATE,end=SLOT)
word(OUT,0xdeadbeef);check('original SDK result constructor pointer ABI',call('SdkCreate',DIALOGUE,OUT)==0 and struct.unpack('<I',cpu.mem_read(OUT,4))[0]==RESULT and sdk_seen[-1]==(CREATE,OBJECT))
word(OUT,0xdeadbeef);check('original SDK choice borrows a pointer',call('SdkBorrow',RESULT,OUT)==0 and struct.unpack('<I',cpu.mem_read(OUT,4))[0]==symbols['text'] and sdk_seen[-1]==(BORROW,RESULT))
word(OUT,RESULT);check('original SDK successful close clears handle',call('SdkClose',OUT)==0 and not any(cpu.mem_read(OUT,4)) and sdk_seen[-1]==(CLOSE,RESULT))
sdk_fault=1;word(OUT,RESULT);check('original SDK failed close also clears handle',call('SdkClose',OUT)==31 and not any(cpu.mem_read(OUT,4)))
word(OUT,0xdeadbeef);check('original SDK failed creation does not publish result',call('SdkCreate',DIALOGUE,OUT)==31 and struct.unpack('<I',cpu.mem_read(OUT,4))[0]==0xdeadbeef)
word(OUT,0xdeadbeef);check('original SDK can return success with null borrowed choice',call('SdkBorrow',RESULT,OUT)==0 and not any(cpu.mem_read(OUT,4)))
sdk_fault=0;word(OUT,0);word(OUT+4,0);check('original SDK slot array/count pointer ABI',call('SdkSlot',RESULT,symbols['text'],OUT,OUT+4)==0 and struct.unpack('<2I',cpu.mem_read(OUT,8))==(symbols['items'],3) and sdk_seen[-1]==(SLOT,RESULT))
sdk_fault=1;check('original SDK slot propagates method error',call('SdkSlot',RESULT,symbols['text'],OUT,OUT+4)==31)
assert all(digest(HERE/n)==v for n,v in hashes.items())
report={'passed':True,'compiledARM':True,'caseCount':len(cases),'cases':cases,'sourceFilesSHA256':hashes,'producerSHA256':digest(Path(__file__)),'originalSdkSHA256':digest(sdk_path),'originalSdkExportsExecuted':True,'scope':'Production result/session ownership with faulting SDK boundaries plus original ARM result exports with fixture virtual methods; copied choice/lifetime/fault evidence, no recognized phrase or command delivery','physicalHardwareTested':False,'recognitionExecuted':False}
(HERE.parent/'GMarket-replacement-v1-candidate/speech-result-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({'passed':True,'caseCount':len(cases)},indent=2))
