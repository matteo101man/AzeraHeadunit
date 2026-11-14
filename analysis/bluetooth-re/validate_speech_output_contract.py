"""Original ARM voice/output semantics; fixture OS, heap and queue boundaries only."""
from pathlib import Path
import hashlib,json,struct,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import *
voice=ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/HGAVoiceHandler.exe'
audio=voice.parent/'audioout.dll'
cpu=Uc(UC_ARCH_ARM,UC_MODE_ARM)
identity={}
for path in (voice,audio):
 pe=pefile.PE(str(path));image=pe.get_memory_mapped_image();base=pe.OPTIONAL_HEADER.ImageBase
 cpu.mem_map(base,(len(image)+4095)&~4095);cpu.mem_write(base,image)
 identity[path.name]={'sha256':hashlib.sha256(path.read_bytes()).hexdigest(),'machine':hex(pe.FILE_HEADER.Machine),'imageBase':hex(base)}
cpu.mem_map(0x700000,0x30000)
regs=(UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)
CTX=0x700000;TOKEN=0x700200;DLL=0x700300;INPUT=0x704000;HEADER=0x70e000;ALLOC=0x710000;OUT=0x700500
events=[];fault='';wait_index=1;queue_size=0;queue_head=0;cleanup_stub=True;chain=False;dll_result=0;dll_state=0
def u32(p):return struct.unpack('<I',cpu.mem_read(p,4))[0]
def write32(p,n):cpu.mem_write(p,struct.pack('<I',n&0xffffffff))
def hook(u,pc,size,unused):
 global queue_head
 a,b,c,d=[u.reg_read(r) for r in regs];result=0
 if pc==0x49024:
  events.append(('put-count',u32(b)))
  if chain:u.reg_write(UC_ARM_REG_PC,0x10001488);return
  write32(d,dll_state);write32(d+4,0);result=dll_result
 elif pc==0x48fe4:events.append(('open',a,b,c));write32(c,DLL);result=1 if fault=='open' else 0
 elif pc==0x48fd4:events.append(('start',a));result=1 if fault=='start' else 0
 elif pc==0x48ff4:events.append(('close',a));result=1 if fault=='close' else 0
 elif pc==0x49004:events.append(('stop',a));result=1 if fault=='stop' else 0
 elif pc==0x49014:events.append(('break',a));result=1 if fault=='break' else 0
 elif pc==0x1000205c:events.append(('wait-multiple',a,tuple(struct.unpack('<2I',u.mem_read(b,8))),c,d));result=wait_index
 elif pc==0x1000204c:events.append(('wave-reset',a));result=1 if fault=='reset' else 0
 elif pc==0x10001f9c:events.append(('lock',a))
 elif pc==0x10001f7c:events.append(('unlock',a))
 elif pc==0x10001f8c:events.append(('event',a,b))
 elif pc==0x1000208c:events.append(('calloc',a,b));u.mem_write(HEADER,bytes(32));result=0 if fault=='calloc' else HEADER
 elif pc==0x10001fdc:events.append(('malloc',a));result=0 if fault=='malloc' else ALLOC
 elif pc==0x1000209c:events.append(('copy',a,b,c));u.mem_write(a,bytes(u.mem_read(b,c)));result=a
 elif pc==0x1000207c:events.append(('prepare',a,b,c,u32(b+4)));result=1 if fault=='prepare' else 0
 elif pc==0x1000206c:events.append(('write',a,b,c,u32(b+4)));result=1 if fault=='write' else 0
 elif pc==0x10001e68:events.append(('enqueue',a,b));result=5 if fault=='enqueue' else 0
 elif pc==0x10001e54:result=queue_size
 elif pc==0x1000130c:
  if not cleanup_stub:return
  events.append(('cleanup',a))
 elif pc==0x1000203c:events.append(('wait-single',a,b));result=0
 elif pc==0x10001db8:result=queue_head>=queue_size
 elif pc==0x10001e18:result=HEADER+64*queue_head
 elif pc==0x1000202c:events.append(('unprepare',a,b,c));result=1 if fault=='unprepare' else 0
 elif pc==0x10001fec:events.append(('free',a))
 elif pc==0x10001ea0:events.append(('pop',a));queue_head+=1
 else:return
 u.reg_write(UC_ARM_REG_R0,result);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
cpu.hook_add(UC_HOOK_CODE,hook)
def reset():
 global fault,wait_index,queue_size,queue_head,cleanup_stub,chain,dll_result,dll_state
 events.clear();fault='';wait_index=1;queue_size=queue_head=0;cleanup_stub=True;chain=False;dll_result=dll_state=0
 cpu.mem_write(CTX,bytes(0x158));write32(0x7463c,CTX);write32(0x74640,0);write32(TOKEN,DLL)
 cpu.mem_write(DLL,struct.pack('<13I',77,0,88,99,44,55,66,0,0,0,0,0,0));cpu.mem_write(OUT,bytes(8))
def call(pc,*args):
 for r,v in zip(regs,args):cpu.reg_write(r,v&0xffffffff)
 cpu.reg_write(UC_ARM_REG_SP,0x72f000);cpu.reg_write(UC_ARM_REG_LR,0x72fff0);cpu.emu_start(pc,0x72fff0,count=1000000)
 assert cpu.reg_read(UC_ARM_REG_PC)==0x72fff0,('incomplete original ARM',hex(pc),hex(cpu.reg_read(UC_ARM_REG_PC)))
 return cpu.reg_read(UC_ARM_REG_R0)
cases=[]
def check(name,ok):
 assert ok,(name,events);cases.append(name)
observations=[]
for samples in (0,1,4,10,400,511,512,4096,8192):
 for prefix in (0,samples//2,samples):
  reset();chain=True;raw=bytes([17])*prefix+bytes(max(2*samples-prefix,0));cpu.mem_write(INPUT,raw)
  expected=min(samples,((prefix>>2)+100)*4)
  check('voice callback returns success '+str((samples,prefix)),call(0x4121c,TOKEN,INPUT,samples)==0)
  check('original silence prefix formula '+str((samples,prefix)),('put-count',expected) in events)
  copied=[e for e in events if e[0]=='copy']
  check('original sample to byte conversion '+str((samples,prefix)),(not copied if not expected else copied==[('copy',ALLOC,INPUT,2*expected)] and bytes(cpu.mem_read(ALLOC,2*expected))==raw[:2*expected]))
  if samples in (512,8192):observations.append({'requestedSamples':samples,'nonzeroBytesInScannedPrefix':prefix,'submittedSamples':expected,'waveBytes':expected*2})
reset();chain=True;write32(CTX+0x2c,1);check('suppressed voice never calls output DLL',call(0x4121c,TOKEN,INPUT,512)==0 and not events)
reset();write32(0x7463c,0);check('absent root does not suppress output',call(0x4121c,TOKEN,INPUT,4)==0 and events==[('put-count',4)])
for result,state in ((0,0),(0x3fc,0),(5,1),(5,0),(5,2)):
 reset();dll_result=result;dll_state=state
 expected=1 if result and result!=0x3fc and state not in (0,1) else 0
 check('voice output error policy '+str((result,state)),call(0x4121c,TOKEN,INPUT,4)==expected and any(e[0]=='stop' for e in events)==bool(result and (result==0x3fc or state==1)))
for error in ('','open','start'):
 reset();fault=error;check('voice open sequence '+error,call(0x41138,TOKEN)==bool(error) and events[0]==('open',1,22000,TOKEN) and len(events)==(1 if error=='open' else 2) and u32(CTX+0x24)==(not error))
for error in ('','stop','close'):
 reset();fault=error;write32(CTX+0x24,1);check('voice close sequencing '+error,call(0x41190,TOKEN)==bool(error) and events[0]==('stop',DLL) and u32(CTX+0x24)==(error=='stop'))
for active in (0,1):
 for error in ('','break'):
  reset();fault=error;write32(CTX+0x24,active);check('voice break gating '+str((active,error)),call(0x411dc,TOKEN)==bool(active and error) and bool(events)==bool(active))
for entry in (0x41128,0x41130,0x41214):
 reset();check('voice noop '+hex(entry),call(entry)==0 and not events)
for error,expected in (('calloc',0x3ea),('malloc',0x3ea),('prepare',1),('enqueue',5),('write',1)):
 reset();fault=error;write32(OUT,4);check('DLL allocation/driver error '+error,call(0x10001488,DLL,OUT,INPUT,OUT+4)==expected)
 if error in ('prepare','write'):check('factory does not clean failed driver ownership '+error,not any(e[0] in ('free','unprepare') for e in events))
for wait,broken,expected in ((0,1,0),(0,0,0x3f5),(1,1,0),(0xffffffff,0,0x3f5)):
 reset();wait_index=wait;write32(DLL+0x30,broken);write32(OUT,4)
 check('DLL wait/break branch '+str((wait,broken)),call(0x10001488,DLL,OUT,INPUT,OUT+4)==expected and events[0]==('wait-multiple',2,(55,66),0,0xffffffff))
reset();queue_size=21;write32(OUT,4);call(0x10001488,DLL,OUT,INPUT,OUT+4);check('factory queue backpressure at greater than twenty',('event',66,2) in events)
reset();write32(DLL+0x30,1);check('DLL start resets interruption flag',call(0x100012b0,DLL)==0 and u32(DLL+0x30)==0 and [e for e in events if e[0]=='event']==[('event',55,2),('event',44,3),('event',66,3)])
reset();check('DLL break marks interrupted and signals waiter',call(0x100013a4,DLL)==0 and u32(DLL+0x30)==1 and ('event',55,3) in events)
for wait in (0,1,0xffffffff):
 reset();wait_index=wait;check('DLL stop infinite waits '+str(wait),call(0x100013e0,DLL)==(0x3f5 if wait==0xffffffff else 0) and events[0]==('wait-multiple',2,(44,55),0,0xffffffff) and any(e[0]=='wait-single' for e in events)==(wait==1))
for error in ('','unprepare'):
 reset();cleanup_stub=False;fault=error;queue_size=2
 for i in range(2):write32(HEADER+64*i,ALLOC+64*i)
 call(0x1000130c,DLL)
 check('cleanup frees only after successful unprepare '+error,[e for e in events if e[0]=='free']==([] if error else [('free',ALLOC),('free',HEADER),('free',ALLOC+64),('free',HEADER+64)]))
 check('cleanup stops on failed unprepare '+error,queue_head==(0 if error else 2))
report={'passed':True,'caseCount':len(cases),'cases':cases,'originals':identity,'observations':observations,
 'scope':'Original VoiceHandler ARM callbacks and audioout DLL instructions executed with fixture OS, heap and queue calls. No real driver execution, live speech synthesis, microphone, audio arbitration or physical readiness evidence.',
 'validatorSHA256':hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),'physicalHardwareTested':False,'nativeSpeechEngineInitialized':False}
(HERE/'speech-output-contract-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','caseCount','observations','scope')},indent=2))
