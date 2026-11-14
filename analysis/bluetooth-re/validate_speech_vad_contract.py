"""Factory VAD table ARM signatures and storage callback sequencing."""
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
CTX=0x700000;OUT=0x701000;TEXT=0x702000;STOP=0x73fff0
events=[];helper=opened=written=window=0
regs=(UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)
def u32(a):return struct.unpack('<I',bytes(cpu.mem_read(a,4)))[0]
def put(a,v):cpu.mem_write(a,struct.pack('<I',v))
def string(a):
 b=bytes(cpu.mem_read(a,256));return b.split(b'\0')[0].decode('ascii')
def hook(u,pc,size,_):
 a,b,c,d=(u.reg_read(r) for r in regs);sp=u.reg_read(UC_ARM_REG_SP)
 if pc==0x42e40:result=0
 elif pc==0x42f64:events.append(('load',a,b,c));put(b,0x1234);put(c,17);result=helper
 elif pc==0x49328:events.append(('open',a,string(b)));result=opened
 elif pc==0x495ac:events.append(('write',a,b,c,d));result=written
 elif pc==0x4959c:events.append(('flush',a));result=0
 elif pc==0x49308:events.append(('close',a));result=0
 elif pc==0x48b14:result=window
 elif pc==0x48b54:events.append(('send',a,b,c,d,u32(sp),u32(sp+4)));result=0
 else:return
 u.reg_write(UC_ARM_REG_R0,result);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
cpu.hook_add(UC_HOOK_CODE,hook)
def call(pc,*args):
 for r,v in zip(regs,args[:4]):cpu.reg_write(r,v)
 sp=0x73f000
 for i,v in enumerate(args[4:]):put(sp+i*4,v)
 cpu.reg_write(UC_ARM_REG_SP,sp);cpu.reg_write(UC_ARM_REG_LR,STOP);cpu.emu_start(pc,STOP,count=100000)
 assert cpu.reg_read(UC_ARM_REG_PC)==STOP,hex(cpu.reg_read(UC_ARM_REG_PC))
 return cpu.reg_read(UC_ARM_REG_R0)
cases=[]
def check(label,ok):assert ok,(label,events);cases.append(label)
cpu.mem_write(CTX,struct.pack('<4I',55,66,TEXT,77));cpu.mem_write(TEXT,b'12, 34-56\0')
for helper in (0,1,0xffffffff):
 events.clear();put(OUT+8,0xdeadbeef)
 check('original load ABI and valid flag '+str(helper),call(0x47cf4,CTX,OUT,OUT+4,OUT+8)==0 and events==[('load',77,OUT,OUT+4)] and u32(OUT+8)==(helper==0))
# Resolve the release import target from its direct ARM branch rather than guess.
ins=u32(0x47d90);assert ins&0x0f000000==0x0b000000
imm=ins&0xffffff;imm=imm-(1<<24) if imm&(1<<23) else imm
free_target=(0x47d90+8+imm*4)&0xffffffff
def free_hook(u,pc,size,_):
 if pc==free_target:
  events.append(('free',u.reg_read(UC_ARM_REG_R0)));u.reg_write(UC_ARM_REG_R0,0);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
cpu.hook_add(UC_HOOK_CODE,free_hook)
for p in (0,0x1234):
 events.clear();check('original release pointer '+str(p),call(0x47d70,CTX,p)==0 and events==[('free',p)])
for reset in (0,1,2):
 for opened in (0,88):
  for written in (0,4):
   events.clear();check('original save always returns zero '+str((reset,opened,written)),call(0x47da0,CTX,9,reset,TEXT,4)==0)
   check('original save append/reset and flush/close '+str((reset,opened,written)),events==[('open',TEXT,'wbc' if reset else 'abc')]+([('write',TEXT,1,4,88),('flush',88),('close',88)] if opened else []))
events.clear();check('original empty save skips storage',call(0x47da0,CTX,9,1,TEXT,0)==0 and not events)
for window in (0,99):
 events.clear();check('original number callback passes caller string '+str(window),call(0x481a8,CTX,TEXT)==0 and events==[('send',window,0x8010,4,TEXT,0,0xffffffff)])
report={'passed':True,'caseCount':len(cases),'cases':cases,'originalSHA256':hashlib.sha256(path.read_bytes()).hexdigest(),
 'producerSHA256':hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
 'scope':'Original VAD callbacks executed as ARM instructions, with fixture file/heap/window and tag-load helper boundaries. No live SDK, real file writes or physical evidence.',
 'physicalHardwareTested':False,'speechEngineInitialized':False}
(HERE/'speech-vad-contract-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','caseCount','scope')},indent=2))
