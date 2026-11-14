"""Execute original ARM speech input callbacks and borrowed-frame paths."""
from pathlib import Path
import hashlib,json,struct,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import *
voice=ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/HGAVoiceHandler.exe';audio=voice.parent/'audioin.dll'
cpu=Uc(UC_ARCH_ARM,UC_MODE_ARM);identity={}
for path in (voice,audio):
 pe=pefile.PE(str(path));image=pe.get_memory_mapped_image();base=pe.OPTIONAL_HEADER.ImageBase
 cpu.mem_map(base,(len(image)+4095)&~4095);cpu.mem_write(base,image)
 identity[path.name]={'sha256':hashlib.sha256(path.read_bytes()).hexdigest(),'machine':hex(pe.FILE_HEADER.Machine),'imageBase':hex(base)}
cpu.mem_map(0x700000,0x30000)
regs=(UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)
ROOTCTX=0x700000;TOKEN=0x700200;CTX=0x700400;HEADER=0x700800;DATA=0x704000;RING=0x700a00;COUNT=0x700b00;PTR=0x700b04;STATUS=0x700b08
def u32(p):return struct.unpack('<I',cpu.mem_read(p,4))[0]
def w32(p,n):cpu.mem_write(p,struct.pack('<I',n&0xffffffff))
# This indirect helper uses ARM runtime divide ABI r0=denominator,r1=numerator.
division_iat=u32(0x10002574);w32(division_iat,0x720100)
events=[];error=0;has_frame=1;chain=False;timeout=False;wave_error=0;message_result=1
def hook(u,pc,size,unused):
 a,b,c,d=[u.reg_read(r) for r in regs];result=0
 if pc==0x48f64:events.append(('open',a,b,c));result=error
 elif pc==0x48f74:events.append(('close',a));result=error
 elif pc==0x48f84:events.append(('start',a));result=error
 elif pc==0x48f94:events.append(('stop',a));result=error
 elif pc==0x48fa4:
  events.append(('get',a,b,c,d))
  if chain:u.reg_write(UC_ARM_REG_PC,0x100022c8);return
  result=error
 elif pc==0x48fb4:
  events.append(('return',a,b))
  if chain:u.reg_write(UC_ARM_REG_PC,0x10002578);return
  result=error
 elif pc==0x48fc4:
  events.append(('has',a,b))
  if chain:u.reg_write(UC_ARM_REG_PC,0x10002280);return
  w32(b,has_frame);result=error
 elif pc==0x48b14:events.append(('find',a,b));result=88
 elif pc==0x48b54:
  extra=struct.unpack('<3I',u.mem_read(u.reg_read(UC_ARM_REG_SP),12));events.append(('message',a,b,c,d,extra[0],extra[1]));result=message_result
 elif pc==0x10001000:
  events.append(('openex',a,b,c,d,u32(u.reg_read(UC_ARM_REG_SP))));result=error
 elif pc==0x10002c6c:events.append(('lock',a))
 elif pc==0x10002c4c:events.append(('unlock',a))
 elif pc==0x10002bdc:
  events.append(('wait',a,b));result=0 if a==35 else (0x102 if timeout and b==300 else 0 if b else 0x102)
 elif pc==0x10002c7c:events.append(('event',a,b))
 elif pc==0x10001bc8:events.append(('restart-stop',a));result=error
 elif pc==0x100018a0:events.append(('restart-start',a));result=error
 elif pc==0x10002cdc:events.append(('sleep',a))
 elif pc==0x10002d1c:events.append(('add-buffer',a,b,c));result=wave_error
 elif pc==0x720100:
  events.append(('divide',a,b));assert a;result=b//a
 else:return
 u.reg_write(UC_ARM_REG_R0,result);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
cpu.hook_add(UC_HOOK_CODE,hook)
def reset():
 global error,has_frame,chain,timeout,wave_error,message_result
 events.clear();error=wave_error=0;has_frame=message_result=1;chain=timeout=False
 cpu.mem_write(ROOTCTX,bytes(0x158));w32(0x7463c,ROOTCTX);w32(TOKEN,CTX)
 cpu.mem_write(CTX,bytes(0x158));w32(CTX,77);w32(CTX+0x60,1);w32(CTX+0x64,2);w32(CTX+0x70,2)
 for offset,value in ((0x74,29),(0x84,33),(0x8c,35),(0x90,36),(0x94,37)):w32(CTX+offset,value)
 cpu.mem_write(HEADER,bytes(32));w32(HEADER,DATA);w32(HEADER+8,2200)
 cpu.mem_write(DATA,bytes(range(256))*16);w32(RING,HEADER)
 cpu.mem_write(CTX+0xac,struct.pack('<6I',RING,0,RING,RING+4,0,1))
 w32(COUNT,0xabcdef);w32(PTR,0xabcdef);cpu.mem_write(STATUS,b'\xff'*8)
def call(pc,*args):
 for r,v in zip(regs,args):cpu.reg_write(r,v&0xffffffff)
 cpu.reg_write(UC_ARM_REG_SP,0x72f000);cpu.reg_write(UC_ARM_REG_LR,0x72fff0);cpu.emu_start(pc,0x72fff0,count=1000000)
 assert cpu.reg_read(UC_ARM_REG_PC)==0x72fff0,('incomplete original ARM',hex(pc),hex(cpu.reg_read(UC_ARM_REG_PC)))
 return cpu.reg_read(UC_ARM_REG_R0)
cases=[]
def check(name,ok):
 assert ok,(name,events);cases.append(name)
for rate in (8000,16000,22000,44100):
 for error_value in (0,1,0x3e9):
  reset();error=error_value;check('voice input open ABI '+str((rate,error_value)),call(0x41310,TOKEN,rate)==bool(error_value) and events==[('open',0xffffffff,rate,TOKEN)])
for error_value in (0,1,0x3e9):
 reset();error=error_value;check('voice close preserves context pointer '+str(error_value),call(0x41330,TOKEN)==bool(error_value) and events==[('close',TOKEN)])
 for pc,flag,message in ((0x41348,1,0x8004),(0x413c4,0,0x8005)):
  reset();error=error_value;w32(ROOTCTX+0x20,1-flag)
  check('voice start/stop result '+str((pc,error_value)),call(pc,TOKEN)==bool(error_value))
  check('voice start/stop flag timing '+str((pc,error_value)),u32(ROOTCTX+0x20)==(1-flag if pc==0x41348 and error_value else flag))
  msgs=[e for e in events if e[0]=='message'];check('voice lifecycle message ABI '+str((pc,error_value)),msgs==([] if error_value else [('message',88,message,0,0,0,0xffffffff)]))
reset();message_result=0;check('voice start ignores UI message failure',call(0x41348,TOKEN)==0 and u32(ROOTCTX+0x20)==1)
for error_value in (0,1,0x3f1):
 reset();error=error_value;check('voice get ignores DLL error '+str(error_value),call(0x4143c,TOKEN,PTR,COUNT)==0 and events[0][1:4]==(CTX,COUNT,PTR))
 reset();error=error_value;check('voice return preserves borrowed pointer '+str(error_value),call(0x41468,TOKEN,DATA)==bool(error_value) and events==[('return',CTX,DATA)])
for error_value in (0,1,0x3f0):
 for availability in (0,1,7):
  reset();error=error_value;has_frame=availability
  check('voice availability error gating '+str((error_value,availability)),call(0x41484,TOKEN)==bool(not error_value and availability))
for rate in (8000,16000,22000):
 reset();check('DLL default OpenEx parameters '+str(rate),call(0x10001580,0xffffffff,rate,TOKEN)==0 and events==[('openex',0xffffffff,rate,50,1100,TOKEN)])
for recorded in (0,2,22,2200,2201):
 reset();chain=True;w32(HEADER+8,recorded)
 check('original frame acquisition '+str(recorded),call(0x4143c,TOKEN,PTR,COUNT)==0 and u32(COUNT)==recorded//2 and u32(PTR)==DATA and u32(CTX+0xd0)==HEADER and u32(CTX+0xe0)==DATA)
 check('actual recorded byte/sample conversion '+str(recorded),('divide',2,recorded) in events and u32(CTX+0xac+20)==0)
 check('borrowed frame cannot be overwritten '+str(recorded),call(0x100022c8,CTX,COUNT,PTR,STATUS)==0x3f0 and u32(COUNT)==0 and u32(PTR)==0 and u32(CTX+0xd0)==HEADER)
 check('matching frame return '+str(recorded),call(0x41468,TOKEN,DATA)==0 and u32(CTX+0xd0)==0 and u32(CTX+0x60)==0 and ('add-buffer',77,HEADER,32) in events and ('wait',35,0xffffffff) in events)
for state in (0,1,3):
 reset();w32(CTX+0x70,state);check('inactive GetFrame outputs cleared '+str(state),call(0x100022c8,CTX,COUNT,PTR,STATUS)==0x3f0 and u32(COUNT)==0 and u32(PTR)==0 and bytes(cpu.mem_read(STATUS,8))==bytes(8))
reset();w32(CTX+0xec,1);check('mixed sample/frame mode refuses untouched outputs',call(0x100022c8,CTX,COUNT,PTR,STATUS)==0x3f0 and u32(COUNT)==0xabcdef and u32(PTR)==0xabcdef)
reset();check('null GetFrame context refused',call(0x100022c8,0,COUNT,PTR,STATUS)==0x3e9)
reset();check('null ReturnFrame context refused',call(0x10002578,0,DATA)==0x3e9)
for present in (0,1):
 reset();chain=True;w32(CTX+0xac+20,present);check('actual HasFrame queue state '+str(present),call(0x41484,TOKEN)==bool(present))
reset();chain=True;call(0x4143c,TOKEN,PTR,COUNT)
check('foreign return never requeues driver buffer',call(0x41468,TOKEN,DATA+2)==1 and u32(CTX+0xd0)==HEADER and not any(e[0]=='add-buffer' for e in events))
reset();chain=True;call(0x4143c,TOKEN,PTR,COUNT);wave_error=1
check('failed driver requeue retains borrowed header',call(0x41468,TOKEN,DATA)==1 and u32(CTX+0xd0)==HEADER and u32(CTX+0xf0)==5 and u32(CTX+0x60)==1)
for timed_out in (False,True):
 reset();timeout=timed_out;check('frame wait result '+str(timed_out),call(0x100022c8,CTX,COUNT,PTR,STATUS)==0)
 check('bounded GetFrame restart waits '+str(timed_out),[e for e in events if e[0] in ('restart-stop','sleep','restart-start')]==([('restart-stop',CTX),('sleep',200),('restart-start',CTX)] if timed_out else []) and ('wait',37,300) in events and (('wait',37,2000) in events)==timed_out)
reset();w32(CTX+0xac+20,0);check('empty queue returns no frame and status four',call(0x100022c8,CTX,COUNT,PTR,STATUS)==0x3f1 and u32(COUNT)==0 and u32(PTR)==0 and u32(STATUS)==4)
report={'passed':True,'caseCount':len(cases),'cases':cases,'originals':identity,
 'scope':'Original ARM voice input callbacks, DLL default-open wrapper, frame acquisition, queue helpers, transparent processing path, availability and return ownership. Fixture OS/event/wave APIs, lifecycle calls, divide helper and UI messages. No native microphone, nontransparent input processing, recognition or physical readiness evidence.',
 'validatorSHA256':hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),'physicalHardwareTested':False,'nativeSpeechEngineInitialized':False}
(HERE/'speech-input-contract-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','caseCount','scope')},indent=2))
