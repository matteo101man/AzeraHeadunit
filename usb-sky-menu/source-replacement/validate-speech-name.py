"""ARM export binding/reference lifetime and live-root guards for name provider."""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1];sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import *
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
names=('runtime/speech-name.c','runtime/speech-name.h','runtime/speech-library.h','runtime/speech-engine.h','runtime/speech-assets.h','runtime/protocol.h','validate-speech-name.py')
hashes={n:digest(HERE/n) for n in names};BUILD=HERE/'build/speech-name-tests';BUILD.mkdir(parents=True,exist_ok=True)
(BUILD/'harness.c').write_text(r'''
#include "../../runtime/speech-name.c"
GM_SPEECH_NAME name;GM_SPEECH_LIBRARY library;GM_SPEECH_ENGINE engine;
GM_U32 loads,resolves,frees,calls,fault,root_seen,export_ok,null_name,retire,token=199,token_error,token_calls;const char*out;
void*LoadLibraryW(const unsigned short*p){(void)p;loads++;return fault==1?0:(void*)(fault==2?88:77);}
const char*Borrow(GM_U32 root){calls++;root_seen=root;if(retire)gm_speech_name_revoke(&name);return null_name?0:"DialogDialNumber";}
void*GetProcAddressW(void*m,const unsigned short*p){GM_U32 i;const unsigned short*expected=(const unsigned short*)L"lhs_pakDlgBorrowName";resolves++;export_ok=m==(void*)77;for(i=0;p[i]||expected[i];i++)if(p[i]!=expected[i])export_ok=0;return fault==3?0:(void*)Borrow;}
int FreeLibrary(void*m){(void)m;frees++;return fault!=4;}
GM_U32 GetLastError(void){return 31;}
void Entry(void){GM_U32 i;gm_speech_name_init(&name);for(i=0;i<sizeof engine;i++)((GM_U8*)&engine)[i]=0;for(i=0;i<sizeof library;i++)((GM_U8*)&library)[i]=0;
 library.phase=GM_LIBRARY_READY;library.module=(void*)77;library.owner=&engine;loads=resolves=frees=calls=fault=root_seen=export_ok=null_name=retire=0;out=(const char*)0xdeadbeef;token=199;token_error=token_calls=0;}
GM_U32 Open(GM_U32 epoch){return gm_speech_name_open(&name,&library,(const unsigned short*)L"\\DiskB\\speech.dll",epoch);}
GM_U32 Relative(void){return gm_speech_name_open(&name,&library,(const unsigned short*)L"speech.dll",7);}
GM_U32 Name(void){return gm_speech_name_borrow(&name,&out);}
GM_U32 Close(void){return gm_speech_name_close(&name);}void Revoke(void){gm_speech_name_revoke(&name);}
void Engine(GM_U32 phase,GM_U32 root,GM_U32 orphan){engine.phase=phase;engine.root=root;engine.orphaned=orphan;engine.vde=phase==GM_ENGINE_READY?root:0;engine.step=phase==GM_ENGINE_READY?GM_ENGINE_DONE:0;}
void RootOnly(void){engine.vde=0;}
void Library(GM_U32 phase,GM_U32 module){library.phase=phase;library.module=(void*)module;}
void Fault(GM_U32 n){fault=n;}void Null(void){null_name=1;}void Retire(void){retire=1;}
GM_U32 Current(void*c,GM_U32*out){(void)c;token_calls++;*out=token;return token_error;}
GM_U32 Source(GM_U32 epoch){return gm_speech_name_dialogue_source(&name,0,Current,epoch);}
void Token(GM_U32 value,GM_U32 error){token=value;token_error=error;}
GM_U32 Phase(void){return name.phase;}GM_U32 Module(void){return (GM_U32)name.module;}GM_U32 Cause(void){return name.cause_error;}
GM_U32 NullOut(void){return gm_speech_name_borrow(&name,0);}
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
 cpu.reg_write(UC_ARM_REG_SP,0x71fff0);cpu.reg_write(UC_ARM_REG_LR,0x8fff0);cpu.emu_start(symbols[n],0x8fff0,count=1000000)
 assert cpu.reg_read(UC_ARM_REG_PC)==0x8fff0,n
 return cpu.reg_read(UC_ARM_REG_R0)
def value(n):return struct.unpack('<I',bytes(cpu.mem_read(symbols[n],4)))[0]
cases=[]
def check(n,ok):assert ok,n;cases.append(n)
def begin():call('Entry');assert call('Open',7)==0;assert call('Source',7)==0
call('Entry');check('relative path refused',call('Relative')==3 and not value('loads'))
check('zero epoch refused',call('Open',0)==3 and not value('loads'))
check('unbound borrow initializes null',call('Name')==2 and value('out')==0 and not value('calls'))
check('open pins same module and exact export',call('Open',7)==0 and call('Module')==77 and value('export_ok')==1)
check('double binding refused',call('Open',8)==4 and value('loads')==1)
check('armed close denied',call('Close')==4 and not value('frees'))
check('empty engine never calls SDK',call('Name')==2 and not value('calls'))
for phase,root,orphan in ((0,99,0),(1,0,0),(2,0,0),(3,99,0),(2,99,1)):
 begin();call('Engine',phase,root,orphan);check('invalid owner avoids SDK '+str((phase,root,orphan)),call('Name')==2 and not value('calls'))
begin();call('Engine',1,99,0);check('partial root initialization never calls SDK getter',call('Name')==2 and not value('calls'))
begin();call('Engine',2,99,0);call('RootOnly');check('ready-looking owner without dialogue device refused',call('Name')==2 and not value('calls'))
for phase in (2,):
 begin();call('Engine',phase,99,0);check('native signature receives owned dialogue '+str(phase),call('Name')==0 and value('root_seen')==199 and value('out')!=0)
 call('Null');check('valid null result distinct from unavailable '+str(phase),call('Name')==0 and value('out')==0 and value('calls')==2)
 call('Revoke');check('live engine close denied '+str(phase),call('Close')==4 and not value('frees'))
 call('Engine',0,0,0);check('revoked empty owner releases reference '+str(phase),call('Close')==0 and value('frees')==1 and call('Module')==0)
 check('closed provider cannot call stale export '+str(phase),call('Name')==2 and value('calls')==2 and call('Close')==0 and value('frees')==1)
for library_phase,module in ((0,77),(1,88),(2,77)):
 begin();call('Engine',2,99,0);call('Library',library_phase,module)
 check('stale library refuses root '+str((library_phase,module)),call('Name')==2 and not value('calls'))
for fault in (1,2,3):
 call('Entry');call('Fault',fault);check('binding fault cleans reference '+str(fault),call('Open',7)==2 and not call('Module') and value('frees')==(fault!=1))
# Trigger mismatch plus failed release in one open, preserving the uncertain ref.
call('Entry');call('Fault',4);call('Library',1,88)
check('failed binding unload retains unknown reference',call('Open',7)==7 and call('Phase')==2 and call('Module')==77)
check('uncertain binding is never retried',call('Open',7)==4 and call('Close')==7 and value('loads')==1 and value('frees')==1)
begin();call('Engine',2,99,0);call('Retire');check('revocation during borrow refuses returned name',call('Name')==2 and value('out')==0 and call('Cause')==5)
begin();call('Revoke');call('Fault',4);check('failed close retains module',call('Close')==7 and call('Phase')==2 and call('Module')==77)
check('failed close never double releases',call('Close')==7 and value('frees')==1)
begin();check('source cannot be rebound',call('Source',7)==4)
call('Entry');call('Open',7);call('Engine',2,99,0);check('ready engine without dialogue source refused',call('Name')==2 and not value('calls'))
check('source epoch mismatch refused',call('Source',8)==2)
for token,error in ((0,0),(199,2),(199,7)):
 begin();call('Engine',2,99,0);call('Token',token,error);check('missing or failed dialogue '+str((token,error)),call('Name')!=0 and not value('calls'))
begin();check('null output invalid',call('NullOut')==3 and not value('calls'))
contract=ROOT/'analysis/bluetooth-re/speech-name-contract-validation.json';original=json.loads(contract.read_text())
assert original['passed'] and original['producerSHA256']==digest(ROOT/'analysis/bluetooth-re/validate_speech_name_contract.py')
for n,h in original['originals'].items():assert h==digest(ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK'/n)
assert hashes=={n:digest(HERE/n) for n in names}
report={'passed':True,'compiledARM':True,'caseCount':len(cases),'cases':cases,'sourceFilesSHA256':hashes,'producerSHA256':digest(Path(__file__)),
 'originalContractSHA256':digest(contract),'originals':original['originals'],
 'scope':'Maintained name provider ARM with fixture loader, opaque modules, owned-dialogue provider API and failure cases; no initialized speech engine or physical evidence.',
 'speechEngineInitialized':False,'physicalHardwareTested':False,'controllerIntegrated':False}
OUT=HERE.parent/'GMarket-replacement-v1-candidate';(OUT/'speech-name-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','caseCount','scope')},indent=2))
