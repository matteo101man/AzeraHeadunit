"""Compiled IPC guards and unchanged factory call dispatch/serial formatter.
All call state, OS and database interfaces are explicit fixtures; no real calls.
"""
from pathlib import Path
import sys,struct,json,hashlib,math,wave
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
from validate import Bridge
from unicorn.arm_const import *
cases=[]
def setup(state=255):
 b=Bridge();a=b.arm;a.u.mem_write(b.ctrl+0xd1c,bytes([state]));a.u.mem_write(b.ctrl+0x9c0,b'\x34\0\x12')
 a.word(b.ctrl+0x2cc0,0x710c00);a.word(b.ctrl+0x2ce4,0x710d00)
 # Factory call-info provider, scene and clock are not part of call dispatch.
 a.hooks[0x5f71c]=lambda args:0x710800
 a.hooks[0x12e20]=lambda args:0
 a.hooks[0x84018]=lambda args:123
 a.hooks[0x5c830]=lambda args:len(bytes(a.u.mem_read(args[0],256)).split(b'\0',1)[0])
 a.hooks[0x6a400]=lambda args:0 # Recent-call database/UI side effects only.
 a.hooks[0x65f1c]=lambda args:a.u.mem_write(args[0]+0xd1c,bytes([args[1]&255]))
 for va in (0x7777c,0x77b14,0x77c7c,0x77dc8,0x5f454,0x60f44):a.hooks[va]=lambda args:0
 # MultiByteToWideChar import thunk used by the original dial path.
 import pefile
 pe=pefile.PE(str(HERE.parents[2]/'My Device/DiskA/application/BT/btNeoP.exe'))
 for dep in pe.DIRECTORY_ENTRY_IMPORT:
  for imp in dep.imports:
   if imp.name==b'MultiByteToWideChar' or (dep.dll.lower()==b'coredll.dll' and imp.ordinal==196):
    endpoint=0x7a0000;a.word(imp.address,endpoint)
    def convert(args):
     out,capacity=struct.unpack('<II',bytes(a.u.mem_read(a.u.reg_read(UC_ARM_REG_SP),8)))
     raw=bytes(a.u.mem_read(args[2],256)).split(b'\0',1)[0]
     a.u.mem_write(out,raw.decode('ascii').encode('utf-16le'));return len(raw)
    a.hooks[endpoint]=convert
 del a.hooks[0x88b04];module=0x760000;a.word(module+8,0);a.word(module+0x84218,0)
 a.hooks[0x88320]=lambda args:0
 a.u.mem_map(0x80000000,4096)
 def divide(args):
  if not args[0]:raise AssertionError(('divide gateway',args,hex(a.u.reg_read(UC_ARM_REG_LR))))
  a.u.reg_write(UC_ARM_REG_R1,args[1]%args[0]);return args[1]//args[0]
 a.hooks[0x800007d8]=divide
 return b
def wire(b):
 a=b.arm;count=struct.unpack('<I',bytes(a.u.mem_read(0x760000+0x84218,4)))[0]
 return [bytes(a.u.mem_read(0x760000+i*0x210+4,512)).split(b'\0',1)[0].decode('ascii') for i in range(1,count+1)]
def dial(b,number=b'+12125550123',identity=0x120034<<3,sequence=33,tag=0x41425432,length=64):
 a=b.arm;payload=struct.pack('<6I',0x41425431,1,64,sequence,15,identity)+number.ljust(40,b'\0')
 a.u.mem_write(0x710000,payload);a.u.mem_write(0x710100,struct.pack('<III',tag,length,0x710000))
 a.run(b.proc,0x444,0x4a,0,0x710100);return a.u.reg_read(UC_ARM_REG_R0)
for state,op,arg,expected in [(4,10,0,'ATA'),(5,10,0,'ATA'),(0,11,0,'AT+CHUP'),(4,11,0,'AT+CHUP'),(8,11,0,'AT+CHUP'),(0,12,ord('5'),'AT+VTS=5'),(0,13,1,'AT*PMMU=0'),(0,13,0,'AT*PMMU=1'),(0,14,1,'AT*PATR=1'),(0,14,0,'AT*PATR=0')]:
 b=setup(state)
 try:assert b.request(op,argument=arg)==1
 except Exception:
  print('Fault',state,op,[hex(b.arm.u.reg_read(r)) for r in (UC_ARM_REG_PC,UC_ARM_REG_LR)]);raise
 actual=wire(b);print(op,arg,actual)
 assert actual==[expected]
 cases.append({'case':'factory call dispatch and serializer','state':state,'operation':op,'argument':arg,'wire':actual,'passed':True})
b=setup();assert dial(b)==1;assert wire(b)==['ATD+12125550123;']
assert bytes(b.arm.u.mem_read(b.ctrl+0xd1c,1))==b'\x08'
cases.append({'case':'inline number executes original dial, ATD and outgoing state','wire':wire(b),'passed':True})
for state,op,arg in [(255,10,0),(0,10,0),(255,11,0),(4,12,ord('1')),(0,12,ord('A')),(0,13,2),(4,14,0)]:
 b=setup(state);assert b.request(op,argument=arg) in (2,4);assert not wire(b)
 cases.append({'case':'invalid call state/argument blocked','state':state,'operation':op,'passed':True})
for number in (b'',b'12',b'+12',b'1;ATH',b'123\0garbage',b'1'*33):
 b=setup();assert dial(b,number)==2;assert not wire(b)
 cases.append({'case':'malformed/short/overlong inline dial rejected','number':repr(number),'passed':True})
for state in (0,4,8):
 b=setup(state);assert dial(b)==4;assert not wire(b)
 cases.append({'case':'dial cannot replace an existing/incoming call','state':state,'passed':True})
b=setup();assert dial(b,identity=0x120035<<3)==2;assert not wire(b)
cases.append({'case':'dial rejects phone identity changed since UI snapshot','passed':True})
b=setup(4);assert b.request(10,sequence=77)==1;assert b.request(10,sequence=77)==9;assert len(wire(b))==1
cases.append({'case':'answer ambiguous retry cannot duplicate request','passed':True})
b=setup(4);b.arm.u.mem_write(b.ui+0x240c,b'\1');assert b.request(10)==4;assert not wire(b)
cases.append({'case':'voice activity blocks call mutations','passed':True})
b=setup(4);b.arm.u.mem_write(b.ctrl+0xd17,b'\0');assert b.request(10)==5;assert not wire(b)
cases.append({'case':'disconnected service blocks call mutations','passed':True})
for offset in (0x2cc0,0x2ce4,0x2cd4):
 b=setup(4);b.arm.word(b.ctrl+offset,0);assert b.request(10)==3;assert not wire(b)
 cases.append({'case':'uninitialized factory call dependency rejected','offset':hex(offset),'passed':True})
# Simulated duplex audio consumes actual serialized commands. The generated
# tones are test signals, not Bluetooth codecs or a tap of the vehicle's PCM.
b=setup(4);assert b.request(10,sequence=1)==1;assert wire(b)==['ATA']
b.arm.u.mem_write(b.ctrl+0xd1c,b'\0');samples=[]
def render(connected,microphone,count=4000):
 block=[(int(5000*math.sin(2*math.pi*440*i/8000)) if connected else 0,
         int(4000*math.sin(2*math.pi*220*i/8000)) if connected and microphone else 0) for i in range(count)]
 samples.extend(block);return block
first=render(True,True);assert any(l for l,r in first) and any(r for l,r in first)
assert b.request(13,sequence=2,argument=1)==1 and wire(b)[-1]=='AT*PMMU=0'
muted=render(True,False);assert any(l for l,r in muted) and not any(r for l,r in muted)
assert b.request(13,sequence=3,argument=0)==1 and wire(b)[-1]=='AT*PMMU=1'
assert any(r for l,r in render(True,True))
assert b.request(11,sequence=4)==1 and wire(b)[-1]=='AT+CHUP'
assert not any(l or r for l,r in render(False,False))
with wave.open(str(HERE/'emulated-call-duplex.wav'),'wb') as out:
 out.setparams((2,2,8000,len(samples),'NONE','not compressed'))
 out.writeframes(struct.pack('<'+'h'*(len(samples)*2),*[v for pair in samples for v in pair]))
cases.append({'case':'actual ATA/PMMU/CHUP commands drive simulated duplex audio, mute and termination','passed':True})
report={'passed':True,'bridge_sha256':hashlib.sha256((HERE/'candidate/ABH.dll').read_bytes()).hexdigest(),'cases':cases,
 'limitations':['Call/connection flags supplied as fixtures.','OS, call-info, clock, recent-call database and secondary UI effects intercepted.','Actual original call dispatch, command lookup, varargs queue and AT formatter executed.','No physical phone acknowledgement or speaker/microphone audio verified.']}
(HERE/'calls-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(len(cases),'call dispatch/serializer/gate cases passed')
