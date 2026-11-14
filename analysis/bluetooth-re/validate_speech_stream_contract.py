"""Execute the factory stream callbacks; fixture only the window/message boundary."""
from pathlib import Path
import hashlib,json,struct,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import *
path=ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/HGAVoiceHandler.exe'
pe=pefile.PE(str(path));data=pe.get_memory_mapped_image();base=pe.OPTIONAL_HEADER.ImageBase
cpu=Uc(UC_ARCH_ARM,UC_MODE_ARM);cpu.mem_map(base,(len(data)+4095)&~4095);cpu.mem_write(base,data)
cpu.mem_map(0x700000,0x40000)
CTX=0x700000;TOKEN=0x701000;STOP=0x73fff0;events=[];window=0;os_result=0
regs=(UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)
def u32(a):return struct.unpack('<I',bytes(cpu.mem_read(a,4)))[0]
def put(a,v):cpu.mem_write(a,struct.pack('<I',v))
def wide(a):
 out=[]
 for i in range(64):
  v=struct.unpack('<H',bytes(cpu.mem_read(a+i*2,2)))[0]
  if not v:return ''.join(out)
  out.append(chr(v))
 raise AssertionError('unterminated factory window name')
def hook(u,pc,size,_):
 a,b,c,d=(u.reg_read(r) for r in regs);sp=u.reg_read(UC_ARM_REG_SP)
 if pc==0x48b14:events.append(('find',a,wide(b)));result=window
 elif pc==0x48b54:
  events.append(('send',a,b,c,d,u32(sp),u32(sp+4)));result=os_result
 elif pc==0x42e40:events.append(('diagnostic-context',a));result=0x1234
 else:return
 u.reg_write(UC_ARM_REG_R0,result);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
cpu.hook_add(UC_HOOK_CODE,hook)
cases=[]
def check(label,ok):assert ok,(label,events);cases.append(label)
def call(pc,*args):
 for r,v in zip(regs,args):cpu.reg_write(r,v)
 cpu.reg_write(UC_ARM_REG_SP,0x73f000);cpu.reg_write(UC_ARM_REG_LR,STOP)
 cpu.emu_start(pc,STOP,count=100000)
 assert cpu.reg_read(UC_ARM_REG_PC)==STOP
 return cpu.reg_read(UC_ARM_REG_R0)
for pc,msg in ((0x41918,0x8006),(0x4197c,0x8007),(0x419cc,0x8008)):
 for window in (0,77):
  for os_result in (0,1,0xffffffff):
   events.clear();cpu.mem_write(CTX,bytes(0x158));put(CTX+0x2c,1);put(0x7463c,CTX)
   check('factory callback returns zero '+str((pc,window,os_result)),call(pc,TOKEN)==0)
   check('factory window and exact synchronous message '+str((pc,window,os_result)),events==[('find',0,'VoiceHandler'),('send',window,msg,0,0,0,0xffffffff)])
   check('factory suppression clear only 8006 '+str((pc,window,os_result)),u32(CTX+0x2c)==(0 if msg==0x8006 else 1))
events.clear();put(0x7463c,0);check('8006 permits absent global root',call(0x41918,TOKEN)==0 and len(events)==2)
for value in (0,1,0xffffffff):
 events.clear();put(TOKEN,0x12345678)
 check('diagnostic callback emits no lifecycle message '+str(value),call(0x48218,TOKEN,value)==0 and events==[('diagnostic-context',0x12345678)])
report={'passed':True,'caseCount':len(cases),'cases':cases,'originalSHA256':hashlib.sha256(path.read_bytes()).hexdigest(),
 'producerSHA256':hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
 'scope':'Original ARM callback instructions. Window lookup/send and dialogue-context lookup are fixtures; fourth callback executes the original empty diagnostic function. No native SDK or physical evidence.',
 'physicalHardwareTested':False,'speechEngineInitialized':False}
(HERE/'speech-stream-contract-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','caseCount','scope')},indent=2))
