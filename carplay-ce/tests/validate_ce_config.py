"""Run the adapter and original usbd.dll selector as ARM with explicit CE API fixtures.
No USB requests, physical registry writes or device resets are made.
"""
from pathlib import Path
import copy,hashlib,json,re,struct,subprocess,sys
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;BUILD=HERE/'build/config-tests';BUILD.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
REGS=[UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3]
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
original=ROOT/'analysis/firmware/os-extracted/fs/Windows/usbd.dll';rom=pefile.PE(str(original))
ordinals=json.loads((ROOT/'analysis/bluetooth-re/ordinal-maps.json').read_text())
source=(HERE/'ce-config.c').read_text();names=re.findall(r'extern\s+[^;\n]*?\b(\w+)\s*\(',source)
available=ordinals['coredll.dll'];assert not set(names)-set(available.values())
pins={str(p.relative_to(ROOT)):sha(p) for p in [HERE/'ce-config.c',HERE/'ce-config.h',original,Path(__file__)]}
(BUILD/'harness.c').write_text('#include "'+(HERE/'ce-config.c').as_posix()+'"\nvoid Entry(void){}\n')
asm=['.syntax unified','.arm','.section .text.api,"ax",%progbits']
for name in names:asm += [f'.global {name}',f'.type {name},%function',f'{name}:','bx lr']
(BUILD/'imports.s').write_text('\n'.join(asm)+'\n')
(BUILD/'layout.ld').write_text('ENTRY(Entry)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe';common=[str(zig),'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm']
def run(args):
 r=subprocess.run([str(a) for a in args],capture_output=True);assert r.returncode==0,r.stderr.decode(errors='replace')
run(common+['-O2','-ffreestanding','-fshort-wchar','-fno-builtin','-c',BUILD/'harness.c','-o',BUILD/'harness.o'])
run(common+['-c',BUILD/'imports.s','-o',BUILD/'imports.o'])
run([zig,'build-exe',BUILD/'harness.o',BUILD/'imports.o','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',BUILD/'layout.ld','-fentry=Entry','-femit-bin='+str(BUILD/'harness.elf')])
with (BUILD/'harness.elf').open('rb') as f:
 elf=ELFFile(f);sections=[(s['sh_addr'],s.data()) for s in elf.iter_sections() if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS'];symbols={s.name:s['st_value'] for s in elf.get_section_by_name('.symtab').iter_symbols()}
TARGET=r'Drivers\USB\LoadClients\1452_4776_6145\Default\Default'.lower()
JOURNAL=r'Drivers\AzeraCarPlay\Config\1452_4776_6145'.lower()
VALUE='bconfigurationvalue';RECOVERY='recovery'
class VM:
 def __init__(self,registry=None,fail=None,wait=0):
  self.u=Uc(UC_ARCH_ARM,UC_MODE_ARM);self.u.mem_map(0x10000,0x500000);self.u.mem_map(0x700000,0x100000)
  for at,data in sections:self.u.mem_write(at,data)
  data=rom.get_memory_mapped_image();self.u.mem_map(rom.OPTIONAL_HEADER.ImageBase,(len(data)+4095)&~4095);self.u.mem_write(rom.OPTIONAL_HEADER.ImageBase,data)
  self.registry=copy.deepcopy(registry or {});self.disk=copy.deepcopy(self.registry);self.fail=fail;self.wait=wait;self.counts={};self.calls=[];self.handles={};self.next=512;self.held=False
  self.shims={symbols[n]:n for n in names};other={}
  for dll in rom.DIRECTORY_ENTRY_IMPORT:
   for imp in dll.imports:
    name=imp.name.decode() if imp.name else ordinals[dll.dll.decode().lower()][str(imp.ordinal)]
    if name not in other:other[name]=0x500000+len(other)*4;self.shims[other[name]]=name
    self.put(imp.address,other[name])
  self.u.hook_add(UC_HOOK_CODE,self.hook)
 def put(self,p,v):self.u.mem_write(p,struct.pack('<I',v&0xffffffff))
 def word(self,p):return struct.unpack('<I',self.u.mem_read(p,4))[0]
 def wide(self,p):
  if not p:return ''
  a=[]
  for n in range(1024):
   v=struct.unpack('<H',self.u.mem_read(p+n*2,2))[0]
   if not v:return ''.join(a)
   a.append(chr(v))
  raise AssertionError('unterminated string')
 def write_wide(self,p,s):self.u.mem_write(p,(s+'\0').encode('utf-16le'))
 def ret(self,v=0):self.u.reg_write(UC_ARM_REG_R0,v&0xffffffff);self.u.reg_write(UC_ARM_REG_PC,self.u.reg_read(UC_ARM_REG_LR))
 def fault(self,op):
  self.counts[op]=self.counts.get(op,0)+1
  return self.fail==(op,self.counts[op])
 def path(self,root,name):return ((self.handles[root]+'\\') if root!=0x80000002 else '')+self.wide(name).lower()
 def hook(self,u,pc,size,data):
  name=self.shims.get(pc)
  if name is None:return
  a=[u.reg_read(r) for r in REGS];sp=u.reg_read(UC_ARM_REG_SP);tail=[self.word(sp+i*4) for i in range(6)]
  if name=='CreateMutexW':self.ret(77);return
  if name=='WaitForSingleObject':
   assert a[0]==77;self.held=self.wait in [0,128];self.ret(self.wait);return
  if name=='ReleaseMutex':assert self.held;self.held=False;self.ret(1);return
  if name=='CloseHandle':assert a[0]==77;self.ret(1);return
  if name in ['RegOpenKeyExW','RegCreateKeyExW']:
   path=self.path(a[0],a[1]);out=tail[0] if name=='RegOpenKeyExW' else tail[3];self.calls.append((name,path))
   if self.fault(name):self.ret(5);return
   if name=='RegOpenKeyExW' and path not in self.registry:self.ret(2);return
   if name=='RegCreateKeyExW':
    disposition=1 if path not in self.registry else 2;self.registry.setdefault(path,{})
    if tail[4]:self.put(tail[4],disposition)
   self.next+=1;self.handles[self.next]=path;self.put(out,self.next);self.ret();return
  if name=='RegCloseKey':assert a[0] in self.handles;del self.handles[a[0]];self.ret();return
  if name in ['RegQueryValueExW','RegSetValueExW','RegDeleteValueW','RegFlushKey']:
   assert a[0] in self.handles;path=self.handles[a[0]];key=self.registry[path];value=self.wide(a[1]).lower() if name!='RegFlushKey' else '';self.calls.append((name,path,value))
   if self.fault(name):self.ret(5);return
   if name=='RegFlushKey':self.disk[path]=copy.deepcopy(key);self.ret();return
   if name=='RegQueryValueExW':
    if value not in key:self.ret(2);return
    kind,raw=key[value];cap=self.word(tail[1]);self.put(tail[1],len(raw))
    if a[3]:self.put(a[3],kind)
    if len(raw)>cap:self.ret(234);return
    if tail[0] and raw:self.u.mem_write(tail[0],raw)
    self.ret();return
   if name=='RegSetValueExW':key[value]=(a[3],bytes(u.mem_read(tail[0],tail[1])));self.ret();return
   if value not in key:self.ret(2);return
   del key[value];self.ret();return
  if name=='StringCchPrintfW':
   fmt=self.wide(a[2]);args=[a[3]]+tail;idx=0
   def replace(m):
    nonlocal idx
    value=args[idx];idx+=1;return self.wide(value) if m[0]=='%s' else str(value)
   text=re.sub(r'%[su]',replace,fmt);assert len(text)+1<=a[1];self.write_wide(a[0],text);self.ret();return
  if name=='StringCchCopyW':text=self.wide(a[2]);assert len(text)+1<=a[1];self.write_wide(a[0],text);self.ret();return
  if name=='memcpy':u.mem_write(a[0],bytes(u.mem_read(a[1],a[2])));self.ret(a[0]);return
  if name=='memset':u.mem_write(a[0],bytes([a[1]&255])*a[2]);self.ret(a[0]);return
  raise AssertionError('unexpected original API '+name)
 def call(self,name,*args):
  for r,v in zip(REGS,args):self.u.reg_write(r,v)
  self.u.reg_write(UC_ARM_REG_SP,0x7fff00);self.u.reg_write(UC_ARM_REG_LR,0x50fff0);self.u.emu_start(symbols[name] if isinstance(name,str) else name,0x50fff0,count=2000000)
  assert self.u.reg_read(UC_ARM_REG_PC)==0x50fff0,'ARM timeout'
  return self.u.reg_read(UC_ARM_REG_R0)
 def enable(self):return self.call('cp_ce_config_enable',0x12a8,0x1801)
 def restore(self):return self.call('cp_ce_config_restore',0x12a8,0x1801)
 def select(self,values=(4,6,1),pid=0x12a8,release=0x1801):
  info=0x710000;configs=0x711000;out=0x712000;raw=bytearray(32);struct.pack_into('<I',raw,0,32)
  raw[4:22]=bytes.fromhex('1201000200000040ac05')+struct.pack('<HH',pid,release)+bytes([1,2,3,len(values)])
  struct.pack_into('<II',raw,24,configs,configs);self.u.mem_write(info,bytes(raw))
  for n,v in enumerate(values):
   raw=bytearray(32);struct.pack_into('<I',raw,0,32);raw[4:13]=bytes([9,2,9,0,1,v,0,0x80,50]);self.u.mem_write(configs+n*32,bytes(raw))
  self.u.mem_write(out,b'\xa5');rc=self.call(rom.OPTIONAL_HEADER.ImageBase+next(e.address for e in rom.DIRECTORY_ENTRY_EXPORT.symbols if e.name==b'HcdSelectConfiguration'),info,out)
  assert not self.handles and not self.held
  return rc,bytes(self.u.mem_read(out,1))[0]
 def clean(self):assert not self.handles and not self.held
cases=[]
v=VM();assert v.select()==(0,165);assert v.restore()==0 and not v.registry;v.clean();cases.append('Absent preference leaves original selector unchanged; untouched restore creates no keys')
for original_value in [None,(4,struct.pack('<I',4)),(4,struct.pack('<I',6)),(3,b'\x99\x00\x13'),(3,b''),(3,bytes(range(64)))]:
 before={} if original_value is None else {TARGET:{VALUE:original_value,'foreign':(1,b'keep')}}
 v=VM(before);assert v.enable()==0;v.clean();assert v.registry[TARGET][VALUE]==(4,struct.pack('<I',6))
 journal_flush=next(i for i,c in enumerate(v.calls) if c[:2]==('RegFlushKey',JOURNAL));target_write=next(i for i,c in enumerate(v.calls) if c[:2]==('RegSetValueExW',TARGET));assert journal_flush<target_write
 assert v.select()==(1,1) and v.select((6,4))==(1,0) and v.select((1,2,4,5,6))==(1,4)
 assert v.select((4,1))==(0,165) and v.select(pid=0x12a9)==(0,165) and v.select(release=0x1802)==(0,165)
 assert v.enable()==0
 restarted=VM(v.disk);assert restarted.restore()==0;restarted.clean();assert restarted.registry[TARGET].get(VALUE)==original_value;assert RECOVERY not in restarted.registry[JOURNAL]
 if original_value:assert restarted.registry[TARGET]['foreign']==(1,b'keep')
 assert restarted.restore()==0
cases.append('Six original value shapes survive enable, repeated enable, process restart and exact restoration; journal flush precedes target write')
cases.append('Original ARM selector resolves actual configuration value 6 to descriptor indexes 0/1/4, rejects absent value and different PID/release')
v=VM({TARGET:{VALUE:(3,b'x'*65)}});assert v.enable()==6 and not any(c[0]=='RegSetValueExW' for c in v.calls);v.clean();cases.append('Oversized existing value refused without mutation')
for wait in [258,0xffffffff]:
 v=VM(wait=wait);assert v.enable()==2 and not v.registry;v.clean()
v=VM(wait=128);assert v.enable()==0;v.clean();cases.append('Busy/failed mutex makes no registry change; abandoned mutex follows journal path')
for pid,release in [(0,0),(0x128f,0),(0x12b0,0),(0x12a8,65536)]:
 v=VM();assert v.call('cp_ce_config_enable',pid,release)==1 and not v.registry
cases.append('Out-of-range identities refused before acquiring or modifying registry')
v=VM();assert v.enable()==0;v.registry[TARGET][VALUE]=(4,struct.pack('<I',5));before=copy.deepcopy(v.registry)
assert v.enable()==v.restore()==4 and v.registry==before;v.clean();cases.append('Foreign preference edit preserved and reported as conflict on enable and restore')
v=VM();assert v.enable()==0;rec=bytearray(v.registry[JOURNAL][RECOVERY][1]);rec[-1]^=1;v.registry[JOURNAL][RECOVERY]=(3,bytes(rec));before=copy.deepcopy(v.registry)
assert v.enable()==v.restore()==5 and v.registry==before;v.clean();cases.append('Corrupt persisted recovery record refuses both operations without preference writes')
# Each injected registry fault is independent; snapshots model a process/power
# loss after successful flushes, rather than trusting unflushed working state.
faults=[]
for op in ['RegOpenKeyExW','RegCreateKeyExW','RegQueryValueExW','RegSetValueExW','RegFlushKey']:
 baseline=VM();assert baseline.enable()==0;count=baseline.counts[op]
 for nth in range(1,count+1):
  v=VM(fail=(op,nth));assert v.enable()!=0,(op,nth);v.clean()
  r=VM(v.disk);assert r.restore()==0;(r.clean());assert VALUE not in r.registry.get(TARGET,{})
  faults.append([op,nth])
cases.append('Every enable registry-open/create/query/set/flush failure tested with flushed-state restart and safe restoration')
v=VM();assert v.enable()==0;enabled=copy.deepcopy(v.disk)
baseline=VM(enabled);assert baseline.restore()==0
for op in ['RegOpenKeyExW','RegQueryValueExW','RegDeleteValueW','RegFlushKey']:
 for nth in range(1,baseline.counts[op]+1):
  v=VM(enabled,fail=(op,nth));assert v.restore()!=0,(op,nth);v.clean()
  r=VM(v.disk);assert r.restore()==0;assert VALUE not in r.registry.get(TARGET,{});r.clean();faults.append(['restore:'+op,nth])
cases.append('Every restore open/query/delete/flush failure recovers from flushed-state restart without losing original absence')
v=VM({TARGET:{VALUE:(4,struct.pack('<I',4))}});assert v.enable()==0;enabled=copy.deepcopy(v.disk)
baseline=VM(enabled);assert baseline.restore()==0
for op in ['RegSetValueExW','RegDeleteValueW','RegFlushKey']:
 for nth in range(1,baseline.counts[op]+1):
  v=VM(enabled,fail=(op,nth));assert v.restore()!=0;v.clean()
  r=VM(v.disk);assert r.restore()==0 and r.registry[TARGET][VALUE]==(4,struct.pack('<I',4));r.clean();faults.append(['restore-existing:'+op,nth])
v=VM(enabled,fail=('RegFlushKey',1));assert v.enable()==3 and not any(c[:2]==('RegSetValueExW',TARGET) for c in v.calls);v.clean()
cases.append('Existing DWORD restoration faults recover exactly; repeated enable must flush its existing journal before any preference write')
assert all(sha(ROOT/p)==digest for p,digest in pins.items())
report=dict(passed=True,sourceSHA256=pins,cases=cases,faultCases=faults,originalSelectorExecuted=True,originalSelectorAddress='C06312C4',configurationValueName='bConfigurationValue',normalAppIntegrated=False,USBRequestsIssued=False,scope='Adapter and original selector ARM code execute with explicit registry/mutex/string/memory API fixtures; not a native USB enumeration or CarPlay session.')
(BUILD/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
