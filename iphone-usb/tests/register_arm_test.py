"""Actual ARM fallback registrar, simulated confined registry operations."""
from pathlib import Path
import json,hashlib
HERE=Path(__file__).resolve().parent
parent={'__file__':str(HERE/'ui_arm_test.py')}
exec((HERE/'ui_arm_test.py').read_text().split('\nresults=[]')[0],parent)
vmglobals=parent['scope'];vmglobals['PATH']=vmglobals['ROOT']/'iphone-usb/dist/AzeraIPhoneRegister.exe'
UI=parent['UI'];REGS=parent['REGS']
binding='Drivers\\USB\\LoadClients\\1452_4776\\Default\\Default\\AzeraIPhoneLab.v1'
identity='Drivers\\USB\\ClientDrivers\\AzeraIPhoneLab.v1'
class Registration(UI):
 def __init__(self,choice=6,**kwargs):self.choice=choice;self.messages=0;super().__init__(location='\\DiskA3\\IPhoneLab\\AzeraIPhoneRegister.exe',**kwargs)
 def hook(self,u,a,size,ctx):
  if self.shims.get(a)=='MessageBoxW':
   self.messages+=1;u.reg_write(parent['R0'],self.choice if self.messages==1 else 1);u.reg_write(parent['PC'],u.reg_read(parent['LR']));return
  super().hook(u,a,size,ctx)
cases=[]
for pid in [None,b'',b'0000',b'FFFF',b'12A8X',b'12A8\nX',b'\xef\xbb\xbf12A8']:
 u=Registration(pid=pid);assert not u.ops;cases.append({'case':repr(pid),'registry_mutation':False,'passed':True})
u=Registration(choice=2);assert not u.ops and not u.load_paths;cases.append({'case':'cancel','passed':True})
u=Registration();assert binding in u.registry and identity in u.registry and len(u.registry_writes)==3;cases.append({'case':'exact binding and config 3 policy install/readback','passed':True})
u=Registration(choice=7,registry={binding:{'DLL':'\\DiskA3\\IPhoneLab\\AzeraIPhone.dll\0'.encode('utf-16le')},identity:{}});assert binding not in u.registry and identity not in u.registry and not u.load_paths;cases.append({'case':'exact binding remove without usbd load','passed':True})
report={'binary_sha256':hashlib.sha256(vmglobals['PATH'].read_bytes()).hexdigest(),'actual_registry_modified':False,'cases':cases}
(vmglobals['ROOT']/'iphone-usb/dist/registration-test-results.json').write_text(json.dumps(report,indent=2));print(json.dumps(report,indent=2))
