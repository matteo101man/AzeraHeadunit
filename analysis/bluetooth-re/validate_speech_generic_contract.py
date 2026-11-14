"""Original generic prompt ARM callback ordering, tuple ABI and flags."""
from pathlib import Path
import hashlib,json,struct,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import *
path=ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/HGAVoiceHandler.exe'
pe=pefile.PE(str(path));data=pe.get_memory_mapped_image();base=pe.OPTIONAL_HEADER.ImageBase
cpu=Uc(UC_ARCH_ARM,UC_MODE_ARM);cpu.mem_map(base,(len(data)+4095)&~4095);cpu.mem_write(base,data);cpu.mem_map(0x700000,0x40000)
CTX=0x700000;PROMPT=0x701000;SLOTS=0x702000;DIALOG=0x703000;STOP=0x73fff0;events=[]
regs=(UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)
def u32(a):return struct.unpack('<I',bytes(cpu.mem_read(a,4)))[0]
def put(a,v):cpu.mem_write(a,struct.pack('<I',v))
def string(a):return bytes(cpu.mem_read(a,512)).split(b'\0')[0].decode()
def hook(u,pc,size,_):
 a,b,c,d=(u.reg_read(r) for r in regs);sp=u.reg_read(UC_ARM_REG_SP)
 if pc==0x42e40:result=DIALOG
 elif pc==0x414c0:events.append(('policy',a,b,c));result=0
 elif pc==0x494ec:result=(string(a)>string(b))-(string(a)<string(b))
 elif pc==0x49908:
  x=string(a)[:c];y=string(b)[:c];result=(x>y)-(x<y)
 elif pc==0x48b14:result=77
 elif pc==0x48b54:
  events.append(('send',a,b,c,struct.unpack('<4I',bytes(cpu.mem_read(d,16))),u32(sp),u32(sp+4)));result=0
 else:return
 u.reg_write(UC_ARM_REG_R0,result&0xffffffff);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
cpu.hook_add(UC_HOOK_CODE,hook)
def call(pc,count):
 for r,v in zip(regs,(CTX,PROMPT,SLOTS,count)):cpu.reg_write(r,v)
 cpu.reg_write(UC_ARM_REG_SP,0x73f000);cpu.reg_write(UC_ARM_REG_LR,STOP);cpu.emu_start(pc,STOP,count=100000)
 assert cpu.reg_read(UC_ARM_REG_PC)==STOP;return cpu.reg_read(UC_ARM_REG_R0)
cases=[];observations=[]
cpu.mem_write(SLOTS,struct.pack('<10I',*([PROMPT]*10)));cpu.mem_write(DIALOG,b'DialogTraining\0')
prompts=['<beep>','<beep_expert>','<PRMPT_BEEP_ACK>','<PRMPT_BEEP_ACK_expert>','<press_PTI(d.name)>','<press_PTI(d.name_suffix)>','<ordinary>','<beep>suffix']
for begin in (True,False):
 for prompt in prompts:
  for count in (0,1,10):
   for muted in (0,1):
    events.clear();cpu.mem_write(CTX,bytes(0x158));put(CTX,55);put(0x7463c,CTX);put(CTX+0x28,muted);put(CTX+0x2c,1);put(CTX+0x30,1)
    cpu.mem_write(PROMPT,prompt.encode()+b'\0')
    label=str((begin,prompt,count,muted));assert call(0x41700 if begin else 0x418b0,count)==0
    tuple=(CTX,PROMPT,SLOTS,count)
    expected=([('send',77,0x8010,2,tuple,0,0xffffffff)] if begin and count else [])
    expected+=([('policy',CTX,DIALOG,PROMPT)] if begin else [])
    expected+=[('send',77,0x8009 if begin else 0x800a,0,tuple,0,0xffffffff)]
    assert events==expected,(label,events)
    pti=int(prompt.startswith('<press_PTI(d.name')) if begin else 1
    suppressed=int(not(begin and not muted and prompt in prompts[:4]))
    assert u32(CTX+0x30)==pti and u32(CTX+0x2c)==suppressed,label
    cases.append(label);observations.append({'begin':begin,'prompt':prompt,'count':count,'muted':muted,'pressPTI':pti,'suppressed':suppressed})
report={'passed':True,'caseCount':len(cases),'observations':observations,'originalSHA256':hashlib.sha256(path.read_bytes()).hexdigest(),
 'producerSHA256':hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
 'scope':'Original ARM generic begin/end tuple, notification ordering and PTI/beep flags. Dialogue policy, string helpers and OS sends are fixture boundaries. No live SDK or physical evidence.',
 'physicalHardwareTested':False,'speechEngineInitialized':False}
(HERE/'speech-generic-contract-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','caseCount','scope')},indent=2))
