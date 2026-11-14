"""Execute original Touch_Calib save routine with in-memory CE API fixtures.
No real registry, touch API, filesystem or headunit writes are performed.
"""
from pathlib import Path
import sys, struct, json, hashlib
ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_ARM, UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
PATH=ROOT/'analysis/firmware/os-extracted/fs/Windows/Touch_Calib.exe'
ORIGINAL=(ROOT/'My Device/DiskA3/System/calib.cgf').read_bytes()
CGF=r'\DISKA3\System\calib.cgf';BAK=r'\DISKA3\System\calib.bak'
ORD={x['ordinal']:x['name'] for x in json.loads((ROOT/'analysis/firmware/coredll-exports.json').read_text())}
REGS=(UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)
class Fixture:
 def __init__(self,calibrate_return):
  self.pe=pefile.PE(str(PATH));self.u=Uc(UC_ARCH_ARM,UC_MODE_ARM)
  data=self.pe.get_memory_mapped_image();base=self.pe.OPTIONAL_HEADER.ImageBase
  self.u.mem_map(base,(len(data)+4095)&~4095);self.u.mem_write(base,data)
  self.u.mem_map(0x500000,0x10000);self.u.mem_map(0x700000,0x100000)
  self.shims={};address=0x500000
  for dll in self.pe.DIRECTORY_ENTRY_IMPORT:
   for i in dll.imports:
    self.shims[address]=i.name.decode() if i.name else ORD[i.ordinal]
    self.put(i.address,address);address+=4
  self.result=calibrate_return;self.files={CGF:ORIGINAL};self.handles={};self.operations=[];self.allocate=0x710000
  self.u.hook_add(UC_HOOK_CODE,self.hook,begin=0x500000,end=0x50ffff)
 def put(self,p,v):self.u.mem_write(p,struct.pack('<I',v))
 def wide(self,p):
  out=b''
  while p:
   a=bytes(self.u.mem_read(p,2));p+=2
   if a==b'\0\0':break
   out+=a
  return out.decode('utf-16le')
 def hook(self,u,address,size,user):
  if address==0x50fff0:u.emu_stop();return
  name=self.shims[address];args=[u.reg_read(r) for r in REGS]+list(struct.unpack('<3I',bytes(u.mem_read(u.reg_read(UC_ARM_REG_SP),12))))
  ret=1
  if name=='malloc':ret=self.allocate;self.allocate+=(args[0]+15)&~15
  elif name=='free':ret=0
  elif name=='TouchCalibrate':self.operations.append({'op':name,'return':self.result});ret=self.result
  elif name=='RegOpenKeyExW':
   assert self.wide(args[1])==r'HARDWARE\DEVICEMAP\TOUCH';self.put(args[4],0x99);ret=0
  elif name=='RegQueryValueExW':
   assert self.wide(args[1])=='CalibrationData';data=ORIGINAL[4:]
   supplied=struct.unpack('<I',bytes(u.mem_read(args[5],4)))[0];self.put(args[5],len(data))
   if supplied<len(data):ret=234
   else:u.mem_write(args[4],data);ret=0
   self.operations.append({'op':name,'value':'unchanged fixture CalibrationData','return':ret})
  elif name=='RegCloseKey':ret=0
  elif name=='CreateFileW':
   path=self.wide(args[0]);assert path in (CGF,BAK)
   if args[4]==2:self.files[path]=b''
   if path not in self.files:ret=0xffffffff
   else:ret=0x100+len(self.handles);self.handles[ret]=[path,0]
  elif name=='GetFileSize':ret=len(self.files[self.handles[args[0]][0]])
  elif name=='ReadFile':
   h=self.handles[args[0]];data=self.files[h[0]][h[1]:h[1]+args[2]];h[1]+=len(data)
   u.mem_write(args[1],data);self.put(args[3],len(data))
  elif name=='WriteFile':
   h=self.handles[args[0]];data=bytes(u.mem_read(args[1],args[2]));self.files[h[0]]+=data;h[1]+=len(data);self.put(args[3],len(data))
   self.operations.append({'op':name,'path':h[0],'bytes':len(data)})
  elif name=='DeleteFileW':
   path=self.wide(args[0]);assert path==BAK
   self.operations.append({'op':name,'path':path});self.files.pop(path,None)
  elif name in ('CloseHandle','CreateDirectoryW','NKDbgPrintfW'):pass
  elif name=='GetLastError':ret=0
  else:raise AssertionError(name)
  u.reg_write(UC_ARM_REG_R0,ret);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
 def run(self):
  self.u.reg_write(UC_ARM_REG_SP,0x7ffff0);self.u.reg_write(UC_ARM_REG_LR,0x50fff0)
  self.u.emu_start(0x115f0,0,count=100000)
  assert self.u.reg_read(UC_ARM_REG_PC)==0x50fff0
  return self.u.reg_read(UC_ARM_REG_R0)
cases=[]
for return_value in (0,1):
 f=Fixture(return_value);assert f.run()==1
 assert f.files[CGF]==ORIGINAL
 assert any(x['op']=='WriteFile' and x['path']==CGF for x in f.operations)
 cases.append({'TouchCalibrateReturn':return_value,'saveRoutineReturn':1,'unchangedRegistryStillSaved':True,'operations':f.operations,'passed':True})
report={'method':__doc__.strip(),'sha256':hashlib.sha256(PATH.read_bytes()).hexdigest(),'physicalHeadunitTested':False,'cases':cases}
(ROOT/'analysis/tests/touch-calibration-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
