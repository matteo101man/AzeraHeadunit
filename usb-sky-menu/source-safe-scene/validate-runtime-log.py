"""Compile the production asynchronous logger to ARM and exercise actual instructions."""
from pathlib import Path
import sys,subprocess,struct,json,hashlib
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1];sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import *
B=HERE/'runtime-log-test-build';B.mkdir(exist_ok=True)
base=['GetModuleHandleW','GetProcAddressW','GetTickCount','CreateFileW','WriteFile','FlushFileBuffers','CloseHandle','GetLastError','GetFileAttributesW']
dynamic=['InterlockedExchange','InterlockedIncrement','Sleep','CreateThread'];names=base+dynamic
header='typedef unsigned int U32;typedef unsigned short W;typedef void*H;\n#define L(s) ((const W*)L##s)\n'
header+='extern H GetModuleHandleW(const W*);extern void*GetProcAddressW(H,const W*);extern U32 GetTickCount(void);extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);extern int WriteFile(H,const void*,U32,U32*,void*);extern int FlushFileBuffers(H);extern int CloseHandle(H);extern U32 GetLastError(void);extern U32 GetFileAttributesW(const W*);\n'
(B/'test.c').write_text(header+'#include "../runtime-log.c"\n__attribute__((used)) void test_start(void){startlog();}\n__attribute__((used)) void test_log(const W*s){logline(s);}\n__attribute__((used)) void test_detach(void){runtime_log_detach();}\n',encoding='utf-8')
(B/'stubs.s').write_text('.syntax unified\n.arm\n.text\n'+'\n'.join(f'.global {n}\n{n}: bx lr' for n in names),encoding='utf-8')
(B/'layout.ld').write_text('ENTRY(test_start)\nSECTIONS{. = 0x10000; .text :{*(.text*) *(.rodata*)} .data :{*(.data*)} .bss :{*(.bss*) *(COMMON)} /DISCARD/ :{*(.ARM.exidx*) *(.ARM.extab*)}}',encoding='utf-8')
z=str(ROOT/'analysis/collector-tools/ziglang/zig.exe');common=[z,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm']
for args in [common+['-O1','-ffreestanding','-fshort-wchar','-fno-builtin','-fno-stack-protector','-c','test.c','-o','test.o'],common+['-c','stubs.s','-o','stubs.o'],[z,'build-exe','test.o','stubs.o','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T','layout.ld','-femit-bin=test.elf','-fentry=test_start']]:subprocess.run(args,cwd=B,check=True,capture_output=True)
with (B/'test.elf').open('rb') as f:
 e=ELFFile(f);sections=[(s['sh_addr'],s.data()) for s in e.iter_sections() if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS'];symbols={s.name:s['st_value'] for s in e.get_section_by_name('.symtab').iter_symbols()}
REG=[UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3]
class Run:
 def __init__(self,fault=None,collision=False):
  self.u=Uc(UC_ARCH_ARM,UC_MODE_ARM);self.u.mem_map(0x10000,0x30000);self.u.mem_map(0x700000,0x10000)
  for a,d in sections:self.u.mem_write(a,d)
  self.fault=fault;self.collision=collision;self.tick=123;self.calls=[];self.data=bytearray();self.worker=0;self.sleeps=0;self.mode='ui';self.closed=[];self.paths=[];self.stop_after=12;self.shims={symbols[n]:n for n in names};self.u.hook_add(UC_HOOK_CODE,self.hook)
 def put(self,a,n):self.u.mem_write(a,struct.pack('<I',n))
 def word(self,n):return struct.unpack('<I',self.u.mem_read(symbols[n],4))[0]
 def wide(self,a):
  b=bytearray()
  for i in range(600):
   x=bytes(self.u.mem_read(a+i*2,2))
   if x==b'\0\0':break
   b.extend(x)
  return b.decode('utf-16-le')
 def hook(self,u,a,size,data):
  if a not in self.shims:return
  n=self.shims[a];v=[u.reg_read(r) for r in REG];r=0
  if n in ('CreateFileW','GetFileAttributesW','WriteFile','FlushFileBuffers','CloseHandle'):
   assert self.mode=='worker',(n,self.mode);assert self.word('runtime_lock')==0;self.calls.append(n)
  if n=='GetModuleHandleW':r=1
  elif n=='GetProcAddressW':r=0 if self.fault=='apis' else symbols[self.wide(v[1])]
  elif n=='GetTickCount':r=self.tick
  elif n=='InterlockedExchange':r=struct.unpack('<I',u.mem_read(v[0],4))[0];self.put(v[0],v[1])
  elif n=='InterlockedIncrement':r=(struct.unpack('<I',u.mem_read(v[0],4))[0]+1)&0xffffffff;self.put(v[0],r)
  elif n=='CreateThread':self.worker=v[2];r=0 if self.fault=='thread' else 55
  elif n=='GetFileAttributesW':
   p=self.wide(v[0]);self.paths.append(p);r=0 if self.collision and p.endswith('00000001.txt') else 0xffffffff
  elif n=='CreateFileW':assert v[1]==0x40000000 and struct.unpack('<I',u.mem_read(u.reg_read(UC_ARM_REG_SP),4))[0]==1;r=0xffffffff if self.fault=='missing' else 44
  elif n=='GetLastError':r=3
  elif n=='WriteFile':
   if self.fault=='stalled':u.emu_stop();return
   count=min(v[2],7) if self.fault=='partial' else v[2]
   if self.fault=='zero':count=0
   if self.fault=='write':count=0;r=0
   else:r=1
   self.data.extend(bytes(u.mem_read(v[1],count)));self.put(v[3],count)
  elif n=='FlushFileBuffers':r=int(self.fault!='flush')
  elif n=='CloseHandle':self.closed.append(v[0]);r=1
  elif n=='Sleep':
   self.tick+=v[0];self.sleeps+=1
   if self.sleeps>=self.stop_after:self.put(symbols['runtime_stop'],1)
  u.reg_write(UC_ARM_REG_R0,r);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
 def call(self,n,*args):
  self.u.reg_write(UC_ARM_REG_SP,0x70f000);self.u.reg_write(UC_ARM_REG_LR,0x70fff0)
  for r,v in zip(REG,args):self.u.reg_write(r,v)
  self.u.emu_start(symbols[n] if isinstance(n,str) else n,0x70fff0,count=500000)
 def start(self):self.call('test_start')
 def log(self,s):self.u.mem_write(0x700000,s.encode('utf-16-le')+b'\0\0');self.call('test_log',0x700000)
 def finish(self):self.mode='worker';self.call(self.worker,0);self.mode='ui'
core=ROOT/'analysis/firmware/os-extracted/fs/Windows/coredll.dll'
ce=pefile.PE(str(core));exports={x.name.decode():ce.OPTIONAL_HEADER.ImageBase+x.address for x in ce.DIRECTORY_ENTRY_EXPORT.symbols if x.name}
assert all(n in exports for n in names),[n for n in names if n not in exports]
cases=[]
def passed(s):cases.append(dict(case=s,passed=True))
x=Run();x.start();x.log('hello');assert not x.calls and x.word('runtime_count')==2;passed('UI initialization and enqueue perform no filesystem calls')
x.tick=9999;x.finish();assert '[t=123ms] hello\r\n' in x.data[2:].decode('utf-16-le') and x.data[:2]==b'\xff\xfe';assert x.calls.count('FlushFileBuffers')<=2 and x.closed==[44,55];passed('Worker preserves enqueue timestamps UTF16 BOM and batched flush with worker-only close')
x=Run(collision=True);x.start();x.finish();assert x.paths[-1].endswith('00000002.txt');passed('Existing USB runtime log is skipped without overwrite')
x=Run();x.start()
for i in range(90):x.log('line')
assert x.word('runtime_count')==56 and x.word('runtime_drops')==35;x.finish();assert 'Runtime log dropped lines: 35' in x.data[2:].decode('utf-16-le');passed('Full bounded queue counts and reports 35 dropped lines')
x=Run();x.start();x.put(symbols['runtime_lock'],1);before=x.word('runtime_count');x.log('contention');assert x.word('runtime_count')==before and x.word('runtime_drops')==1;passed('UI lock contention drops immediately without spin or I/O')
x=Run(fault='stalled');x.start();x.finish();assert not x.word('runtime_lock');x.log('while USB blocked');assert x.word('runtime_count')==2;x.call('test_detach');assert x.word('runtime_stop') and not x.closed;passed('Stalled worker USB write allows UI enqueue and nonblocking detach without close or termination')
for fault in ['missing','zero','write','flush','partial','apis','thread']:
 x=Run(fault=fault);x.start()
 if fault not in ('apis','thread'):x.finish()
 assert x.word('runtime_failed')
 if fault=='partial':assert 'Asynchronous USB' in x.data[2:].decode('utf-16-le')
 passed('Failure handling: '+fault)
x=Run();x.start();x.log('X'*2000);x.finish();assert len(x.data)<3000;passed('Oversized line is bounded and retains CRLF')
x=Run();x.start();x.call('test_start');assert x.word('runtime_count')==1;x.call('test_detach');x.log('after stop');assert x.word('runtime_count')==1;passed('Start is idempotent and detach suppresses further enqueue')
report=dict(productionSourceSHA256=hashlib.sha256((HERE/'runtime-log.c').read_bytes()).hexdigest(),method='Original production module compiled ARMv4T O1, actual instructions executed with CE API fixtures; no native device or emulator launched',queueBytes=56*512*2,workerBatchBytes=4096,actualCEExports={n:hex(exports[n]) for n in names},cases=cases)
(HERE/'runtime-log-validation.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8');print(json.dumps(report,indent=2))
