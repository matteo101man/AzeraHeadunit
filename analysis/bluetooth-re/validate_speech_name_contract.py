"""Execute the original SDK name export and VoiceHandler null-name wrapper."""
from pathlib import Path
import hashlib,json,struct,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1];sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import *
factory=ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK'
cpu=Uc(UC_ARCH_ARM,UC_MODE_ARM);identity={}
for name in ('HGAVoiceHandler.exe','speechpak_hyundai_api.dll'):
 p=factory/name;pe=pefile.PE(str(p));d=pe.get_memory_mapped_image();b=pe.OPTIONAL_HEADER.ImageBase
 cpu.mem_map(b,(len(d)+4095)&~4095);cpu.mem_write(b,d);identity[name]=hashlib.sha256(p.read_bytes()).hexdigest()
 if name.endswith('.dll'):
  entry=next(b+e.address for e in pe.DIRECTORY_ENTRY_EXPORT.symbols if e.name==b'lhs_pakDlgBorrowName')
cpu.mem_map(0x700000,0x40000);ROOT_HANDLE=0x700000;COMPONENT=0x701000;VTABLE=0x702000;GETTER=0x703000;NAME=0x704000;STOP=0x73fff0
events=[];result=0
def put(a,v):cpu.mem_write(a,struct.pack('<I',v))
def hook(u,pc,size,_):
 if pc==0x490f4:u.reg_write(UC_ARM_REG_PC,entry)
 elif pc==GETTER:
  events.append(u.reg_read(UC_ARM_REG_R0));u.reg_write(UC_ARM_REG_R0,result);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
cpu.hook_add(UC_HOOK_CODE,hook)
cpu.mem_write(NAME,b'DialogDialNumber\0');put(ROOT_HANDLE+4,COMPONENT);put(COMPONENT,VTABLE);put(VTABLE+0x10,GETTER)
cases=[]
for offset in (0,4,16,64):
 put(VTABLE+0x20,offset)
 for result in (0,NAME):
  for wrapped in (False,True):
   events.clear();cpu.reg_write(UC_ARM_REG_R0,ROOT_HANDLE);cpu.reg_write(UC_ARM_REG_SP,0x73f000);cpu.reg_write(UC_ARM_REG_LR,STOP)
   cpu.emu_start(0x42e40 if wrapped else entry,STOP,count=10000)
   assert cpu.reg_read(UC_ARM_REG_PC)==STOP
   actual=cpu.reg_read(UC_ARM_REG_R0);assert events==[COMPONENT-offset]
   if wrapped and not result:assert bytes(cpu.mem_read(actual,7))==b'<null>\0'
   else:assert actual==result
   cases.append({'offset':offset,'nullResult':result==0,'wrapped':wrapped})
cpu.mem_write(0x705000,struct.pack('<I',ROOT_HANDLE));cpu.reg_write(UC_ARM_REG_R0,0x705000)
cpu.reg_write(UC_ARM_REG_R1,NAME);cpu.reg_write(UC_ARM_REG_R2,0);cpu.reg_write(UC_ARM_REG_R3,0)
cpu.reg_write(UC_ARM_REG_CPSR,0x10)
cpu.reg_write(UC_ARM_REG_SP,0x73f000);cpu.reg_write(UC_ARM_REG_LR,STOP)
cpu.emu_start(0x41700,0x42e40,count=10000)
assert cpu.reg_read(UC_ARM_REG_PC)==0x42e40 and cpu.reg_read(UC_ARM_REG_R0)==ROOT_HANDLE
cases.append({'factoryGenericCallback':'0x41700','nameArgument':'first word of callback context; current dialogue handle, not SpeechPAK root'})
report={'passed':True,'caseCount':len(cases),'cases':cases,'originals':identity,'exportAddress':hex(entry),
 'producerSHA256':hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
 'scope':'Original SDK ARM export dispatch and factory wrapper with fixture dialogue/component/vtable/getter, plus actual generic callback loading the name argument from context[0]. Fixture variable ROOT_HANDLE represents an opaque dialogue handle, not proof of SpeechPAK root compatibility. Not an initialized speech engine, native SDK invocation or physical evidence.',
 'speechEngineInitialized':False,'physicalHardwareTested':False}
(HERE/'speech-name-contract-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','caseCount','scope')},indent=2))
