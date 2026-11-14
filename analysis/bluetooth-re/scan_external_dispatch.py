"""Enumerate original external branches with intercepted leaf handlers."""
from pathlib import Path
import sys,json,struct
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/prototypes/bt-route-proof'))
from execute_request_route import Original
sys.path.insert(0,str(HERE))
from validate_recovered_contracts import setup

def external(function,payload=1):
 a,ctrl,ui,commands=setup();owner=0x720000;a.word(0xb5af8,owner);a.word(owner+0x10,ctrl)
 packet=bytes([0xc9,3,function,payload,1])+bytes(220)
 a.u.mem_write(0x710000,packet);calls=[]
 data=json.loads((HERE/'corpus/btNeoP.exe/functions/0007c68c.json').read_text())
 for target in data['callees']:
  va=int(target,16)
  if va==0x6893c:a.hooks[va]=lambda args:1
  elif va in (0x5c72c,0x5c32c,0x5c33c,0x5c3fc,0x5c5ac,0x5c810,0x5c640):continue
  else:
   def endpoint(args,va=va):calls.append({'handler':hex(va),'args':[hex(x) for x in args]});return 0
   a.hooks[va]=endpoint
 a.run(0x7c68c,function,0x710000)
 return calls

rows=[{'function':hex(f),'calls':external(f)} for f in range(256)]
recognized=[r for r in rows if r['calls']]
navigation=[]
for payload in range(256):
 a,ctrl,ui,commands=setup();owner=0x720000;a.word(owner+0x10,ctrl);a.u.mem_write(0x710000,bytes([0xc9,2,0x52,payload]));operations=[]
 def dispatch(args):operations.append(args[2]);return 0
 a.hooks[0x69770]=dispatch
 a.run(0x77364,owner,0x52,0x710000)
 assert operations==([5] if payload==0 else [4] if payload==1 else [])
 navigation.append({'payload':payload,'operations':operations})
assert all('0x69770' != call['handler'] for r in recognized for call in r['calls'])
report={'ordinary_C9':rows,'recognized_with_leaf_calls':len(recognized),'C9_52_payloads':navigation,'tested_cases':512,'limitations':['Leaf handlers intercepted; enumeration establishes dispatch destinations, not their behavior or public reachability through PComh.','Connection gate fixture enabled. Inline state-only cases may have no recorded leaf call.','Raw module command identifiers are not external C9 functions.','No car commands sent.']}
(HERE/'external-dispatch-validation.json').write_text(json.dumps(report,indent=2))
print('512 original dispatch/navigation cases passed; C9/52 accepts previous/next only')
