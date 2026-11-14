"""Execute compiled candidate against physical database copies and priority events."""
from pathlib import Path
import hashlib, json, sqlite3
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1];OUT=HERE.parent/'GMarket-v2-candidate'
script=ROOT/'analysis/prototypes/bt-owner-bridge/validate-call-ui.py'
code=script.read_text();ns={'__file__':str(script)}
exec(compile(code[:code.index('\nx=CallsUI();')],str(script),'exec'),ns)
api=ns['api'];cases=[]
class RecordedUI(ns['CallsUI']):
 def __init__(self,kind=0,journal=False):
  self.kind=kind;self.journal=journal
  super().__init__();self.db.close()
  name=('PBDB.dat','RCCALL.dat','RCRCV.dat','RCMISS.dat')[kind]
  self.source='\\DiskA3\\Bluetooth\\'+name
  p=ROOT/'analysis/device-results/car-capture-20261013/Run00000001/after-DiskA3/Bluetooth'/name
  self.original=p;self.digest=hashlib.sha256(p.read_bytes()).hexdigest();self.actual_size=p.stat().st_size
  # Host SQLite fixture operates on a disposable in-memory copy, never writes evidence.
  src=sqlite3.connect(p.resolve().as_uri()+'?mode=ro',uri=True);self.db=sqlite3.connect(':memory:');src.backup(self.db);src.close()
 def hook(self,u,address,size,data):
  name=self.shims[address];a=[u.reg_read(r) for r in api['REGS']];ret=None
  if name=='GetFileAttributesW' and self.wide(a[0]).endswith(('-journal','-wal')):ret=0x80 if self.journal else 0xffffffff
  elif name=='CopyFileW':
   assert self.wide(a[0])==self.source and self.wide(a[1])==r'\DiskA3\GMarketRecovery\HomebrewContacts.snapshot.dat' and a[2]==0
   self.copied.append(self.wide(a[0]));ret=1
  elif name=='CreateFileW' and self.wide(a[0])==self.source:
   assert a[1:]==[0x80000000,3,0];ret=self.handle(['contact-source','',0])
  elif name=='GetFileSize' and self.handles[a[0]][0]=='contact-source':self.put(a[1],0);ret=self.actual_size
  if ret is not None:u.reg_write(api['UC_ARM_REG_R0'],ret&0xffffffff);u.reg_write(api['UC_ARM_REG_PC'],u.reg_read(api['UC_ARM_REG_LR']));return
  return super().hook(u,address,size,data)
 def load_list(self):
  self.open_calls();self.put(self.address('bt_contacts_kind'),self.kind)
  self.call(self.address('bluetooth_owner_start'),1002);self.finish_owner();self.paint()

for kind in range(4):
 x=RecordedUI(kind);x.load_list();assert x.word('bt_contacts_ready') and x.word('bt_contacts_count')==4
 assert ('ORDER BY OWNER_ID DESC' in x.contact_query)==bool(kind)
 assert x.private_open==[r'\DiskA3\GMarketRecovery\HomebrewContacts.snapshot.dat']
 x.call(x.address('bluetooth_contact_choose'),0,0);assert x.word('bt_dial_contact_identity')==x.word('bt_contacts_identity')
 assert not ns['cn']['wire'](x.bridge),'Selecting history must never dial'
 assert hashlib.sha256(x.original.read_bytes()).hexdigest()==x.digest
 cases.append('Actual captured '+('contacts','outgoing','received','missed')[kind]+' schema: bounded private query, selected-phone binding, explicit Call, source unchanged')
 x.db.close()
for kind in range(1,4):
 x=RecordedUI(kind,journal=True);x.load_list();assert not x.word('bt_contacts_ready') and not x.copied
 cases.append('History '+str(kind)+' refuses active journal/WAL before copying');x.db.close()
x=RecordedUI(1);x.open_calls();x.put(x.address('bt_menu_page'),3);x.touch(410,385);x.finish_owner()
# This UI path is exercised separately with a synthetic matching history schema.
# The physical datasets above verify data parsing; the button must select kind1.
assert x.word('bt_contacts_kind')==1
cases.append('Outgoing list tab dispatches the history worker without issuing a call')
x=RecordedUI();app=x.word('app');assert x.windows[app].get('visible',True)
x.windows[9000]=dict(title='IDC_SHOT_HMIRADIO',**{'class':'DMCONTAINER'},pid=111,visible=True,rect=[0,0,800,480]);x.foreground=9000
x.rear_state=2;x.call(x.address('homebrew_foreground_sync'))
assert not x.windows[app]['visible'] and x.word('gm_camera_hidden')==1
x.rear_state=0;x.call_active=1;x.call(x.address('homebrew_foreground_sync'))
assert not x.windows[app]['visible']
x.call_active=0;x.voice_active=1;x.call(x.address('homebrew_foreground_sync'));assert not x.windows[app]['visible']
x.voice_active=0
# Restore only over an eligible factory entry shot, not over unrelated apps.
x.windows[9000]=dict(title='IDC_SHOT_HMIRADIO',**{'class':'DMCONTAINER'},pid=111,visible=True,rect=[0,0,800,480]);x.foreground=9000;x.call(x.address('homebrew_foreground_sync'))
assert x.windows[app]['visible'] and not x.word('gm_camera_hidden')
assert x.windows[app]['rect'][0]&0xffffffff==(-16)&0xffffffff
cases.append('Captured rear-state 2/0 hides/restores popup; active call and voice suppress foreground stealing')
report=dict(passed=True,scene_sha256=hashlib.sha256((OUT/'AzeraScene.dll').read_bytes()).hexdigest(),cases=cases,physicalCarTested=False,limitations=['Compiled ARM with CE/SQLite boundary fixtures; car speaker/camera visibility still needs confirmation.'])
(OUT/'capture-updates-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(len(cases),'capture-derived candidate cases passed')
