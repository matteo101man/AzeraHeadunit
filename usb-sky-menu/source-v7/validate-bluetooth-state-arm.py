"""Execute recovered Bluetooth status packet construction and Media cached getter.

No full machine, serial port or physical phone is used. Locks, memory utilities
and logging are fixtures; the snapshot, status packet construction, Media
packet parser and exported cached-state getter execute original ARM code.
"""
from pathlib import Path
import sys,struct,json,hashlib
ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import *
REGS=(UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)

class ARM:
 def __init__(self,name):
  self.path=next((ROOT/'analysis/emulator-tools/virtual-DiskA').rglob(name));self.pe=pefile.PE(str(self.path))
  self.u=Uc(UC_ARCH_ARM,UC_MODE_ARM);self.base=self.pe.OPTIONAL_HEADER.ImageBase
  data=self.pe.get_memory_mapped_image();self.u.mem_map(self.base,(len(data)+4095)&~4095);self.u.mem_write(self.base,data)
  self.u.mem_map(0x700000,0x100000);self.shims={};self.calls=[];self.u.hook_add(UC_HOOK_CODE,self.hook)
 def put(self,p,v):self.u.mem_write(p,struct.pack('<I',v))
 def byte(self,p,v):self.u.mem_write(p,bytes([v]))
 def hook(self,u,addr,size,user):
  if addr==0x7ffff0:u.emu_stop();return
  if addr not in self.shims:return
  args=[u.reg_read(r) for r in REGS];result=self.shims[addr](args)
  u.reg_write(UC_ARM_REG_R0,0 if result is None else result);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
 def call(self,address,*args):
  self.u.reg_write(UC_ARM_REG_SP,0x7efff0);self.u.reg_write(UC_ARM_REG_LR,0x7ffff0)
  for r,v in zip(REGS,args):self.u.reg_write(r,v)
  try:self.u.emu_start(address,0,count=30000)
  except Exception:
   print('ARM failure PC',hex(self.u.reg_read(UC_ARM_REG_PC)));raise
  assert self.u.reg_read(UC_ARM_REG_PC)==0x7ffff0,'instruction bound reached'


cases=[]
for streaming in [0,1]:
 bt=ARM('btNeoP.exe');state,packet=0x720000,0x710000
 bt.put(state+0x2ccc,0x730000);bt.byte(0x732411,255)
 bt.byte(state+0xd14,1);bt.byte(state+0xd17,streaming)
 bt.shims[0x5c640]=lambda a:bt.u.mem_write(a[0],bytes([a[1]&255])*a[2])
 bt.shims[0x5c810]=lambda a:bt.u.mem_write(a[0],bytes(bt.u.mem_read(a[1],a[2])))
 bt.shims[0x5c830]=lambda a:0
 # Snapshot lock wrappers only; original selector FF and packet builder run.
 for address in [0x5c32c,0x5c33c]:bt.shims[address]=lambda a:None
 # Builder's fifth argument is caller-stack flag; ordinary status variant.
 bt.put(0x7efff0,1)
 bt.call(0x6cd80,state,packet,0,0)
 payload=bytes(bt.u.mem_read(packet,7));assert payload[:3]==bytes([0xc9,5,7]),payload.hex()
 assert payload[3]==(1 if streaming else 2),payload.hex()
 media=ARM('LibTMU.dll');media.u.mem_write(0x710000,payload)
 media.put(0x10a0dc,0x7f0000);media.shims[0x7f0000]=lambda a:None
 media.shims[0x108868]=lambda a:None
 media.call(0x1011a4,0x710000)
 media.call(0x101400)
 cached=media.u.reg_read(UC_ARM_REG_R0);assert cached==payload[3],cached
 cases.append({'streamingFixture':streaming,'originalPacket':payload.hex(),'originalMediaGetter':cached,'passed':True})
report={'physicalPhoneTested':False,'scope':'Original ARM packet/snapshot/parser/getter with controlled owner state; no serial or pairing.','cases':cases}
(ROOT/'usb-sky-menu/v7-bluetooth-state-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
