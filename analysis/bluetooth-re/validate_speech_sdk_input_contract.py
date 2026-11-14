"""Original SDK microphone constructor ABI, independent of maintained callbacks.
Only object initialization and open callback are fixtures. No wave device proof.
"""
from pathlib import Path
import hashlib,json,struct,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import *
source=ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/speechpak_hyundai_api.dll'
pe=pefile.PE(str(source));image=pe.get_memory_mapped_image();base=pe.OPTIONAL_HEADER.ImageBase
cpu=Uc(UC_ARCH_ARM,UC_MODE_ARM);cpu.mem_map(base,(len(image)+4095)&~4095);cpu.mem_write(base,image)
cpu.mem_map(0x700000,0x40000)
OBJECT=0x700000;PROVIDED=0x701000;CALLBACK=0x720000;CLOSE=0x720004;SP=0x73f000;STOP=0x73fff0
GLOBAL=0x1006aae8;events=[];callback_error=0
registers=(UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)
def put(a,v):cpu.mem_write(a,struct.pack('<I',v))
def word(a):return struct.unpack('<I',cpu.mem_read(a,4))[0]
def hook(u,pc,n,_):
 if pc==0x100091a0:result=0
 elif pc==CALLBACK:
  events.append(tuple(u.reg_read(r) for r in registers));result=callback_error
  # Factory audio-in Open consumes a pointer to an owned audio handle slot.
  put(u.reg_read(UC_ARM_REG_R0),0x12345678)
 else:return
 u.reg_write(UC_ARM_REG_R0,result);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
cpu.hook_add(UC_HOOK_CODE,hook)
cases=[]
for rate in (8000,16000,22000):
 for callback_error in (0,1,1001):
  events.clear();cpu.mem_write(OBJECT,bytes(64));put(GLOBAL,0);put(PROVIDED,0xabcdef01)
  # Constructor stack arguments: start, stop, get, return, has, context.
  cpu.mem_write(SP,struct.pack('<6I',0x720008,0x72000c,0x720010,0x720014,0x720018,PROVIDED))
  for r,v in zip(registers,(OBJECT,rate,CALLBACK,CLOSE)):cpu.reg_write(r,v)
  cpu.reg_write(UC_ARM_REG_SP,SP);cpu.reg_write(UC_ARM_REG_LR,STOP)
  cpu.emu_start(0x10021500,STOP,count=10000)
  assert cpu.reg_read(UC_ARM_REG_PC)==STOP
  result=cpu.reg_read(UC_ARM_REG_R0);assert result==(0x87602001 if callback_error else 0)
  assert len(events)==1 and events[0][:2]==(GLOBAL,rate)
  assert word(OBJECT+0x30)==GLOBAL and word(GLOBAL)==0x12345678
  assert word(PROVIDED)==0xabcdef01 and word(OBJECT+0x14)==CALLBACK and word(OBJECT+0x18)==CLOSE
  cases.append({'rate':rate,'callbackError':callback_error,'sdkError':hex(result),'sdkOwnedTokenPassed':True,'providedContextUnusedByOpen':True})
report={'passed':True,'caseCount':len(cases),'cases':cases,'originalSHA256':hashlib.sha256(source.read_bytes()).hexdigest(),
 'producerSHA256':hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
 'scope':'Original SDK ARM constructor 0x10021500 supplies internal handle-slot address 0x1006aae8 as microphone-open context, rather than caller context. Nonzero callback result maps to 0x87602001. Original instructions executed with fixture object initializer/callback; no live driver, speech initialization or physical proof.'}
(HERE/'speech-sdk-input-contract-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','caseCount','scope')},indent=2))
