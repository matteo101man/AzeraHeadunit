"""Read-only execution of original HGAMedia status routing, no app edits."""
from pathlib import Path
import sys,struct,json,hashlib
ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_ARM, UC_HOOK_CODE
from unicorn.arm_const import *
PATH=ROOT/'My Device/DiskA/application/AV/HGAMedia.exe'
p=pefile.PE(str(PATH)); image=p.get_memory_mapped_image(); base=p.OPTIONAL_HEADER.ImageBase
cases=[]
def run(entry,event,packet=None,owner=0x12345678,immediate=1):
 u=Uc(UC_ARCH_ARM,UC_MODE_ARM);u.mem_map(base,0x200000);u.mem_write(base,image)
 u.mem_map(0x700000,0x30000);obj=0x700000;copy=0x701000;buf=0x702000;stack=0x72fff0;end=0x71fff0
 u.mem_write(obj+8,struct.pack('<I',owner));u.mem_write(copy,struct.pack('<III',0,4,buf))
 u.mem_write(buf,packet or bytes([event&255,2,0x22,0]))
 # Runtime imports redirected to private fixture trampolines.
 targets={0xb940c:0x71f000,0xb9410:0x71f004,0xb95f8:0x71f008,0xb9618:0x71f00c,0xb941c:0x71f010,0xb9608:0x71f014}
 for a,t in targets.items():u.mem_write(a,struct.pack('<I',t))
 seen=[]
 def hook(cpu,a,size,data):
  if a==0x71f000:seen.append({'receive':True});r=event
  elif a==0x26188:seen.append({'immediateEvent':cpu.reg_read(UC_ARM_REG_R1)});r=immediate
  elif a==0x9623c:
   seen.append({'postTarget':cpu.reg_read(UC_ARM_REG_R0),'message':cpu.reg_read(UC_ARM_REG_R1),'wParam':cpu.reg_read(UC_ARM_REG_R2),'lParam':cpu.reg_read(UC_ARM_REG_R3)});r=1
  elif a==0x71f004:seen.append({'ringSlot':cpu.reg_read(UC_ARM_REG_R0)});r=buf
  elif a in (0x71f008,0x71f00c):seen.append({'decoder':'radio' if a==0x71f008 else 'sound','protocolPointer':cpu.reg_read(UC_ARM_REG_R0)});cpu.emu_stop();return
  elif a in (0x71f010,0x71f014):r=0
  elif a==0x965ac:r=0
  else:return
  cpu.reg_write(UC_ARM_REG_R0,r&0xffffffff);cpu.reg_write(UC_ARM_REG_PC,cpu.reg_read(UC_ARM_REG_LR))
 u.hook_add(UC_HOOK_CODE,hook);u.reg_write(UC_ARM_REG_SP,stack);u.reg_write(UC_ARM_REG_LR,end)
 u.reg_write(UC_ARM_REG_R0,obj);u.reg_write(UC_ARM_REG_R1,0);u.reg_write(UC_ARM_REG_R2,copy if entry==0x2731c else event)
 u.emu_start(entry,end,count=3000);return seen
for dev in (0x71,0x81,0xd0):
 for owner in (0x12345678,0x76543210):
  event=0x500|dev;seen=run(0x2731c,event,owner=owner)
  assert seen[-1]==dict(postTarget=owner,message=0xb003,wParam=0,lParam=event),seen
  cases.append(dict(name='Original receive queues device '+hex(dev)+' to stored HWND '+hex(owner),trace=seen,passed=True))
seen=run(0x2731c,0x581,immediate=0);assert not any('postTarget' in x for x in seen)
cases.append(dict(name='Consumed immediate event is not requeued',trace=seen,passed=True))
for dev in (0x71,0x81,0xd0):
 for state in (0,1):
  seen=run(0x2862c,0x500|dev,bytes([dev,2,0x22,state]))
  assert seen[0]==dict(ringSlot=5) and seen[-1]['decoder']==('sound' if dev==0xd0 else 'radio'),seen
  cases.append(dict(name='Original deferred decoder device '+hex(dev)+' payload '+str(state),trace=seen,passed=True))
report=dict(method='Original HGAMedia ARM instructions executed in Unicorn; only imported library/API endpoints are fixture hooks',originalSha256=hashlib.sha256(PATH.read_bytes()).hexdigest(),physicalDeviceTested=False,actualPopupRoutingProven=False,cases=cases)
(ROOT/'analysis/tests/oem-status-routing-validation.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
print(str(len(cases))+' original ARM routing cases passed')
