"""Execute original OEM hook instructions plus candidate ARM DLL and GUI callbacks."""
from pathlib import Path
import importlib.util,struct,json,sys,pefile
ROOT=Path(__file__).resolve().parents[2]
spec=importlib.util.spec_from_file_location('base',ROOT/'usb-collector/source/validate.py');mod=importlib.util.module_from_spec(spec);spec.loader.exec_module(mod)
from unicorn.arm_const import *
from unicorn import UC_HOOK_MEM_READ,UC_HOOK_MEM_WRITE
class MenuDevice(mod.Device):
 def __init__(self,mode='normal',base=0x200000):
  super().__init__(base,mode,ROOT/'usb-menu-app/AzeraMenuApp/MatMessage.dll');self.classes={};self.windows={};self.nextwin=1000;self.calls=[];self.dispatch=[];self.painttexts=[]
  pe=pefile.PE(str(ROOT/'usb-menu-app/AzeraMenuApp/MatMessage.dll'));self.callback=base+pe.DIRECTORY_ENTRY_EXPORT.symbols[0].address
  self.shims[0x50fff0]='return';self.shims[0x50ffe0]='osGetMainFrameWnd'
  self.u.hook_add(UC_HOOK_MEM_READ|UC_HOOK_MEM_WRITE,self.aligned)
 def aligned(self,u,access,addr,size,value,data):
  if size in (2,4,8):assert addr%min(size,4)==0,(hex(addr),size)
 def hook(self,u,addr,size,data):
  name=self.shims[addr];a=[u.reg_read(r) for r in (UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)];sp=u.reg_read(UC_ARM_REG_SP);ret=1;self.calls.append(name)
  if name=='return':u.emu_stop();return
  elif name=='GetModuleHandleW':assert self.wide(a[0])=='osapi.dll';ret=0 if self.mode=='nomodule' else 11
  elif name=='GetProcAddressW':assert a[0]==11 and self.wide(a[1])=='osGetMainFrameWnd';ret=0 if self.mode=='noexport' else 0x50ffe0
  elif name=='osGetMainFrameWnd':ret=0 if self.mode in ('noparent','parentchain','foreignancestor','cycle') else 55 if self.mode in ('foreigngetter','hiddengetter') else 42
  elif name=='IsWindow':ret=int(a[0] in (42,43,55) or a[0] in self.windows)
  elif name=='IsWindowVisible':ret=int(self.mode!='hiddenall' and not (a[0]==55 and self.mode=='hiddengetter'))
  elif name=='GetWindowThreadProcessId':self.put(a[1],222 if a[0]==55 else 111);ret=10
  elif name=='GetParent':ret=42 if a[0]==43 else 55 if a[0]==42 and self.mode=='foreignancestor' else 42 if self.mode=='cycle' else 0
  elif name=='GetClientRect':u.mem_write(a[1],struct.pack('<iiii',0,0,100 if self.mode=='smallparent' or a[0]==43 else 800,480))
  elif name=='RegisterClassW':
   fields=self.words(a[0],10);assert fields[4]==self.base
   self.classes[self.wide(fields[9])]=fields[1];ret=0 if self.mode=='registerfail' else 1
  elif name=='CreateWindowExW':
   extra=self.words(sp,8);cls=self.wide(a[1]);title=self.wide(a[2])
   if self.mode=='createfail':ret=0
   else:
    self.nextwin+=1;ret=self.nextwin;self.windows[ret]={'class':cls,'title':title,'style':a[3],'rect':extra[:4],'parent':extra[4],'id':extra[5]}
  elif name=='DefWindowProcW':ret=99
  elif name=='DestroyWindow':assert a[0] in self.windows;del self.windows[a[0]]
  elif name=='SetWindowPos':assert a[0] in self.windows
  elif name=='BeginPaint':ret=77
  elif name in ('EndPaint','SetBkMode'):pass
  elif name=='DrawTextW':self.painttexts.append(self.wide(a[1]));assert a[2]==0xffffffff
  elif name=='CreateFileW':
   p=self.wide(a[0]);assert p.startswith('\\DiskB\\Azera-menu-runtime-');assert a[1]==0x40000000 and self.words(sp,1)[0]==1
   if self.mode=='nousb':self.error=3;ret=0xffffffff
   elif p in self.files:self.error=80;ret=0xffffffff
   else:self.files[p]=b'';ret=self.handle(['write',p,0]);self.writes.append(('create',p))
  elif name=='WriteFile':
   obj=self.handles[a[0]];assert obj[1].startswith('\\DiskB\\Azera-menu-runtime-');self.files[obj[1]]+=bytes(u.mem_read(a[1],a[2]));self.put(a[3],a[2])
  elif name=='FlushFileBuffers':assert a[0] in self.handles
  elif name=='CloseHandle':self.handles.pop(a[0])
  elif name=='GetLastError':ret=self.error
  elif name=='OEM_LoadLibraryW':assert self.wide(a[0])=='\\DiskA3\\Isv\\MatMessage.dll';ret=88
  elif name=='OEM_GetProcAddressW':assert a[0]==88 and self.wide(a[1])=='MatM_WndProc';ret=self.callback
  elif name=='OEM_hmiGetMessage':
   if not self.dispatch:u.mem_write(a[0],self.message);ret=1
   else:ret=0
  elif name=='OEM_hmiDispatchMessage':assert bytes(u.mem_read(a[0],28))==self.message;self.dispatch.append(self.message)
  else:raise AssertionError(name)
  u.reg_write(UC_ARM_REG_R0,ret&0xffffffff);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
 def call(self,address,*args):
  self.u.reg_write(UC_ARM_REG_SP,0x71f000);self.u.reg_write(UC_ARM_REG_LR,0x50fff0)
  for r,v in zip((UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3),args):self.u.reg_write(r,v)
  self.u.emu_start(address,0,count=3000000);return self.u.reg_read(UC_ARM_REG_R0)
 def init(self):assert self.call(self.entry,self.base,1,0)==1
 def detach(self):
  assert self.call(self.entry,self.base,0,0)==1;assert not self.handles
  assert all(p.startswith('\\DiskB\\Azera-menu-runtime-') for _,p in self.writes)
  assert all(self.files[p]==v for p,v in self.original.items())
 def invoke(self):
  p=0x71e000;self.message=struct.pack('<7I',43 if self.mode=='parentchain' else 0 if self.mode=='threadmessage' else 42,0xf,0,0,123,0,0);self.u.mem_write(p,self.message);assert self.call(self.callback,p)==0;assert bytes(self.u.mem_read(p,28))==self.message
 def oem(self):
  # Original HGAMedia.exe loads DLL, resolves its export, calls the ARM
  # callback with the MSG pointer, then unconditionally dispatches that MSG.
  p=pefile.PE(str(next((ROOT/'My Device').rglob('HGAMedia.exe'))));base=p.OPTIONAL_HEADER.ImageBase;data=p.get_memory_mapped_image()
  self.u.mem_map(base,(len(data)+4095)&~4095);self.u.mem_write(base,data)
  hooks={'LoadLibraryW':'OEM_LoadLibraryW','GetProcAddressW':'OEM_GetProcAddressW','hmiGetMessage':'OEM_hmiGetMessage','hmiDispatchMessage':'OEM_hmiDispatchMessage'}
  exports={x['ordinal']:x['name'] for x in json.loads((ROOT/'analysis/firmware/coredll-exports.json').read_text())}
  n=0x50ff00
  for d in p.DIRECTORY_ENTRY_IMPORT:
   for imp in d.imports:
    name=imp.name.decode() if imp.name else exports.get(imp.ordinal,'')
    if name in hooks:self.shims[n]=hooks[name];self.put(imp.address,n);n+=4
  self.message=struct.pack('<7I',42,0xf,0,0,123,0,0)
  self.u.reg_write(UC_ARM_REG_SP,0x71f000);self.u.reg_write(UC_ARM_REG_R5,0xbeec0)
  self.u.emu_start(0x119e0,0x11a58,count=3000000);assert len(self.dispatch)==1 and len(self.windows)==1
 def gui(self):
  button=next(h for h,w in self.windows.items() if w['class']=='AzeraMenuAppButton');w=self.windows[button]
  assert w['parent']==42 and w['rect']==(650,428,140,44) and w['style']&0x40000000
  self.call(self.classes[w['class']],button,0xf,0,0);assert self.painttexts==['Homebrew']
  self.call(self.classes[w['class']],button,0x202,0,0)
  app=next(h for h,w in self.windows.items() if w['class']=='AzeraMenuAppWindow');assert self.windows[app]['parent']==42
  count=len(self.windows);self.call(self.classes[w['class']],button,0x202,0,0);assert len(self.windows)==count
  self.call(self.classes['AzeraMenuAppWindow'],app,0x111,1,0);assert app not in self.windows
  self.call(self.classes[w['class']],button,0x202,0,0);assert any(w['class']=='AzeraMenuAppWindow' for w in self.windows.values())
results=[]
for base in (0x200000,0x300000):
 d=MenuDevice(base=base);d.init();d.oem();d.gui();d.detach();results.append({'case':'original OEM load/export/callback/dispatch and menu tap/open/close/reopen','base':hex(base),'passed':True})
for mode in ('smallparent','registerfail','createfail','hiddenall','threadmessage'):
 d=MenuDevice(mode);d.init();d.invoke();d.invoke();assert not d.windows;d.detach();results.append({'case':mode,'passed':True})
d=MenuDevice('nousb');d.init();d.invoke();d.gui();d.detach();results.append({'case':'menu app works without USB runtime log','passed':True})
for mode in ('nomodule','noexport','noparent','parentchain','foreigngetter','foreignancestor','hiddengetter','cycle'):
 d=MenuDevice(mode);d.init();d.invoke();d.gui();d.detach();results.append({'case':'visible-message-window fallback: '+mode,'passed':True})
d=MenuDevice();d.init();assert d.call(d.callback,0)==0;assert not d.windows;results.append({'case':'null callback argument','passed':True})
report={'method':'Actual original OEM ARM loader/message-loop instructions plus candidate DLL and GUI callback ARM code, mocked CE APIs, strict alignment, MSG unchanged check','device_tested':False,'cases':results}
(ROOT/'usb-menu-app/emulation-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
