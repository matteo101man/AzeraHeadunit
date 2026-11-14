"""Execute standalone splash ARM; native OS/window/filesystem endpoints are fixtures."""
from pathlib import Path
import sys,struct,json,hashlib
ROOT=Path(__file__).resolve().parents[2];HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import *
class Splash:
 def __init__(self):
  self.pe=pefile.PE(str(HERE.parent/'AzeraSafeMenu-v1/AzeraHeronSplash.exe'));self.base=self.pe.OPTIONAL_HEADER.ImageBase
  self.u=Uc(UC_ARCH_ARM,UC_MODE_ARM);image=self.pe.get_memory_mapped_image();self.u.mem_map(self.base,(self.pe.OPTIONAL_HEADER.SizeOfImage+4095)&~4095);self.u.mem_write(self.base,image)
  self.u.mem_map(0x500000,0x10000);self.u.mem_map(0x700000,0x20000);self.shims={};addr=0x500000
  for d in self.pe.DIRECTORY_ENTRY_IMPORT:
   for imp in d.imports:self.shims[addr]=imp.name.decode();self.put(imp.address,addr);addr+=4
  with (HERE/'build/collector.elf').open('rb') as f:self.symbols={s.name:s['st_value'] for s in ELFFile(f).get_section_by_name('.symtab').iter_symbols()}
  self.u.hook_add(UC_HOOK_CODE,self.hook,begin=0x500000,end=0x50ffff)
  self.clock=1000;self.foreground=42;self.visible=True;self.target_pid=222;self.cls='DMCONTAINER';self.title='CAU_000';self.rect=(0,0,800,480);self.window_exists=True;self.fail_api=None;self.fail_read=False;self.short_read=False;self.fail_close=False;self.owner_name='HMA2Navi.exe';self.button=True;self.button_enabled=True;self.duplicate_button=False;self.foreign_button=False;self.confirm=True;self.files={};self.position=0;self.asset=(HERE/'assets/heron-original.bmp').read_bytes();self.created=[];self.destroyed=[];self.messages=[];self.terminated=[];self.draws=[];self.fuse_fn=0;self.proc=0;self.quit=False
 def put(self,p,n):self.u.mem_write(p,struct.pack('<I',n))
 def wide(self,p):
  b=bytearray()
  while p:
   t=bytes(self.u.mem_read(p,2))
   if t==b'\0\0':break
   b+=t;p+=2
  return b.decode('utf-16-le')
 def out(self,p,s):self.u.mem_write(p,s.encode('utf-16-le')+b'\0\0')
 def hook(self,u,va,size,data):
  if va==0x50fff0:u.emu_stop();return
  n=self.shims[va];a=[u.reg_read(r) for r in (UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)];sp=u.reg_read(UC_ARM_REG_SP);ret=1
  if n=='FindWindowW':assert [self.wide(x) for x in a[:2]]==['DMCONTAINER','CAU_000'];ret=42
  elif n=='GetWindowThreadProcessId':self.put(a[1],333 if self.foreign_button and a[0]==45 else self.target_pid)
  elif n=='IsWindowVisible':ret=int(self.visible)
  elif n=='GetClassNameW':self.out(a[1],'DMBUTTONEX' if a[0] in (45,46) else self.cls)
  elif n=='GetWindowTextW':self.out(a[1],self.title)
  elif n=='GetWindowRect':u.mem_write(a[1],struct.pack('<4i',*((615,394,794,466) if a[0] in (45,46) else self.rect)))
  elif n=='GetWindow':ret=(45 if self.button else 0) if a[1]==5 else (46 if self.duplicate_button and a[0]==45 else 0)
  elif n=='GetParent':ret=42
  elif n=='IsWindowEnabled':ret=int(self.button_enabled)
  elif n=='GetForegroundWindow':ret=self.foreground
  elif n=='LoadLibraryW':assert self.wide(a[0])=='toolhelp.dll';ret=30
  elif n=='GetProcAddressW':
   name=self.wide(a[1]);ret=next((p for p,v in self.shims.items() if v==name),None)
   if ret is None:ret=0x50e000+len(self.shims)*4;self.shims[ret]=name
  elif n=='CreateToolhelp32Snapshot':ret=31
  elif n=='Process32First':
   self.put(a[1]+8,222);self.out(a[1]+36,self.owner_name)
  elif n=='Process32Next':ret=0
  elif n=='CreateThread':self.fuse_fn=a[2];ret=32
  elif n=='GetProcessIdOfThread':assert a[0]==32;ret=111
  elif n=='OpenProcess':assert a==[1,0,111,0] or a[:3]==[1,0,111];ret=33
  elif n=='TerminateProcess':assert a[0]==33;self.terminated.append(a[1]);u.emu_stop();return
  elif n=='ExitThread':u.emu_stop();return
  elif n=='Sleep':assert a[0] in (50,100);self.clock+=a[0]
  elif n=='GetTickCount':ret=self.clock
  elif n=='GetModuleFileNameW':self.out(a[1],r'\DiskB\AzeraSafeMenu-v1\AzeraHeronSplash.exe');ret=50
  elif n=='CreateFileW':
   p=self.wide(a[0]);assert p.startswith('\\DiskB\\')
   if a[1]==0x80000000:assert p.endswith('HeronSplash.bmp');self.position=0;ret=0xffffffff if self.asset is None else 34
   else:self.files[p]=b'';ret=35
  elif n=='GetFileSize':self.put(a[1],0);ret=len(self.asset)
  elif n=='ReadFile':
   assert a[0]==34 and a[2]<=16384;b=self.asset[self.position:self.position+a[2]];
   if self.short_read:b=b[:-1]
   if self.fail_read:ret=0;b=b''
   u.mem_write(a[1],b);self.position+=len(b);self.put(a[3],len(b))
  elif n=='WriteFile':self.put(a[3],a[2])
  elif n=='RegisterClassW':self.proc=struct.unpack('<I',bytes(u.mem_read(a[0]+4,4)))[0]
  elif n=='CreateWindowExW':
   assert self.wide(a[1])=='AzeraHeronSplash';self.created.append(43);self.foreground=43;ret=43
  elif n=='DestroyWindow':assert a[0]==43;self.destroyed.append(43);self.foreground=42
  elif n=='GetMessageW':
   if self.quit:ret=0
   else:self.clock+=40;u.mem_write(a[0],struct.pack('<7I',43,0x113,1,0,self.clock,0,0))
  elif n=='DispatchMessageW':
   h,m,w,l=struct.unpack('<4I',bytes(u.mem_read(a[0],16)))
   for r,v in zip((UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3),(h,m,w,l)):u.reg_write(r,v)
   u.reg_write(UC_ARM_REG_PC,self.proc);return
  elif n=='PostQuitMessage':self.quit=True
  elif n=='PostMessageW':
   self.messages.append(a)
   if a[1]==0x202 and self.confirm:self.visible=False;self.foreground=44
  elif n=='BeginPaint':ret=77
  elif n in ('CreateCompatibleDC','CreateCompatibleBitmap','CreateSolidBrush','CreatePen','SelectObject'):ret=88
  elif n=='StretchDIBits':self.draws.append(a);assert a[1:]==[0,16,800]
  elif n=='MoveToEx':assert a[2]<140 or a[2]>=367
  elif n=='IsWindow':ret=int(self.window_exists)
  elif n=='CloseHandle':ret=0 if self.fail_close and a[0]==34 else 1
  elif n=='GetModuleHandleW':ret=self.base
  elif n in ('CloseHandle','CloseToolhelp32Snapshot','FreeLibrary','SetWindowPos','SetTimer','KillTimer','InvalidateRect','TranslateMessage','EndPaint','DeleteObject','DeleteDC','BitBlt','FillRect','LineTo','Ellipse','OutputDebugStringW','DefWindowProcW','IsWindow'):pass
  else:raise AssertionError(n)
  if self.fail_api==n:ret=0
  u.reg_write(UC_ARM_REG_R0,ret&0xffffffff);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
 def call(self,name,*args):
  self.u.reg_write(UC_ARM_REG_SP,0x71f000);self.u.reg_write(UC_ARM_REG_LR,0x50fff0)
  for r,v in zip((UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3),args):self.u.reg_write(r,v)
  self.u.emu_start(self.symbols[name],0,count=300000000)
  return self.u.reg_read(UC_ARM_REG_R0)
 def global_word(self,name,value):self.put(self.symbols[name],value)

if __name__=='__main__':
 cases=[]
 x=Splash();x.call('CollectorEntry');assert x.created==[43] and x.destroyed==[43] and x.terminated==[0] and 4000<=x.clock-1000<=4100
 assert x.messages==[[45,0x201,1,(36<<16)|89],[45,0x202,0,(36<<16)|89]],x.messages
 cases.append({'case':'Exact BMP+foreground HMA2Navi800x480 Caution produces4secondoverlay, normal unique native Agree child mouse down/up and own cleanup','passed':True})
 for field,value in [('cls','wrong'),('title','wrong'),('target_pid',333),('visible',False),('rect',(0,0,400,240)),('foreground',99),('window_exists',False),('owner_name','HGAMedia.exe'),('button',False),('duplicate_button',True),('foreign_button',True),('asset',None),('asset',b'bad'),('fail_read',True),('short_read',True),('fail_close',True)]:
  y=Splash();setattr(y,field,value);y.call('CollectorEntry');assert not y.created and not y.messages,(field,value)
  cases.append({'case':field+' failure refuses overlay and action','passed':True})
 for api in ('RegisterClassW','CreateWindowExW','CreateCompatibleDC','CreateCompatibleBitmap','SetTimer','CreateThread','OpenProcess'):
  y=Splash();y.fail_api=api;y.call('CollectorEntry');assert not y.messages,api
  cases.append({'case':api+' failure sends no OEM acceptance','passed':True})
 for field,value in [('foreground',99),('target_pid',333),('window_exists',False),('title','MAP_000')]:
  y=Splash();y.global_word('agree',42);y.global_word('agree_pid',222);y.global_word('app',43);setattr(y,field,value);y.call('proc',43,0x113,1,0);assert y.destroyed==[43] and not y.messages
  cases.append({'case':'During overlay '+field+' replacement/failure cancels acceptance','passed':True})
 for shown,elapsed in ((0,30000),(1000,8000)):
  y=Splash();y.global_word('selfprocess',33);y.global_word('boot_started',1000);y.global_word('overlay_started',shown);y.global_word('overlay_phase',int(bool(shown)));y.call('fuse',0);assert y.terminated==[8] and y.clock==1000+elapsed
  cases.append({'case':'Watchdog own-process-only '+str(elapsed)+'ms deadline','passed':True})
 y=Splash();y.button_enabled=False;y.call('CollectorEntry');assert y.created==[43] and y.destroyed==[43] and not y.messages;cases.append({'case':'Disabled native Agree child never clicked','passed':True})
 y=Splash();y.confirm=False;y.call('CollectorEntry');assert len(y.messages)==2;cases.append({'case':'Unconfirmed native click is never retried','passed':True})
 report={'passed':True,'sha256':hashlib.sha256((HERE.parent/'AzeraSafeMenu-v1/AzeraHeronSplash.exe').read_bytes()).hexdigest(),'cases':cases,'acceptanceConfigured':True,'physicalDeviceTested':False,'method':'Actual built helper ARM; OS/window/file endpoints are explicit fixtures. No OEM physical acceptance claim.'}
 (HERE/'splash-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
