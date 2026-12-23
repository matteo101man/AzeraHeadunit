"""Bounded original management request paths; no pairing completion claimed."""
from pathlib import Path
import sys,json,struct
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
from validate import Bridge
from unicorn.arm_const import UC_ARM_REG_SP
from unicorn.arm_const import UC_ARM_REG_PC,UC_ARM_REG_LR
def setup():
 b=Bridge();a=b.arm;commands=[]
 def submit(args):
  words=list(struct.unpack('<4I',bytes(a.u.mem_read(a.u.reg_read(UC_ARM_REG_SP),16))))
  commands.append({'command':hex(args[2]),'logical_count':args[3],'stack_words':words});return 1
 a.hooks[0x88b04]=submit
 a.u.mem_map(0x80000000,4096)
 a.hooks[0x80000004]=lambda args:0
 a.hooks[0x80000008]=lambda args:0
 a.u.mem_write(b.ctrl+0xd17,b'\0');a.u.mem_write(b.ctrl+0x9c0,b'\x34\0\x12')
 return b,commands
cases=[]
b,commands=setup();assert b.request(6,argument=10)==0x40120034
try:assert b.request(7,argument=(0x120034<<3))==1
except Exception:
 print('PC/LR',[hex(b.arm.u.reg_read(r)) for r in (UC_ARM_REG_PC,UC_ARM_REG_LR)]);raise
assert [(c['command'],c['logical_count'],c['stack_words'][:4]) for c in commands]==[('0x1b',3,[0x12,0x34,1,1])]
cases.append({'case':'identity-matched saved connect executes original operation4 and PBSC tuple','commands':commands,'passed':True})
b,commands=setup();assert b.request(7,argument=(0x120035<<3))==2;assert not commands
cases.append({'case':'stale saved identity rejected','passed':True})
b,commands=setup();assert b.request(7,argument=(0x120034<<3)|1)==2;assert not commands
cases.append({'case':'slot equal to count rejected','passed':True})
b,commands=setup();b.arm.u.mem_write(b.ctrl+0xd17,b'\1');assert b.request(7,argument=(0x120034<<3))==2;assert not commands
cases.append({'case':'connect request for the phone that is already connected rejected','passed':True})
def two(b):   # phone 0 (0x120034) and phone 1 (0x560078), phone 1 connected
 b.arm.u.mem_write(b.ctrl+0x9c0+0x5c,b'\x78\x00\x56');b.arm.u.mem_write(b.ctrl+0xcb4,b'\x02');b.arm.u.mem_write(b.ctrl+0xcb2,b'\x01');b.arm.u.mem_write(b.ctrl+0xd17,b'\x01')
b,commands=setup();two(b);r=b.request(7,argument=(0x120034<<3));print('switch result',r,commands,'ce8',bytes(b.arm.u.mem_read(b.ctrl+0x2ce8,2)).hex())
assert r==1 and [(c['command'],c['logical_count'],c['stack_words'][:3]) for c in commands]==[('0x19',2,[0x56,0x78,0])],commands
assert bytes(b.arm.u.mem_read(b.ctrl+0x2ce8,2))==b'\x13\x00'   # btNeoP's own follow-up: connect phone 0 once phone 1 is down
cases.append({'case':'another phone connected: original operation2 switch (*PSBD current phone, follow-up 0x13 = connect the tapped one)','commands':commands,'passed':True})
b,commands=setup();two(b);b.arm.u.mem_write(b.ctrl+0x2a92,b'\x01');r=b.request(17,argument=(0x560078<<3)|1);print('disconnect result',r,commands)
assert r==1 and [(c['command'],c['logical_count'],c['stack_words'][:3]) for c in commands]==[('0x19',2,[0x56,0x78,0])],commands
assert bytes(b.arm.u.mem_read(b.ctrl+0x2a92,1))==b'\x00'
cases.append({'case':'disconnect: *PSBD=<connected phone>,0 through the original sender, auto-reconnect flag cleared','commands':commands,'passed':True})
b,commands=setup();two(b);assert b.request(17,argument=(0x120034<<3))==5;assert not commands
cases.append({'case':'disconnect of a phone that is not the connected one refused','passed':True})
b,commands=setup();two(b);b.arm.u.mem_write(b.ctrl+0x2ce8,b'\x40');assert b.request(17,argument=(0x560078<<3)|1)==4;assert not commands
cases.append({'case':'disconnect refused while a delete follow-up is pending','passed':True})
b,commands=setup();assert b.request(17,argument=(0x120034<<3))==5;assert not commands
cases.append({'case':'disconnect with no phone connected refused','passed':True})
b,commands=setup();two(b);db=[]
for at,ret in ((0x5c830,1),(0x5c2ac,1),(0x5c930,1)):b.arm.hooks[at]=(lambda v:(lambda args:v))(ret)   # coredll strlen / MultiByteToWideChar / wcslen thunks
b.arm.hooks[0x83778]=lambda args:(db.append('phonebook delete (BTDB 0x83778)'),0)[1]                       # btNeoP's saved-phonebook delete: not emulated
r=b.request(18,argument=(0x120034<<3));print('remove (not connected)',r,commands,db)
assert db==['phonebook delete (BTDB 0x83778)']
assert r==1 and [c['command'] for c in commands]==['0x18'],commands
cases.append({'case':'remove a saved phone that is not connected: original PairingOperation 0, *PPDE','commands':commands,'passed':True})
b,commands=setup();two(b);r=b.request(18,argument=(0x560078<<3)|1);print('remove (connected)',r,commands,bytes(b.arm.u.mem_read(b.ctrl+0x2ce8,1)).hex())
assert r==1 and [(c['command'],c['stack_words'][:3]) for c in commands]==[('0x19',[0x56,0x78,0])],commands
assert bytes(b.arm.u.mem_read(b.ctrl+0x2ce8,1))==b'\x40'   # btNeoP deletes it once it is disconnected
cases.append({'case':'remove the connected phone: *PSBD first with follow-up 0x40 (delete), as the factory does','commands':commands,'passed':True})
b,commands=setup();two(b);assert b.request(18,argument=(0x999999<<3))==2;assert not commands
cases.append({'case':'remove with a stale identity refused','passed':True})
b,commands=setup();b.arm.u.mem_write(b.ctrl+0xcb4,b'\0');assert b.request(8)==1
assert [(c['command'],c['stack_words'][0]) for c in commands]==[('0xe',1),('0xc',1)],commands
assert b.arm.u.mem_read(b.ui+0x2411,1)==b'\1'   # factory pairing-screen state, as the factory Add phone sets it
cases.append({'case':'no saved phone: factory Add-phone request (*PSDM=1, *PSCA=1) via PairingOperation 3','commands':commands,'passed':True})
b,commands=setup();assert b.request(9)==1
assert [(c['command'],c['stack_words'][0]) for c in commands]==[('0xe',0)],commands
cases.append({'case':'cancel: factory 0x68EE0 operation 4 (*PSDM=0)','commands':commands,'passed':True})
b,commands=setup();b.arm.u.mem_write(b.ctrl+0xd17,b'\1');assert b.request(9)==4;assert not commands
cases.append({'case':'cancel while a phone is connected rejected','passed':True})
report={'passed':True,'cases':cases,'executed_original':['0x6d59c','0x69408','0x68ee0','0x65e14','0x864fc','0x862d0'],
 'limitations':['connection/service/pairing flags are synthetic owner fixtures','OS locks and terminal module submission intercepted',
               'module acknowledgement, PIN handling, profile negotiation and completion not emulated',
               'delete is not exposed; disconnect uses the *PSBD step of the factory delete/switch paths; the phone-side result is not emulated']}
(HERE/'management-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(f'{len(cases)} original management request/gate cases passed')
