"""Recover non-navigation prompt rules and execute the original ARM dialogue policy."""
from pathlib import Path
import hashlib,json,struct,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import *
path=ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/HGAVoiceHandler.exe'
pe=pefile.PE(str(path));data=pe.get_memory_mapped_image();base=pe.OPTIONAL_HEADER.ImageBase
cpu=Uc(UC_ARCH_ARM,UC_MODE_ARM);cpu.mem_map(base,(len(data)+4095)&~4095);cpu.mem_write(base,data);cpu.mem_map(0x700000,0x40000)
CTX=0x700000;DIALOG=0x701000;PROMPT=0x702000;STOP=0x73fff0;events=[]
regs=(UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)
def u32(a):return struct.unpack('<I',bytes(cpu.mem_read(a,4)))[0]
def put(a,v):cpu.mem_write(a,struct.pack('<I',v&0xffffffff))
def string(a):
 if not a:return None
 out=bytearray()
 for i in range(512):
  c=bytes(cpu.mem_read(a+i,1))[0]
  if not c:return out.decode('ascii')
  out.append(c)
 raise AssertionError('unbounded original string')
rows=[]
for i in range(43):
 ptrs=struct.unpack_from('<4I',data,0x57058-base+i*16)
 if not ptrs[0]:assert i==42;break
 rows.append([string(p) for p in ptrs])
assert len(rows)==42 and all(all(s is not None for s in row) for row in rows)
def hook(u,pc,size,_):
 a,b,c,d=(u.reg_read(r) for r in regs)
 if pc==0x494ec:result=(string(a)>string(b))-(string(a)<string(b))
 elif pc==0x49908:
  x=string(a).encode()[:c];y=string(b).encode()[:c];result=(x>y)-(x<y)
 elif pc==0x49348:result=len(string(a))
 elif pc==0x41a34:events.append(string(b));assert c==0;result=0
 else:return
 u.reg_write(UC_ARM_REG_R0,result&0xffffffff);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
cpu.hook_add(UC_HOOK_CODE,hook)
def call(dialogue,prompt):
 for addr,s in ((DIALOG,dialogue),(PROMPT,prompt)):
  if s is not None:cpu.mem_write(addr,s.encode()+b'\0')
 for r,v in zip(regs,(CTX,DIALOG if dialogue is not None else 0,PROMPT if prompt is not None else 0,0)):cpu.reg_write(r,v)
 cpu.reg_write(UC_ARM_REG_SP,0x73f000);cpu.reg_write(UC_ARM_REG_LR,STOP);cpu.emu_start(0x414c0,STOP,count=100000)
 assert cpu.reg_read(UC_ARM_REG_PC)==STOP
scenarios=[]
for engine in (0,1):
 for index,row in enumerate(rows):
  dialogue=row[2] or 'DialogDialNumber'
  steps=[[dialogue,row[0]+'tail']]
  if row[1]:steps += [[dialogue,row[1]+'tail'],[dialogue,row[1]+'tail']]
  scenarios.append({'name':'rule '+str(index)+' engine '+str(engine),'engineAvailable':engine,'steps':steps})
scenarios += [
 {'name':'dial correction','engineAvailable':1,'steps':[['DialogDialNumber','<please_continue(d.block)>'],['DialogDialNumber','<not_matched>'],['DialogDialNumber','<number_please>'],['DialogDialNumber','<number_please>']]},
 {'name':'dial correction cleared by other dialogue','engineAvailable':1,'steps':[['DialogDialNumber','<please_continue(d.block)>'],['DialogOther','<not_matched>'],['DialogDialNumber','<number_please>']]},
 {'name':'delayed training broken by unrelated Dialog prompt','engineAvailable':1,'steps':[['DialogTraining','<beep>'],['DialogOther','<unmatched>'],['DialogTraining','<train(d.utterance[x++])>']]},
 {'name':'delayed training survives non-Dialog prompt','engineAvailable':1,'steps':[['DialogTraining','<beep>'],['Other','<unmatched>'],['DialogTraining','<train(d.utterance[x++])>']]},
 {'name':'null inputs','engineAvailable':1,'steps':[[None,'<connect>'],['DialogDialNumber',None]]},
 {'name':'non-Dialog ignores trigger','engineAvailable':1,'steps':[['Other','<connect>'],['DialogDialNumber','<connect>']]},
]
count=0
for scenario in scenarios:
 cpu.mem_write(CTX,bytes(0x158));put(0x7463c,CTX);put(CTX+4,scenario['engineAvailable']);put(CTX+0x2c,1);put(0x57308,0xffffffff);put(0x745c8,0)
 observations=[]
 for dialogue,prompt in scenario['steps']:
  events.clear();call(dialogue,prompt);observations.append({'events':list(events),'pending':u32(0x57308),'continuation':u32(0x745c8),'suppressed':u32(CTX+0x2c)});count+=1
 scenario['observations']=observations
# Explicit semantic checks supplement recordings used for differential replay.
assert scenarios[0]['observations'][0]['events']==[]
assert scenarios[42]['observations'][0]['events']==['>TRAINING_WORD<']
assert scenarios[-6]['observations'][2]['events']==['>correction<']
assert scenarios[-3]['observations'][2]['events']==['>TRAINING_WORD<']
header='/* Recovered HGAVoiceHandler 0x57058 table; see original contract report. */\n'
header+='static const char*const gm_dialogue_rules[42][4]={\n'
header+=''.join(' {'+','.join(json.dumps(s) for s in row)+'},\n' for row in rows)+'};\n'
target=ROOT/'usb-sky-menu/source-replacement/runtime/speech-dialogue-table.h'
target.write_text(header)
report={'passed':True,'caseCount':count,'scenarios':scenarios,'rules':rows,'originalSHA256':hashlib.sha256(path.read_bytes()).hexdigest(),
 'tableSHA256':hashlib.sha256(target.read_bytes()).hexdigest(),'producerSHA256':hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
 'scope':'Original 0x414c0 ARM prompt state machine and 42 recovered phone/training rules. String helpers and event sink are fixtures. No native speech SDK, controller delivery or physical proof.',
 'physicalHardwareTested':False,'speechEngineInitialized':False}
(HERE/'speech-dialogue-contract-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','caseCount','scope')},indent=2))
