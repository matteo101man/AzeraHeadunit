"""Differential ARM replay of factory phone/training prompt policy plus owner faults."""
from pathlib import Path
import hashlib,json,subprocess,struct,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import *
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
names=('runtime/speech-dialogue.c','runtime/speech-dialogue.h','runtime/speech-dialogue-table.h','runtime/protocol.h','validate-speech-dialogue.py')
hashes={n:digest(HERE/n) for n in names};BUILD=HERE/'build/speech-dialogue-tests';BUILD.mkdir(parents=True,exist_ok=True)
(BUILD/'harness.c').write_text(r'''
#include "../../runtime/speech-dialogue.c"
GM_SPEECH_DIALOGUE owner;char dialogue[512],prompt[512],events[8][64];GM_U32 emitted,fault,reentry,retire,inner;
GM_U32 Emit(void*ctx,const char*event){GM_U32 i;if(ctx!=(void*)99)return GM_INVALID;
 if(emitted>=8)return GM_BUSY;for(i=0;event[i]&&i<63;i++)events[emitted][i]=event[i];events[emitted++][i]=0;
 if(reentry)inner=gm_speech_dialogue_prompt(&owner,7,dialogue,prompt);
 if(retire)gm_speech_dialogue_revoke(&owner);return fault;}
void Entry(void){gm_speech_dialogue_init(&owner);emitted=fault=reentry=retire=inner=0;owner.suppressed=1;}
GM_U32 Bind(GM_U32 engine){return gm_speech_dialogue_bind(&owner,Emit,(void*)99,7,engine);}
GM_U32 Apply(GM_U32 epoch,GM_U32 dnull,GM_U32 pnull){emitted=0;return gm_speech_dialogue_prompt(&owner,epoch,dnull?0:dialogue,pnull?0:prompt);}
void Fault(GM_U32 e,GM_U32 re,GM_U32 r){fault=e;reentry=re;retire=r;}
void Revoke(void){gm_speech_dialogue_revoke(&owner);}
GM_U32 Pending(void){return owner.pending;}GM_U32 Continuation(void){return owner.continuation;}GM_U32 Suppressed(void){return owner.suppressed;}
GM_U32 Failed(void){return owner.failed;}GM_U32 Unknown(void){return owner.unknown;}GM_U32 Cause(void){return owner.cause_error;}GM_U32 Busy(void){return owner.busy;}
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
def text(n,s):
 if s is not None:cpu.mem_write(symbols[n],s.encode()+b'\0')
def output():return [bytes(cpu.mem_read(symbols['events']+i*64,64)).split(b'\0')[0].decode() for i in range(value('emitted'))]
cases=[]
def check(n,ok):assert ok,(n,output());cases.append(n)
contract=ROOT/'analysis/bluetooth-re/speech-dialogue-contract-validation.json';original=json.loads(contract.read_text())
assert original['passed'] and original['originalSHA256']==digest(ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/HGAVoiceHandler.exe')
assert original['producerSHA256']==digest(ROOT/'analysis/bluetooth-re/validate_speech_dialogue_contract.py')
assert original['tableSHA256']==digest(HERE/'runtime/speech-dialogue-table.h')
for scenario in original['scenarios']:
 call('Entry');assert call('Bind',scenario['engineAvailable'])==0
 for index,((dialogue,prompt),expected) in enumerate(zip(scenario['steps'],scenario['observations'])):
  text('dialogue',dialogue);text('prompt',prompt);label=scenario['name']+' step '+str(index)
  check('factory success '+label,call('Apply',7,int(dialogue is None),int(prompt is None))==0)
  check('exact factory event order '+label,output()==expected['events'])
  check('exact factory pending/correction/suppression '+label,(call('Pending'),call('Continuation'),call('Suppressed'))==(expected['pending'],expected['continuation'],expected['suppressed']))
def begin():call('Entry');assert call('Bind',1)==0;text('dialogue','DialogDialNumber');text('prompt','<connect>')
call('Entry');check('invalid engine flag',call('Bind',2)==3)
begin();check('rebind denied',call('Bind',1)==4)
check('wrong epoch is inert',call('Apply',8,0,0)==8 and not output() and not call('Failed'))
check('zero epoch invalid',call('Apply',0,0,0)==3 and not output())
for n in (0,1):
 begin();cpu.mem_write(symbols['dialogue' if n==0 else 'prompt'],b'x'*512)
 check('bounded string refusal '+str(n),call('Apply',7,0,0)==8 and call('Failed')==1 and call('Cause')==87 and not output())
begin();text('dialogue','Dialog'+'x'*505);text('prompt','<connect>'+'x'*502)
check('maximum 511-byte strings accepted',call('Apply',7,0,0)==0 and output()==['>dial<'])
for failure in (8,7):
 begin();call('Fault',failure,0,0)
 check('event sink failure '+str(failure),call('Apply',7,0,0)==(7 if failure==7 else 8) and call('Failed') and call('Unknown')==(failure==7) and not call('Busy'))
 check('failed sink never replayed '+str(failure),call('Apply',7,0,0)==(7 if failure==7 else 8) and not output())
begin();call('Fault',0,1,0)
check('sink reentrancy stops lifecycle',call('Apply',7,0,0)==8 and value('inner')==8 and call('Cause')==170 and len(output())==1 and not call('Busy'))
begin();call('Fault',0,0,1)
check('sink revocation stops lifecycle',call('Apply',7,0,0)==8 and call('Cause')==5 and not call('Busy'))
begin();text('prompt','<beep>');call('Apply',7,0,0);check('pending delayed rule',call('Pending')==40)
call('Revoke');check('retirement clears continuation and pending',call('Pending')==0xffffffff and call('Continuation')==0)
text('prompt','<train(d.utterance[x++])>');check('retired policy cannot emit',call('Apply',7,0,0)==8 and not output())
check('retired policy cannot rebind',call('Bind',1)==4)
assert hashes=={n:digest(HERE/n) for n in names}
report={'passed':True,'compiledARM':True,'caseCount':len(cases),'originalReplaySteps':original['caseCount'],'cases':cases,'sourceFilesSHA256':hashes,
 'producerSHA256':digest(Path(__file__)),'originalContractSHA256':digest(contract),'originalVoiceHandlerSHA256':original['originalSHA256'],
 'scope':'Maintained phone/training prompt policy executed as ARM against original ARM state/event observations, plus bounded strings, epochs, event failures, reentrancy and revocation. Event sink fixture only; no native SDK/controller/physical proof.',
 'speechEngineInitialized':False,'controllerIntegrated':False,'physicalHardwareTested':False}
OUT=HERE.parent/'GMarket-replacement-v1-candidate';(OUT/'speech-dialogue-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','caseCount','originalReplaySteps','scope')},indent=2))
