"""Execute maintained VAD callback code as ARM, with faultable ownership providers."""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import *
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
names=('runtime/speech-vad.c','runtime/speech-vad.h','runtime/speech-assets.h','runtime/protocol.h','validate-speech-vad.py')
hashes={n:digest(HERE/n) for n in names};BUILD=HERE/'build/speech-vad-tests';BUILD.mkdir(parents=True,exist_ok=True)
(BUILD/'harness.c').write_text(r'''
#include "../../runtime/speech-vad.c"
GM_SPEECH_VAD owner;GM_SPEECH_ASSETS assets;
GM_U8 original[3]={1,2,3},pool[8][512],saved[512],input[512];char text[512],number[33];
void*out;GM_U32 bytes,valid,allocs,frees,writes,save_bytes,allocation_fault,release_fault,save_fault;
void*Allocate(GM_U32 n){allocs++;if(allocation_fault||allocs>8||n>512)return 0;return pool[allocs-1];}
GM_U32 Release(void*p){(void)p;frees++;return release_fault;}
GM_U32 Save(const void*p,GM_U32 n){GM_U32 i;writes++;save_bytes=n;if(n>512)return GM_REJECTED;for(i=0;i<n;i++)saved[i]=((const GM_U8*)p)[i];return save_fault;}
GM_SPEECH_VAD_API api={Allocate,Release,Save};
void Entry(void){gm_speech_vad_init(&owner);gm_vad_zero(&assets,sizeof assets);assets.phase=GM_ASSETS_READY;
 assets.items[3].data=original;assets.items[3].bytes=3;out=(void*)0xdeadbeef;bytes=valid=0xdeadbeef;
 allocs=frees=writes=save_bytes=allocation_fault=release_fault=save_fault=0;gm_vad_zero(number,sizeof number);}
GM_U32 Bind(GM_U32 epoch){return gm_speech_vad_bind(&owner,&assets,&api,epoch);}
GM_U32 Load(void){return ((GM_U32(*)(void*,void**,GM_U32*,GM_U32*))owner.table[2])(&owner,&out,&bytes,&valid);}
GM_U32 ReleaseOut(void){return ((GM_U32(*)(void*,void*))owner.table[3])(&owner,out);}
GM_U32 ReleaseBad(void){return gm_vad_release(&owner,input);}
GM_U32 SaveTags(GM_U32 reset,GM_U32 n){return ((GM_U32(*)(void*,GM_U32,GM_U32,const void*,GM_U32))owner.table[4])(&owner,99,reset,input,n);}
GM_U32 Number(void){return ((GM_U32(*)(void*,const char*))owner.table[5])(&owner,text);}
GM_U32 Pop(GM_U32 epoch){return gm_speech_vad_number(&owner,epoch,number);}
void Revoke(void){gm_speech_vad_revoke(&owner);}GM_U32 Clear(void){return gm_speech_vad_clear(&owner);}
GM_U32 Table(void){return (GM_U32)owner.table;}GM_U32 Context(void){return (GM_U32)&owner;}
GM_U32 Pending(void){return (GM_U32)owner.pending;}GM_U32 Borrowed(void){return (GM_U32)owner.borrowed;}
GM_U32 Unknown(void){return owner.unknown;}GM_U32 Cause(void){return owner.cause_error;}
GM_U32 Failed(void){return owner.failed;}GM_U32 Tags(void){return (GM_U32)owner.tags;}
GM_U32 NullLoad(GM_U32 index){return gm_vad_load(&owner,index==0?0:&out,index==1?0:&bytes,index==2?0:&valid);}
GM_U32 NullSave(void){return gm_vad_save(&owner,0,1,0,1);}
GM_U32 NullNumber(void){return gm_vad_number_callback(&owner,0);}
void Empty(void){assets.items[3].data=0;assets.items[3].bytes=0;}
void BadAsset(GM_U32 n){assets.items[3].bytes=n;assets.items[3].data=0;}
void Fault(GM_U32 a,GM_U32 r,GM_U32 s){allocation_fault=a;release_fault=r;save_fault=s;}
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
 cpu.reg_write(UC_ARM_REG_SP,0x71fff0);cpu.reg_write(UC_ARM_REG_LR,0x8fff0);cpu.emu_start(symbols[n],0x8fff0,count=1000000)
 assert cpu.reg_read(UC_ARM_REG_PC)==0x8fff0,n
 return cpu.reg_read(UC_ARM_REG_R0)
def value(n):return struct.unpack('<I',bytes(cpu.mem_read(symbols[n],4)))[0]
def read(a,n):return bytes(cpu.mem_read(a,n))
cases=[]
def check(n,ok):assert ok,n;cases.append(n)
def begin():call('Entry');assert call('Bind',7)==0
def text(s):cpu.mem_write(symbols['text'],s+b'\0')
call('Entry');check('zero session invalid',call('Bind',0)==3);check('valid bind',call('Bind',7)==0)
table=struct.unpack('<10I',read(call('Table'),40))
check('40-byte table context and trailing zeros',table[0]==40 and table[1]==call('Context') and all(table[2:6]) and not any(table[6:]))
check('rebind denied',call('Bind',8)==4)
check('load returns valid independent allocation',call('Load')==0 and value('valid')==1 and value('bytes')==3 and read(value('out'),3)==b'\1\2\3' and value('out')!=symbols['original'])
cpu.mem_write(value('out'),b'xxx');check('SDK writes cannot alter current tags',read(call('Tags'),3)==b'\1\2\3')
check('borrow blocks clear',call('Clear')==4)
check('release owned allocation',call('ReleaseOut')==0 and value('frees')==1 and call('Borrowed')==0)
call('Revoke');check('clear never frees factory asset',call('Clear')==0 and value('frees')==1 and read(symbols['original'],3)==b'\1\2\3')
begin();check('duplicate loads latch failure',call('Load')==0 and call('Load')==1 and call('Cause')==170)
check('failed output initialized',value('out')==0 and value('bytes')==0 and value('valid')==0)
# Release via the recorded owner pointer, as caller retains the first returned allocation.
cpu.mem_write(symbols['out'],struct.pack('<I',call('Borrowed')))
check('release still allowed after functional failure',call('ReleaseOut')==0)
for reset,expected in ((0,b'\1\2\3abcd'),(1,b'abcd'),(2,b'abcd')):
 begin();cpu.mem_write(symbols['input'],b'abcd')
 check('append/reset full image '+str(reset),call('SaveTags',reset,4)==0 and value('save_bytes')==len(expected) and read(symbols['saved'],len(expected))==expected)
 cpu.mem_write(symbols['input'],b'xxxx');check('saved image detached from caller '+str(reset),read(call('Tags'),len(expected))==expected)
 check('load adopted tag revision '+str(reset),call('Load')==0 and read(value('out'),len(expected))==expected)
 call('ReleaseOut');call('Revoke');check('clear releases owned revision '+str(reset),call('Clear')==0 and value('frees')==2)
begin();cpu.mem_write(symbols['input'],b'abcd');call('Load');borrow=call('Borrowed');call('SaveTags',1,4)
check('old borrowed image survives save',read(borrow,3)==b'\1\2\3')
call('ReleaseOut');call('SaveTags',0,4)
check('successive save retires prior owned image',value('frees')==2 and read(call('Tags'),8)==b'abcdabcd')
for failure in (8,7):
 begin();cpu.mem_write(symbols['input'],b'abcd');call('Fault',0,0,failure)
 check('save fault retains candidate '+str(failure),call('SaveTags',1,4)==1 and call('Pending')!=0 and call('Tags')==symbols['original'])
 before=value('writes');check('save fault never retries '+str(failure),call('SaveTags',1,4)==1 and value('writes')==before)
 call('Revoke');check('uncertain commit retains candidate '+str(failure),call('Clear')==(7 if failure==7 else 0) and value('frees')==(0 if failure==7 else 1))
begin();call('Fault',1,0,0);check('load allocation failure initializes outputs',call('Load')==1 and value('valid')==0 and value('out')==0 and call('Cause')==8)
begin();call('Fault',1,0,0);check('save allocation failure never commits',call('SaveTags',1,4)==1 and value('writes')==0 and not call('Pending'))
begin();call('Load');call('Fault',0,7,0);check('release fault retains allocation',call('ReleaseOut')==1 and call('Borrowed')!=0 and call('Unknown')==1)
call('Revoke');check('unknown release prevents owner clearing',call('Clear')==7 and call('Borrowed')!=0)
begin();cpu.mem_write(symbols['input'],b'abcd');call('SaveTags',1,4);old=call('Tags');call('Fault',0,7,0)
check('adoption release fault retains old and new images',call('SaveTags',1,4)==1 and call('Tags')==old and call('Pending')!=0 and call('Unknown')==1)
before=value('frees');call('Revoke');check('adoption fault never double frees',call('Clear')==7 and value('frees')==before)
for n in (1,16777217):
 call('Entry');call('BadAsset',n);check('invalid initial tags '+str(n),call('Bind',7)==3)
call('Entry');call('Empty');call('Bind',7);check('missing tags valid empty load',call('Load')==0 and value('out')==0 and value('bytes')==0 and value('valid')==1 and value('allocs')==0)
for n in (0,1,2):begin();check('null load result '+str(n),call('NullLoad',n)==1 and value('allocs')==0)
begin();check('null save data rejected',call('NullSave')==1 and not value('writes'))
begin();check('empty save has no allocation or commit',call('SaveTags',0,0)==0 and not value('allocs') and not value('writes'))
begin();check('oversized save refused before copy',call('SaveTags',0,16777217)==1 and not value('allocs'))
# The total length check precedes any attempted oversized data copy.
call('Entry');call('Bind',7)
check('append overflow refused before allocation',call('SaveTags',0,16777216)==1 and not value('allocs') and call('Cause')==223)
begin();check('foreign release never frees',call('ReleaseBad')==1 and not value('frees'))
for raw,normalized in ((b'12, 34-56',b'123456'),(b'+1 (555)',None),(b'  +1_23.4\t5\n6\r7',b'+1234567'),(b'*123#',b'*123#'),(b'9'*32,b'9'*32)):
 begin();text(raw)
 if normalized is None:check('unsupported number syntax refused '+str(raw),call('Number')==1 and call('Failed')==1);continue
 check('number text copied '+str(raw),call('Number')==0)
 text(b'changed');check('wrong epoch cannot consume number '+str(raw),call('Pop',8)==8)
 check('normalized number exact '+str(raw),call('Pop',7)==0 and read(symbols['number'],len(normalized)+1)==normalized+b'\0')
 check('number consumes once '+str(raw),call('Pop',7)==4)
for raw in (b'',b'+',b'12+3',b'A123',b'9'*33,b' '*256,b'12/34',b'\xff'):
 begin();text(raw);check('invalid/oversized number '+str(raw),call('Number')==1 and call('Pop',7)==7)
begin();check('null number refused',call('NullNumber')==1)
begin();text(b'123');call('Number');text(b'456');check('pending number never overwritten',call('Number')==1 and call('Cause')==170 and call('Pop',7)==7)
begin();text(b'123');call('Number');call('Load');call('Revoke')
check('retirement denies functional callbacks',call('Number')==1 and call('SaveTags',1,4)==1 and call('Load')==1 and call('Pop',7)==8)
cpu.mem_write(symbols['out'],struct.pack('<I',call('Borrowed')))
check('retired SDK may release its buffer',call('ReleaseOut')==0 and call('Clear')==0)
check('retired table remains stable and cannot rebind',struct.unpack('<10I',read(call('Table'),40))==table and call('Bind',9)==4)
contract=ROOT/'analysis/bluetooth-re/speech-vad-contract-validation.json';original=json.loads(contract.read_text())
assert original['passed'] and original['originalSHA256']==digest(ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/HGAVoiceHandler.exe')
assert original['producerSHA256']==digest(ROOT/'analysis/bluetooth-re/validate_speech_vad_contract.py')
assert hashes=={n:digest(HERE/n) for n in names}
report={'passed':True,'compiledARM':True,'caseCount':len(cases),'cases':cases,'sourceFilesSHA256':hashes,
 'producerSHA256':digest(Path(__file__)),'originalContractSHA256':digest(contract),'originalVoiceHandlerSHA256':original['originalSHA256'],
 'scope':'Maintained VAD ARM table with fixture allocation/release/private commit APIs and recognition strings. No native SDK, CE tag persistence, controller dialing or physical readiness evidence.',
 'speechEngineInitialized':False,'controllerIntegrated':False,'physicalHardwareTested':False}
OUT=HERE.parent/'GMarket-replacement-v1-candidate';(OUT/'speech-vad-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','caseCount','scope')},indent=2))
