"""Actual ARM optional CE button integration; fixture launch, no host shell effects."""
from pathlib import Path
import struct,json
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
ns={'__file__':str(HERE/'validate-controller.py')}
code=(HERE/'validate-controller.py').read_text();exec(compile(code[:code.index('cases=[]')],ns['__file__'],'exec'),ns)
UI=ns['UI'];REGS=ns['REGS'];UC_ARM_REG_SP=ns['UC_ARM_REG_SP'];UC_ARM_REG_R0=ns['UC_ARM_REG_R0'];UC_ARM_REG_PC=ns['UC_ARM_REG_PC'];UC_ARM_REG_LR=ns['UC_ARM_REG_LR']
class CEUI(UI):
 def __init__(self,installed=True,launch=True):
  self.ce_installed=installed;self.ce_launches=[];self.ce_closed=[];self.ce_ok=launch;self.ce_running=True
  super().__init__()
 def hook(self,u,addr,size,data):
  name=self.shims[addr];a=[u.reg_read(r) for r in REGS];ret=1
  if name=='GetFileAttributesW' and self.wide(a[0])==r'\DiskA3\CeAccess\AzeraDesktop.exe':ret=0x80 if self.ce_installed else 0xffffffff
  elif name=='CreateProcessW' and self.wide(a[0])==r'\DiskA3\CeAccess\AzeraDesktop.exe':
   assert self.wide(a[1])=='--owner 42 111';assert a[2:]==[0,0]
   extra=self.words(u.reg_read(UC_ARM_REG_SP),6);assert extra[:5]==(0,0,0,0,0)
   self.ce_launches.append(self.wide(a[1]));u.mem_write(extra[5],struct.pack('<4I',820,821,902,903));ret=int(self.ce_ok)
  elif name=='CloseHandle' and a[0] in (820,821):self.ce_closed.append(a[0])
  elif name=='WaitForSingleObject':assert a[:2]==[820,0];ret=258 if self.ce_running else 0
  else:return super().hook(u,addr,size,data)
  u.reg_write(UC_ARM_REG_R0,ret);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
 def ce(self):return next((w for w in self.windows.values() if w.get('title')=='CE Desktop'),None)
 def refresh(self):
  self.clock_ms+=2100;self.u.mem_write(0x71e400,struct.pack('<7I',42,0x113,0,0,0,0,0));self.call(self.callback,0x71e400)
cases=[]
x=CEUI(False);assert x.ce() is None and x.window();x.touch(700,435)
cases.append(dict(case='Absent standalone launcher keeps only Homebrew',passed=True))
x=CEUI();assert x.ce() and x.window();assert x.ce()['rect']==[412,12,128,48]
x.touch(700,435);x.click(x.ce()['hwnd']);assert x.ce_launches==['--owner 42 111'] and x.ce_closed==[821]
x.click(x.ce()['hwnd']);assert len(x.ce_launches)==1
x.ce_running=False;x.click(x.ce()['hwnd']);assert len(x.ce_launches)==2 and 820 in x.ce_closed
cases.append(dict(case='Both header buttons; exact path and owner args; only one live launcher process',passed=True))
x=CEUI(True,False);x.touch(700,435);x.click(x.ce()['hwnd']);assert not x.ce_closed
cases.append(dict(case='Failed launch keeps OEM/app state; no foreign handle closure',passed=True))
x=CEUI();x.touch(700,435);x.ce_installed=False;x.refresh();assert x.ce() is None
assert any(w.get('title')=='Homebrew' for w in x.windows.values())
cases.append(dict(case='Removing separate launcher removes only optional button',passed=True))
x=CEUI(False);x.touch(700,435);x.ce_installed=True;x.refresh();assert x.ce()
cases.append(dict(case='Installing separate launcher discovers button on next owner refresh',passed=True))
report=dict(physicalHeadunitTested=False,method=__doc__,cases=cases)
(ROOT/'usb-sky-menu/v10-ce-button-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
