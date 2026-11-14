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
b,commands=setup();b.arm.u.mem_write(b.ctrl+0xd17,b'\1');assert b.request(7,argument=(0x120034<<3))==4;assert not commands
cases.append({'case':'connected phone cannot be silently replaced','passed':True})
b,commands=setup();b.arm.u.mem_write(b.ctrl+0xcb4,b'\0');assert b.request(8)==1
assert [(c['command'],c['stack_words'][0]) for c in commands]==[('0x12',1)]
cases.append({'case':'no saved phone: original discoverability enable request','commands':commands,'passed':True})
b,commands=setup();b.arm.u.mem_write(b.ctrl+0x9b8,b'\1');assert b.request(9)==1
assert [(c['command'],c['stack_words'][0]) for c in commands]==[('0x12',0)]
cases.append({'case':'active discoverability: original cancel request','commands':commands,'passed':True})
b,commands=setup();assert b.request(9)==3;assert not commands
cases.append({'case':'cancel without active pairing state rejected','passed':True})
report={'passed':True,'cases':cases,'executed_original':['0x6d59c','0x69408','0x65e14','0x864fc','0x862d0'],
 'limitations':['connection/service/pairing flags are synthetic owner fixtures','OS locks and terminal module submission intercepted',
               'module acknowledgement, PIN handling, profile negotiation and completion not emulated',
               'disconnect/delete and calls are intentionally not assigned unverified private operation selectors']}
(HERE/'management-validation.json').write_text(json.dumps(report,indent=2)+'\n');print('7 original management request/gate cases passed')
