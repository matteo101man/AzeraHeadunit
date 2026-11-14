"""Run recovered original HcdSelectConfiguration on measured phone descriptors.
Only registry APIs are simulated; no original code runs on the car or host OS.
"""
from pathlib import Path
import struct,json,hashlib,sys
sys.path.insert(0,str(Path(__file__).resolve().parents[2]/'analysis/collector-tools'))
import pefile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import *
ROOT=Path(__file__).resolve().parents[2]
ROM=ROOT/'analysis/firmware/os-extracted/fs/Windows/usbd.dll'
DESCRIPTORS=ROOT/'iphone-usb/evidence/car-after-setup-fix/AzeraIPhone-report.bin'
REGS=[UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3]
def run(value):
 p=pefile.PE(str(ROM));base=p.OPTIONAL_HEADER.ImageBase;u=Uc(UC_ARCH_ARM,UC_MODE_ARM)
 data=p.get_memory_mapped_image();u.mem_map(base,(len(data)+4095)&~4095);u.mem_write(base,data)
 u.mem_map(0x500000,0x10000);u.mem_map(0x700000,0x200000)
 core=pefile.PE(str(ROOT/'analysis/firmware/os-extracted/fs/Windows/coredll.dll'))
 ords={e.ordinal:e.name.decode() for e in core.DIRECTORY_ENTRY_EXPORT.symbols if e.name};shims={}
 def put(a,v):u.mem_write(a,struct.pack('<I',v))
 for d in p.DIRECTORY_ENTRY_IMPORT:
  for i in d.imports:
   a=0x500000+4*len(shims);shims[a]=i.name.decode() if i.name else ords[i.ordinal];put(i.address,a)
 raw=DESCRIPTORS.read_bytes();device=0x710000;configs=0x720000;output=0x730000
 u.mem_write(device,struct.pack('<I',32)+raw[88:106]+b'\0\0'+struct.pack('<II',configs,0))
 for index in range(4):
  desc=raw[336+index*4096:336+index*4096+9];u.mem_write(configs+index*32,struct.pack('<I',32)+desc+b'\0'*19)
 def wide(a):
  b=bytearray()
  while a:
   c=bytes(u.mem_read(a,2));a+=2
   if c==b'\0\0':break
   b.extend(c)
  return b.decode('utf-16le')
 queried=[];opened=[]
 expected='Drivers\\USB\\LoadClients\\1452_4776\\Default\\Default'
 def hook(u,a,size,ctx):
  if a==0x50fff0:u.emu_stop();return
  n=shims[a];v=[u.reg_read(r) for r in REGS]+list(struct.unpack('<10I',u.mem_read(u.reg_read(UC_ARM_REG_SP),40)));ret=0
  if n=='RegOpenKeyExW':
   path=wide(v[1]);opened.append(path);ret=0 if path==expected else 2
   if not ret:put(v[4],80)
  elif n=='RegQueryValueExW':
   assert v[0]==80;name=wide(v[1]);queried.append(name);assert name=='bConfigurationValue'
   if value is None:ret=2
   else:put(v[3],4);put(v[4],value);put(v[5],4)
  elif n=='RegCloseKey':pass
  elif n in ('StringCchPrintfW','_snwprintf','_snwprintf_s'):
   fmt=wide(v[2]);args=v[3:];pieces=[];part='';idx=0;j=0
   while j<len(fmt):
    if fmt[j]=='%' and j+1<len(fmt) and fmt[j+1] in 'us':
     part+=str(args[idx]) if fmt[j+1]=='u' else wide(args[idx]);idx+=1;j+=2
    else:part+=fmt[j];j+=1
   u.mem_write(v[0],(part+'\0').encode('utf-16le'))
  elif n in ('StringCchCopyW','StringCchCopyExW'):u.mem_write(v[0],(wide(v[2])+'\0').encode('utf-16le'))
  else:raise AssertionError(n)
  u.reg_write(UC_ARM_REG_R0,ret);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
 u.hook_add(UC_HOOK_CODE,hook,begin=0x500000,end=0x50ffff)
 u.reg_write(UC_ARM_REG_R0,device);u.reg_write(UC_ARM_REG_R1,output);u.reg_write(UC_ARM_REG_SP,0x8ff000);u.reg_write(UC_ARM_REG_LR,0x50fff0)
 u.emu_start(base+0x12c4,0,count=2000000);assert u.reg_read(UC_ARM_REG_PC)==0x50fff0
 return {'value':value,'accepted':u.reg_read(UC_ARM_REG_R0),'descriptor_index':bytes(u.mem_read(output,1))[0],'queried':queried,'opened':opened}
cases=[]
for value,accepted,index in [(3,1,2),(4,1,3),(1,1,0),(5,0,0),(None,0,0)]:
 result=run(value);assert result['accepted']==accepted
 if accepted:assert result['descriptor_index']==index
 result['passed']=True;cases.append(result)
report={'original_usbd_sha256':hashlib.sha256(ROM.read_bytes()).hexdigest(),'measured_report_sha256':hashlib.sha256(DESCRIPTORS.read_bytes()).hexdigest(),'hardware_accessed':False,'cases':cases}
(ROOT/'iphone-usb/dist/original-selector-test-results.json').write_text(json.dumps(report,indent=2));print(json.dumps(report,indent=2))
