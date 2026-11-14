"""Execute retained SDK file-size helper behind the observed root error."""
from pathlib import Path
import hashlib,json,struct,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1];sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import *
path=ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/speechpak_hyundai_api.dll'
pe=pefile.PE(str(path));data=pe.get_memory_mapped_image();base=pe.OPTIONAL_HEADER.ImageBase
cpu=Uc(UC_ARCH_ARM,UC_MODE_ARM);cpu.mem_map(base,(len(data)+4095)&~4095);cpu.mem_write(base,data);cpu.mem_map(0x700000,0x40000)
CTX=0x700000;PATH=0x701000;OUT=0x702000;STOP=0x73fff0;events=[];opened=seek=size=0
regs=(UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)
def put(a,v):cpu.mem_write(a,struct.pack('<I',v&0xffffffff))
def string(a):return bytes(cpu.mem_read(a,256)).split(b'\0')[0].decode()
def hook(u,pc,n,_):
 a,b,c,d=(u.reg_read(r) for r in regs)
 if pc==0x1005b118:events.append(('open',string(a),string(b)));result=opened
 elif pc==0x1005b108:events.append(('seek',a,b,c));result=seek
 elif pc==0x1005b0f8:events.append(('tell',a));result=size
 elif pc==0x1005b0e8:events.append(('close',a));result=0
 else:return
 u.reg_write(UC_ARM_REG_R0,result&0xffffffff);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
cpu.hook_add(UC_HOOK_CODE,hook)
cpu.mem_write(PATH,b'/DiskA/model.dat\0');put(CTX+8,PATH)
cases=[]
for opened,seek,size in ((0,0,0),(88,1,0),(88,0,-1),(88,0,0),(88,0,758344)):
 events.clear();put(OUT,0xdeadbeef);cpu.reg_write(UC_ARM_REG_R0,CTX);cpu.reg_write(UC_ARM_REG_R1,OUT)
 cpu.reg_write(UC_ARM_REG_SP,0x73f000);cpu.reg_write(UC_ARM_REG_LR,STOP);cpu.emu_start(0x100211d8,STOP,count=10000)
 assert cpu.reg_read(UC_ARM_REG_PC)==STOP
 result=cpu.reg_read(UC_ARM_REG_R0);expected=0x87602004 if not opened else 0x87600104 if seek else 0x87602001 if size==-1 else 0
 assert result==expected,(events,hex(result))
 assert events[0]==('open','/DiskA/model.dat','rb')
 assert (events[-1]==('close',88))==bool(opened)
 assert struct.unpack('<I',bytes(cpu.mem_read(OUT,4)))[0]==(size if not expected else 0xdeadbeef)
 cases.append({'opened':bool(opened),'seekFailed':bool(seek),'tell':size,'error':hex(result)})
report={'passed':True,'caseCount':len(cases),'cases':cases,'originalSHA256':hashlib.sha256(path.read_bytes()).hexdigest(),
 'producerSHA256':hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
 'scope':'Original SDK ARM file-size helper: fopen failure yields observed 0x87602004; seek/tell failures yield 0x87600104/0x87602001; successful size returned. Fixture file APIs only, no root creation or physical proof.'}
(HERE/'speech-file-contract-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','caseCount','scope')},indent=2))
