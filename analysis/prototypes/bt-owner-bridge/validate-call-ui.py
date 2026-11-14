"""Actual GMarket ARM UI/workers; SQLite/CE boundaries are host fixtures."""
from pathlib import Path
import sys,json,hashlib,sqlite3,struct
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[2]
sys.argv=[sys.argv[0],'--local']
path=HERE/'validate-homebrew.py';ns={'__file__':str(path)};source=path.read_text();exec(compile(source[:source.index('\ncases=[]')],str(path),'exec'),ns)
path=HERE/'validate-calls.py';cn={'__file__':str(path)};source=path.read_text();exec(compile(source[:source.index('\nfor state,op,arg,expected')],str(path),'exec'),cn)
api=ns['api'];cases=[]
class CallsUI(ns['UI']):
 def __init__(self,state=255,fault=None):
  self.contact_fault=fault;self.contact_query='';self.private_open=[];self.removed=[];self.copied=[];self.row=-1
  self.db=sqlite3.connect(':memory:');self.db.execute('CREATE TABLE PBTABLE_1C7125342744 (DISPLAY_NAME, MOBILE_PHONE, HOME_PHONE, OFFICE_PHONE, ENTRY_ID)')
  self.db.executemany('INSERT INTO PBTABLE_1C7125342744 VALUES (?,?,?,?,?)',[(f'Contact {i}',f'+1 (212) 555-01{i:02}', '', '2125550100',i) for i in range(9)])
  super().__init__();self.u.mem_map(0x6e0000,4096);self.bridge=cn['setup'](state)
  self.bridge.arm.u.mem_write(self.bridge.ctrl+0x9c0+3,b'1C7125342744')
 def hook(self,u,address,size,data):
  name=self.shims[address];a=[u.reg_read(r) for r in api['REGS']];ret=None
  if name=='GetFileAttributesW' and self.wide(a[0]) in (r'\DiskA3\Bluetooth\PBDB.dat-journal',r'\DiskA3\Bluetooth\PBDB.dat-wal'):ret=0x80 if self.contact_fault=='journal' else 0xffffffff
  elif name=='LoadLibraryW':assert self.wide(a[0])==r'\DiskA\application\BT\sqlite.dll';ret=90
  elif name=='FreeLibrary':assert a[0]==90;ret=1
  elif name=='GetProcAddressW' and a[0]==90:
   export=self.wide(a[1]);ret=0 if self.contact_fault=='missing-api' else 0x50d800+len(self.oem_names)*4
   if ret:self.oem_names[ret]=export;self.shims[ret]=export
  elif name=='CopyFileW':
   assert self.wide(a[0])==r'\DiskA3\Bluetooth\PBDB.dat';assert self.wide(a[1])==r'\DiskA3\GMarketRecovery\HomebrewContacts.snapshot.dat';assert a[2]==0
   self.copied.append(self.wide(a[0]));ret=1
  elif name=='DeleteFileW':self.removed.append(self.wide(a[0]));ret=1
  elif name=='CreateFileW' and self.wide(a[0])==r'\DiskA3\Bluetooth\PBDB.dat':
   assert a[1:]==[0x80000000,3,0];ret=self.handle(['contact-source','',0])
  elif name=='CloseHandle' and self.handles.get(a[0],[''])[0]=='contact-source':self.handles.pop(a[0]);ret=1
  elif name=='GetFileSize':assert self.handles[a[0]][0]=='contact-source';self.put(a[1],0);ret=296960
  elif name=='sqlite3_open16':
   self.private_open.append(self.wide(a[0]));assert self.wide(a[0])==r'\DiskA3\GMarketRecovery\HomebrewContacts.snapshot.dat';self.put(a[1],1234);ret=0
  elif name=='sqlite3_prepare16':
   assert a[0]==1234;self.contact_query=self.wide(a[1]);self.rows=list(self.db.execute(self.contact_query));self.row=-1;self.put(a[3],1235);ret=0
  elif name=='sqlite3_step':
   self.row+=1;ret=100 if self.row<len(self.rows) else 101
   if self.contact_fault=='phone-changed':self.bridge.arm.u.mem_write(self.bridge.ctrl+0x9c0,b'\x35\0\x12')
  elif name=='sqlite3_column_text16':
   value=self.rows[self.row][a[1]]
   if self.contact_fault=='malformed-name' and a[1]==0:value='Bad\x01name'
   pointer=0x6e0000+a[1]*1024;self.outwide(pointer,value);ret=pointer
  elif name=='sqlite3_column_bytes16':
   value=self.rows[self.row][a[1]]
   if self.contact_fault=='malformed-name' and a[1]==0:value='Bad\x01name'
   ret=len(value.encode('utf-16le'))
  elif name in ('sqlite3_finalize','sqlite3_close'):ret=0
  if ret is not None:u.reg_write(api['UC_ARM_REG_R0'],ret&0xffffffff);u.reg_write(api['UC_ARM_REG_PC'],u.reg_read(api['UC_ARM_REG_LR']));return
  return super().hook(u,address,size,data)
 def open_calls(self):
  self.open_connected();self.touch(550,142);self.call(self.address('bluetooth_owner_start'),1001);self.finish_owner();self.paint()
 def contacts(self):self.touch(700,282);self.finish_owner();self.paint()
x=CallsUI();x.open_calls();assert 'Calls' in x.texts() and 'Phone ready' in x.texts()
for digit in b'12125550123':x.call(x.address('bluetooth_dial_key'),digit)
assert not cn['wire'](x.bridge)
x.touch(550,241);x.finish_owner();assert cn['wire'](x.bridge)==['ATD12125550123;']
cases.append('Actual dialer keys and Call touch send fixed inline number through original ATD; typing alone never calls')
x=CallsUI();x.open_calls()
for digit in b'1234':x.call(x.address('bluetooth_dial_key'),digit)
x.touch(550,353);x.touch(550,241);x.finish_owner();assert cn['wire'](x.bridge)==['ATD123;']
cases.append('Delete clears trailing inline payload bytes and dials edited number')
for state,point,expected in [(4,(700,241),'ATA'),(0,(550,279),'AT+CHUP'),(0,(550,317),'AT*PMMU=0'),(0,(700,317),'AT*PATR=1'),(0,(330,238),'AT+VTS=2')]:
 x=CallsUI(state);x.open_calls();x.touch(*point);x.finish_owner();assert cn['wire'](x.bridge)==[expected]
 cases.append('Actual call-page touch executes '+expected)
x=CallsUI();x.open_calls();x.contacts();assert x.word('bt_contacts_ready') and x.word('bt_contacts_count')==4 and x.word('bt_contacts_more')
assert 'PBTABLE_1C7125342744' in x.contact_query and 'OFFSET 0' in x.contact_query
assert 'Contact 0' in x.texts() and not cn['wire'](x.bridge)
x.touch(570,220);assert x.word('bt_menu_page')==2 and x.wide(x.address('bt_dial_display'))=='+12125550100' and not cn['wire'](x.bridge)
x.call(x.address('bluetooth_owner_start'),1001);x.finish_owner();x.touch(550,241);x.finish_owner();assert cn['wire'](x.bridge)==['ATD+12125550100;']
assert len(x.private_open)==1 and len(x.removed)==1
cases.append('Selected-phone contacts query private snapshot; selection normalizes number, requires explicit Call and executes original ATD')
x=CallsUI();x.open_calls();x.contacts();x.touch(450,183);x.finish_owner();x.paint();assert 'OFFSET 4' in x.contact_query and 'Contact 4' in x.texts()
x.touch(450,183);x.finish_owner();x.paint();assert x.word('bt_contacts_count')==1 and not x.word('bt_contacts_more')
cases.append('Contact pagination reaches final row and suppresses Next')
for fault in ('journal','missing-api','malformed-name','phone-changed'):
 x=CallsUI(fault=fault);x.open_calls();x.contacts();assert not x.word('bt_contacts_ready') and not cn['wire'](x.bridge)
 if fault=='journal':assert not x.copied
 cases.append('Contact read rejects '+fault+' without calling or writing factory data')
x=CallsUI();x.open_calls();x.contacts();x.touch(570,220);x.bridge.arm.u.mem_write(x.bridge.ctrl+0x9c0,b'\x35\0\x12');x.call(x.address('bluetooth_owner_start'),1001);x.finish_owner();x.touch(550,241);assert not x.owner_fn and not cn['wire'](x.bridge)
cases.append('Contact selected for prior phone cannot dial after selected-phone identity changes')
original=ROOT/'My Device/DiskA3/Bluetooth/PBDB.dat';before=hashlib.sha256(original.read_bytes()).hexdigest()
db=sqlite3.connect(original.resolve().as_uri()+'?mode=ro',uri=True)
assert db.execute('SELECT COUNT(*) FROM PBTABLE_1C7125342744').fetchone()[0]==360;db.close();assert hashlib.sha256(original.read_bytes()).hexdigest()==before
cases.append('Recovered original phonebook schema and 360 contact records verified read-only; original hash unchanged')
report={'passed':True,'scene_sha256':hashlib.sha256((ROOT/'usb-sky-menu/GMarket-v2-candidate/AzeraScene.dll').read_bytes()).hexdigest(),'cases':cases,'limitations':['CE file copying and SQLite APIs are boundary fixtures; generated SQL executes host SQLite.','Call/connection/profile states synthetic; no phone pairing, codec or physical call audio confirmed.']}
(ROOT/'usb-sky-menu/GMarket-v2-candidate/call-ui-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(len(cases),'GMarket call/contact UI worker cases passed')


