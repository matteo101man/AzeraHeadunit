"""Run recovered ARM Bluetooth dispatch/connection gates with state fixtures.

No full machine, serial port or physical phone is used. Locks, descriptor-copy,
logging and final module command submission are fixtures; request dispatch,
cached-state getters and transport connection gates execute original ARM code.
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
  self.path=next((ROOT/'My Device').rglob(name));self.pe=pefile.PE(str(self.path))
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
  self.u.emu_start(address,0,count=30000)
  assert self.u.reg_read(UC_ARM_REG_PC)==0x7ffff0,'instruction bound reached'

cases=[]
for direction,key in [(0,4),(1,8)]:
 packet=bytes([0xc9,2,0x52,direction])
 handler=ARM('HGaPcomH.exe');handler.u.mem_write(0x710000,packet);handler.u.mem_write(0x710100,struct.pack('<III',0,4,0x710000))
 def forward(a):
  handler.calls.append({'packet':bytes(handler.u.mem_read(a[1],a[2])).hex(),'destination':a[3]})
 handler.shims[0x120f4]=forward;handler.shims[0x175c8]=lambda a:None
 handler.call(0x126ec,0x720000,0x710100)
 assert handler.calls==[{'packet':packet.hex(),'destination':0}],handler.calls
 cases.append({'name':'original PComh COPYDATA routing '+str(direction),'packet':packet.hex(),'passed':True})
 for connected,streaming in [(0,0),(1,0),(0,1),(1,1)]:
  bt=ARM('btNeoP.exe');owner,state,secondary,command,lock=0x720000,0x728000,0x730000,0x738000,0x73a000
  bt.put(0xb5af8,owner);bt.put(owner+0x10,state);bt.put(state+0x2ccc,secondary);bt.put(state+0x2cbc,command);bt.put(command,0x73c000);bt.put(state+0x2ce0,lock)
  bt.byte(state+0xd14,connected);bt.byte(state+0xd17,streaming);bt.byte(state+0x2f94,1)
  bt.u.mem_write(0x710000,packet)
  for address in [0x5c32c,0x5c33c,0x5c72c,0x5f4c4,0x89a98]:bt.shims[address]=lambda a:None
  bt.shims[0x5c640]=lambda a:bt.u.mem_write(a[0],bytes([a[1]&255])*a[2])
  # Fixture supplies an existing paired-device descriptor with AVRCP support.
  def descriptor(a):bt.u.mem_write(a[2],b'\0'*0x5c);bt.byte(a[2]+0x41,1);bt.byte(a[2]+0x43,1)
  bt.shims[0x65480]=descriptor
  bt.shims[0x82480]=lambda a:0
  def submit(a):
   stack=bt.u.reg_read(UC_ARM_REG_SP);values=struct.unpack('<II',bytes(bt.u.mem_read(stack,8)))
   bt.calls.append({'command':a[2],'key':values[0],'pressed':values[1]});return 1
  bt.shims[0x88b04]=submit
  bt.call(0x7c68c,0x52,0x710000)
  expected=[{'command':0x33,'key':key,'pressed':1},{'command':0x33,'key':key,'pressed':0}] if connected and streaming else []
  assert bt.calls==expected,(connected,streaming,bt.calls)
  cases.append({'name':'original btNeo dispatcher '+str(direction),'connectedFixture':bool(connected),'streamingFixture':bool(streaming),'moduleRequests':bt.calls,'passed':True})
report={'physicalPhoneTested':False,'method':__doc__.strip(),'cases':cases,'binaryHashes':{name:hashlib.sha256(next((ROOT/'My Device').rglob(name)).read_bytes()).hexdigest() for name in ['btNeoP.exe','HGaPcomH.exe']}}
(ROOT/'usb-sky-menu/v4-bluetooth-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
print(json.dumps(report,indent=2))
