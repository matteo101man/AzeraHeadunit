"""Execute packaged helper ARM instructions with deterministic CE API fixtures.
No physical WLAN or USB claim: tests verify queries, bounds and failure reporting.
"""
from pathlib import Path
import sys,struct,json,hashlib
ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import *
EXE=ROOT/'usb-sky-menu/AzeraSkyMenu-v5/AzeraWifiCheck.exe'
REGS=(UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)
class Run:
 def __init__(self,case):
  self.case=case;self.err=0;self.output=bytearray();self.dialog=[];self.calls=[];self.keys={};self.created=[];self.io=[];self.exit=None
  self.pe=pefile.PE(str(EXE));self.u=Uc(UC_ARCH_ARM,UC_MODE_ARM);self.base=self.pe.OPTIONAL_HEADER.ImageBase
  data=self.pe.get_memory_mapped_image();self.u.mem_map(self.base,(len(data)+4095)&~4095);self.u.mem_write(self.base,data)
  self.u.mem_map(0x700000,0x200000);self.shims={};self.u.hook_add(UC_HOOK_CODE,self.hook)
  for i,imp in enumerate(self.pe.DIRECTORY_ENTRY_IMPORT[0].imports):
   addr=0x800000+i*16;self.put(imp.address,addr);self.shims[addr]=imp.name.decode()
  for i,name in enumerate(['RegOpenKeyExW','RegEnumValueW','RegEnumKeyExW','RegCloseKey']):self.shims[0x810000+i*16]=name
 def put(self,p,n):self.u.mem_write(p,struct.pack('<I',n&0xffffffff))
 def val(self,p):return struct.unpack('<I',bytes(self.u.mem_read(p,4)))[0]
 def wide(self,p):
  out=[]
  for i in range(1024):
   c=struct.unpack('<H',bytes(self.u.mem_read(p+2*i,2)))[0]
   if not c:return ''.join(out)
   out.append(chr(c))
  raise AssertionError('unterminated wide string')
 def wput(self,p,s):self.u.mem_write(p,(s+'\0').encode('utf-16le'))
 def hook(self,u,addr,size,_):
  if addr not in self.shims:return
  args=[u.reg_read(r) for r in REGS]+[self.val(u.reg_read(UC_ARM_REG_SP)+4*i) for i in range(6)]
  name=self.shims[addr];r=self.api(name,args);u.reg_write(UC_ARM_REG_R0,r&0xffffffff);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
 def api(self,name,a):
  if name=='GetLastError':return self.err
  if name=='GetFileAttributesW':return 0xffffffff if self.case=='no_usb' else 16
  if name=='CreateDirectoryW':
   p=self.wide(a[0]);self.created.append(p)
   if self.case=='folder_fail' and 'Run' in p:self.err=5;return 0
   if p.endswith('Run00000001') and self.case=='existing':self.err=183;return 0
   return 1
  if name=='CreateFileW':
   p=self.wide(a[0]);self.calls.append((p,a[4]))
   if p=='UIO1:':
    if self.case=='no_ndis':self.err=2;return 0xffffffff
    return 20
   assert a[4]==1,'report must use CREATE_NEW'
   if self.case=='file_fail':self.err=5;return 0xffffffff
   return 10
  if name=='WriteFile':
   n=a[2]-(2 if self.case=='short_write' else 0);self.output.extend(self.u.mem_read(a[1],max(0,n)));self.put(a[3],max(0,n));return 1
  if name=='FlushFileBuffers':return 0 if self.case=='flush_fail' else 1
  if name=='CloseHandle':return 1
  if name=='Sleep':assert a[0]==7000;self.calls.append(('Sleep',a[0]));return 0
  if name=='GetModuleHandleW':return 1
  if name=='GetProcAddressW':
   wanted=self.wide(a[1]);return next((p for p,n in self.shims.items() if n==wanted),0)
  if name=='MessageBoxW':self.dialog.append((self.wide(a[1]),self.wide(a[2])));return 1
  if name=='ExitThread':self.exit=a[0];self.u.emu_stop();return 0
  if name=='RegOpenKeyExW':
   p=self.wide(a[1]);k=100+len(self.keys);self.keys[k]=p;self.put(a[4],k);return 0
  if name=='RegCloseKey':return 0
  if name=='RegEnumKeyExW':
   p=self.keys[a[0]];children={'Comm':['WLAN1'],'Comm\\WLAN1':['Parms','Profiles'],'Drivers\\Active':['36']}.get(p,[])
   if a[1]>=len(children):return 259
   s=children[a[1]];self.wput(a[2],s);self.put(a[3],len(s));return 0
  if name=='RegEnumValueW':
   entries=[('Dll','wifi.dll'),('Password','SECRET-CREDENTIAL'),('SSID','SECRET-PROFILE'),('Name','UIO1:')]
   if a[1]>=len(entries):return 259
   n,v=entries[a[1]];self.wput(a[2],n);self.put(a[3],len(n));self.put(a[5],1);data=(v+'\0').encode('utf-16le');self.u.mem_write(a[6],data);self.put(a[7],len(data));return 0
  if name=='DeviceIoControl':
   self.io.append(a[1]);assert a[1] in (0x120804,0x12080c,0x120814),'unexpected mutation IOCTL'
   if a[1]==0x120814:
    assert self.case not in ['wired','zero','malformed','binding_error']
    assert a[3]==12 and a[4]==0 and a[5]==0
    assert self.val(a[2])==0x0d01011a and self.wide(self.val(a[2]+4))=='WLAN1' and self.val(a[2]+8)==0
    if self.case=='scan_rejected':self.err=50;return 0
    return 1
   assert a[2]==a[4] and a[5]==32768,'CE driver requires shared input/output buffer'
   assert a[3]==(20 if a[1]==0x12080c else 12),'verified CE structure size'
   if a[1]==0x12080c:
    index=self.val(a[2])
    if index or self.case=='zero':self.err=259;return 0
    if self.case=='binding_error':self.err=5;return 0
    payload='WLAN1\0'.encode('utf-16le');head=struct.pack('<IIIII',0,20,len(payload),20,0)
    if self.case=='malformed':head=struct.pack('<IIIII',0,0xfffffff0,30,20,0)
    self.u.mem_write(a[4],head+payload);self.put(a[6],20+len(payload));return 1
   oid=self.val(a[2]);payload=None
   if oid==0x10202:payload=struct.pack('<I',0 if self.case=='wired' else 1)
   if oid==0x0d010203 and self.case!='wired':payload=struct.pack('<II',1,3)
   if oid==0x0d010102:payload=struct.pack('<I',4)+b'Test'+b'\0'*28
   if oid==0x0d010206:payload=struct.pack('<i',-48)
   if oid==0x0d010217:
    record=bytearray(104);struct.pack_into('<I',record,0,104);struct.pack_into('<I',record,12,4);record[16:20]=b'Cafe';struct.pack_into('<i',record,52,-66)
    payload=struct.pack('<I',1)+record
    if self.case=='bad_cache':payload=struct.pack('<II',1,0xffffffff)+b'\0'*100
   if payload is None:self.err=50;return 0
   self.u.mem_write(a[4]+8,payload);self.put(a[6],8+len(payload));return 1
  raise AssertionError(name)
 def run(self):
  self.u.reg_write(UC_ARM_REG_SP,0x7fff00);self.u.reg_write(UC_ARM_REG_LR,0x820000)
  self.u.emu_start(self.base+self.pe.OPTIONAL_HEADER.AddressOfEntryPoint,0,count=3000000)
  assert self.exit is not None,'instruction limit reached'
  return self
cases=[]
for name in ['no_usb','folder_fail','file_fail','existing','no_ndis','zero','wired','wlan','scan_rejected','malformed','binding_error','bad_cache','short_write','flush_fail']:
 r=Run(name).run();report=bytes(r.output).decode('utf-16le',errors='replace')
 if name in ['no_usb','folder_fail','file_fail','short_write','flush_fail']:assert r.exit==1,(name,r.dialog)
 else:assert r.exit==0,(name,r.dialog)
 if r.output:assert r.output[:2]==b'\xff\xfe';assert 'SECRET' not in report
 if name=='existing':assert r.calls[0][0].endswith('Run00000002\\report.txt')
 if name=='wlan':assert 'SSID=Test' in report and 'SSID=Cafe RSSI=-66' in report
 if name=='malformed':assert 'Malformed binding' in report
 if name=='bad_cache':assert 'Invalid cached network record' in report
 if name=='wired':assert 'confirmed WLAN adapters=0' in report
 if name=='binding_error':assert 'incomplete error=5' in report
 if name=='wlan':assert 'Registry Drivers\\Active\\36' in report and 'Profiles' not in report
 if name=='wlan':assert 'Scan request accepted' in report and ('Sleep',7000) in r.calls and r.io.count(0x120814)==1
 if name=='scan_rejected':assert 'Scan request rejected' in report and ('Sleep',7000) not in r.calls
 cases.append(dict(case=name,passed=True,exit=r.exit,ioctls=[hex(x) for x in r.io],dialogs=r.dialog))
# Execute the supplied original CE driver's variable-size OID query routine,
# with lock/NDIS completion fixtures, to check its output-length/data-offset ABI.
driver=ROOT/'analysis/firmware/os-extracted/fs/Windows/ndisuio.dll'
dp=pefile.PE(str(driver));u=Uc(UC_ARCH_ARM,UC_MODE_ARM);base=dp.OPTIONAL_HEADER.ImageBase
image=dp.get_memory_mapped_image();u.mem_map(base,(len(image)+4095)&~4095);u.mem_write(base,image)
u.mem_map(0x700000,0x200000);requests=[]
def original_hook(u,addr,size,_):
 if addr==0x820000:u.emu_stop();return
 if addr in [base+0x4d64,base+0x4d54,base+0x4d74,base+0x4db4]:r=0
 elif addr==base+0x37c8:
  a=[u.reg_read(x) for x in REGS];sp=u.reg_read(UC_ARM_REG_SP);n,ret=struct.unpack('<II',bytes(u.mem_read(sp,8)))
  assert a[1]==0 and a[2]==0x0d010217 and a[3]==0x710008 and n==32760
  requests.append(dict(oid=hex(a[2]),dataOffset=8,dataCapacity=n));u.mem_write(a[3],struct.pack('<I',0));u.mem_write(ret,struct.pack('<I',4));r=0
 else:return
 u.reg_write(UC_ARM_REG_R0,r);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
u.hook_add(UC_HOOK_CODE,original_hook);u.mem_write(0x720008,struct.pack('<I',4));u.mem_write(0x710000,struct.pack('<II',0x0d010217,0))
u.reg_write(UC_ARM_REG_SP,0x7fff00);u.reg_write(UC_ARM_REG_LR,0x820000)
for r,v in zip(REGS,[0x720000,0x710000,32768,0x730000]):u.reg_write(r,v)
u.emu_start(base+0x3d38,0,count=30000)
assert u.reg_read(UC_ARM_REG_PC)==0x820000 and struct.unpack('<I',bytes(u.mem_read(0x730000,4)))[0]==12
result=dict(method=__doc__,physicalHardwareTested=False,sha256=hashlib.sha256(EXE.read_bytes()).hexdigest(),cases=cases,originalDriverQueryABI=dict(sha256=hashlib.sha256(driver.read_bytes()).hexdigest(),routine=hex(base+0x3d38),requests=requests,passed=True))
(ROOT/'usb-sky-menu/v5-wifi-arm-validation.json').write_text(json.dumps(result,indent=2)+'\n')
print(json.dumps(result,indent=2))
