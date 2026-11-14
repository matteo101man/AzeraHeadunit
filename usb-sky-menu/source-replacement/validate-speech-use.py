"""Compiled ARM TTS sound-use scheduler and OEM worker retry comparison.
No speech rendering or physical sound authority is claimed.
"""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
import pefile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
BUILD=HERE/'build/speech-use-tests';BUILD.mkdir(parents=True,exist_ok=True)
(BUILD/'harness.c').write_text('#include "../../runtime/speech-use.c"\nGM_SPEECH_USE state;GM_U8 packet[258];GM_U32 count,ticket;\nvoid Entry(void){gm_speech_reset(&state);}\nGM_U32 Begin(GM_U32 now){return gm_speech_begin(&state,now);}\nGM_U32 End(GM_U32 now){return gm_speech_end(&state,now);}\nGM_U32 Next(GM_U32 now){return gm_speech_next(&state,now,packet,&count,&ticket);}\nGM_U32 Written(GM_U32 result,GM_U32 actual,GM_U32 error,GM_U32 now){return gm_speech_written(&state,state.epoch,ticket,result,actual,error,now);}\nGM_U32 Stale(GM_U32 epoch,GM_U32 id,GM_U32 now){return gm_speech_written(&state,epoch,id,GM_SUBMITTED,4,0,now);}\nGM_U32 Receive(GM_U32 n,GM_U32 trusted,GM_U32 now){return gm_speech_receive(&state,packet,n,trusted,now);}\nvoid Tick(GM_U32 now){gm_speech_tick(&state,now);}\nvoid Disconnect(void){gm_speech_disconnect(&state);}\nvoid MaxEpoch(void){state.epoch=0xffffffffu;state.cause_error=99;}\n')
(BUILD/'layout.ld').write_text('ENTRY(Entry)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
def run(args):
 r=subprocess.run(args,capture_output=True,text=True)
 if r.returncode:raise RuntimeError(r.stdout+r.stderr)
run([str(zig),'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O0','-ffreestanding','-fno-builtin','-c',str(BUILD/'harness.c'),'-o',str(BUILD/'harness.o')])
run([str(zig),'build-exe',str(BUILD/'harness.o'),'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',str(BUILD/'layout.ld'),'-fentry=Entry','-femit-bin='+str(BUILD/'harness.elf')])
with (BUILD/'harness.elf').open('rb') as f:
 elf=ELFFile(f);sections=[(s['sh_addr'],s.data()) for s in elf.iter_sections() if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS'];symbols={s.name:s['st_value'] for s in elf.get_section_by_name('.symtab').iter_symbols()}
cpu=Uc(UC_ARCH_ARM,UC_MODE_ARM);cpu.mem_map(0x10000,0x80000);cpu.mem_map(0x700000,0x20000)
for a,data in sections:cpu.mem_write(a,data)
regs=(UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)
def call(name,*args):
 for reg,arg in zip(regs,args):cpu.reg_write(reg,arg&0xffffffff)
 cpu.reg_write(UC_ARM_REG_SP,0x71fff0);cpu.reg_write(UC_ARM_REG_LR,0x8fff0)
 cpu.emu_start(symbols[name],0x8fff0,count=500000);return cpu.reg_read(UC_ARM_REG_R0)
def data(name,n):return bytes(cpu.mem_read(symbols[name],n))

cases=[]
def check(name,ok):
 if not ok:raise AssertionError(name)
 cases.append(name)
def state():return struct.unpack('<14I',data('state',56))
def ack(action,now,trusted=1):
 cpu.mem_write(symbols['packet'],bytes((0xd0,1,0x12 if action==2 else 0x13)))
 return call('Receive',3,trusted,now)
def submit(now):
 check('request available '+str(len(cases)),call('Next',now)==0)
 p=data('packet',4)
 check('exact four-byte write '+str(len(cases)),call('Written',5,4,0,now)==0)
 return p

# Execute the complete original worker with an empty navigation body. OS wait,
# log, mutex/heap, transport and Nuance configuration callback are fixtures.
# Its request construction, loops and flag tests execute unchanged.
voice=ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/HGAVoiceHandler.exe'
pe=pefile.PE(str(voice));base=pe.OPTIONAL_HEADER.ImageBase;image=pe.get_memory_mapped_image()
vh=Uc(UC_ARCH_ARM,UC_MODE_ARM);vh.mem_map(base,(len(image)+4095)&~4095);vh.mem_write(base,image);vh.mem_map(0x700000,0x100000)
APP=0x700000;BODY=0x730000;CALLBACK=0x750000
packets=[];waits=[];events=[];attempts={2:0,3:0};schedule={2:0,3:0}
def wr(address,value):vh.mem_write(address,struct.pack('<I',value))
def rd(address):return struct.unpack('<I',vh.mem_read(address,4))[0]
def hook(u,pc,size,unused):
 if pc==0x49338:
  dst,value,n=[u.reg_read(r) for r in regs[:3]];u.mem_write(dst,bytes([value&255])*n);u.reg_write(UC_ARM_REG_R0,dst)
 elif pc==0x48cf4:
  events.append((u.reg_read(UC_ARM_REG_R0),u.reg_read(UC_ARM_REG_R1)));u.reg_write(UC_ARM_REG_R0,1)
 elif pc==0x11994:
  p,n=u.reg_read(UC_ARM_REG_R1),u.reg_read(UC_ARM_REG_R2)
  packet=bytes(u.mem_read(p,n));packets.append(packet);attempts[packet[3]]+=1
  u.reg_write(UC_ARM_REG_R0,1)
 elif pc==0x48d54:
  handle,timeout=u.reg_read(UC_ARM_REG_R0),u.reg_read(UC_ARM_REG_R1)
  if handle in (12,13):
   action=2 if handle==12 else 3;waits.append((action,timeout))
   granted=schedule[action]>0 and attempts[action]>=schedule[action]
   if granted:wr(APP+0x46c,rd(APP+0x46c)|(4 if action==2 else 8))
   u.reg_write(UC_ARM_REG_R0,0 if granted else 258)
  else:u.reg_write(UC_ARM_REG_R0,0)
 elif pc in (0x48d44,0x48d74,0x48d64,0x48db4,0x48da4,0x49444,0x3d2f8,CALLBACK):u.reg_write(UC_ARM_REG_R0,0)
 else:return
 u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
vh.hook_add(UC_HOOK_CODE,hook)
def original(start,end):
 packets.clear();waits.clear();attempts.update({2:0,3:0});schedule.update({2:start,3:end})
 vh.mem_write(APP,bytes(0x20000));vh.mem_write(BODY,bytes(2792))
 for offset,value in ((0x1c,11),(0x4b4,12),(0x4b8,13),(0x11f9c,BODY),(0xf4c,CALLBACK),(0xf74,0x740000)):
  wr(APP+offset,value)
 wr(0x740004,0x740100);wr(0x740100,0)
 vh.reg_write(UC_ARM_REG_R0,APP);vh.reg_write(UC_ARM_REG_SP,0x7eef00);vh.reg_write(UC_ARM_REG_LR,0x7efff0)
 vh.emu_start(0x31258,0x7efff0,count=500000)
 check('original worker returns '+str(start)+':'+str(end),vh.reg_read(UC_ARM_REG_PC)==0x7efff0)
 return list(packets),list(waits),vh.reg_read(UC_ARM_REG_R0)
for start in range(4):
 for end in range(4):
  oem,owaits,result=original(start,end)
  check(f'original retry/wait contract {start}:{end}',oem==[b'\xd0\x02\xfd\x02']*(start or 3)+[b'\xd0\x02\xfd\x03']*(end or 3) and owaits==[(2,1000)]*(start or 3)+[(3,1000)]*(end or 3) and result==(0 if end else 0xd003))
  call('Entry');check('begin accepted',call('Begin',0)==1);sent=[];now=0
  for action,limit in ((2,start),(3,end)):
   if action==3:check('cleanup permitted after success or unknown',call('End',now)==1)
   for attempt in range(1,(limit or 3)+1):
    sent.append(submit(now))
    if limit and attempt==limit:check('matching event accepted',ack(action,now+1)==0)
    else:call('Tick',now+1000)
    now+=1000
   check('scheduler terminal phase',state()[0]==((2 if action==2 else 4) if limit else 5))
  check(f'production bytes match original worker {start}:{end}',sent==oem)

# Execute the original COPYDATA receiver's event branches rather than deriving
# acknowledgment semantics from strings. Extra event payload is opaque there.
for action in (2,3):
 for n in (3,4,7,257):
  packet=bytes((0xd0,n-2,0x12 if action==2 else 0x13))+bytes([0xa5])*(n-3)
  vh.mem_write(APP,bytes(0x20000));wr(APP+0x4b4,12);wr(APP+0x4b8,13)
  vh.mem_write(0x740000,struct.pack('<3I',0,n,0x741000));vh.mem_write(0x741000,packet);events.clear()
  for reg,value in zip(regs,(APP,0,0,0x740000)):vh.reg_write(reg,value)
  vh.reg_write(UC_ARM_REG_SP,0x7eef00);vh.reg_write(UC_ARM_REG_LR,0x7efff0)
  vh.emu_start(0x33f58,0x7efff0,count=500000)
  check(f'original sound event branch {action}:{n}',vh.reg_read(UC_ARM_REG_PC)==0x7efff0 and rd(APP+0x46c)==(4 if action==2 else 8) and events==[(12 if action==2 else 13,3)])
  call('Entry');call('Begin',0);submit(0);ack(2,1)
  if action==3:call('End',2);submit(2)
  else:call('Entry');call('Begin',0);submit(0)
  cpu.mem_write(symbols['packet'],packet)
  check(f'production event branch {action}:{n}',call('Receive',n,1,3)==0 and state()[0]==(2 if action==2 else 4))

# Event-before-write completion is buffered; a failed write cannot grant use.
for actual,result,error in ((4,5,0),(3,5,0),(0,7,31)):
 call('Entry');call('Begin',0);call('Next',0);check('early event buffered',ack(2,1)==0 and state()[0]==1)
 check('early event respects write outcome',call('Written',result,actual,error,2)==(0 if actual==4 else 7) and state()[0]==(2 if actual==4 else 5))
 check('no duplicate request after outcome',call('Next',3)==2)
call('Entry');call('Begin',0);submit(0);call('Tick',1000)
check('late event between retries retains submission',ack(2,1001)==0 and state()[0]==2 and call('Next',1001)==2)
call('Entry');call('Begin',0);submit(0);call('Next',1000);ack(2,1001)
check('late event during retry awaits transport completion',state()[0]==1)
check('retry short write makes buffered event unknown',call('Written',5,2,0,1002)==7 and state()[0]==5)
call('Entry');call('Begin',0)
check('unsolicited event cannot grant',ack(2,0)==2 and state()[0]==1)
call('Next',0);before=data('state',56)
check('untrusted event rejected without mutation',ack(2,1,0)==8 and data('state',56)==before)
for packet in (b'\xd0\x00\x12',b'\xd0\x02\x12',b'\xe0\x01\x12',b'\xd0\x01\x13'):
 cpu.mem_write(symbols['packet'],packet);before=data('state',56)
 check('malformed or wrong event no grant '+packet.hex(),call('Receive',len(packet),1,1) in (2,3) and data('state',56)==before)
check('stale epoch completion rejected',call('Stale',99,1,1)==8 and data('state',56)==before)
check('stale ticket completion rejected',call('Stale',1,99,1)==8 and data('state',56)==before)
call('Tick',6000);check('transport stall deadline unknown',state()[0]==5 and state()[9]==1460)
call('Disconnect');before=data('state',56)
check('disconnected unknown cannot attempt release',call('End',6001)==2 and data('state',56)==before)
call('Entry');call('Begin',0);call('Next',0);call('Written',7,0,31,1)
check('uncertain acquire is not automatically retried',state()[0]==5 and state()[10]==31 and call('Next',2)==2)
check('explicit cleanup retains cause',call('End',2)==1 and state()[10]==31)
submit(2);ack(3,3)
check('confirmed release retains uncertain acquire evidence',state()[0]==4 and state()[10]==31)
check('new acquisition clears prior cause only after admission',call('Begin',4)==1 and state()[10]==0)
for phase in ('idle','unsent','inflight','granted','released'):
 call('Entry')
 if phase!='idle':call('Begin',0)
 if phase in ('inflight','granted','released'):call('Next',0)
 if phase in ('granted','released'):call('Written',5,4,0,0);ack(2,1)
 if phase=='released':call('End',2);submit(2);ack(3,3)
 call('Disconnect');before=data('state',56)
 check('disconnect prevents all new writes '+phase,call('Next',10)==2 and call('End',10) in (2,4) and data('state',56)==before and state()[13]==1 and state()[3]==0)
call('Entry');call('MaxEpoch');before=data('state',56)
check('epoch wrap refusal immutable',call('Begin',0)==8 and data('state',56)==before)
call('Entry');call('Begin',0xfffffe00);submit(0xfffffe00);call('Tick',0x1e7)
check('tick wrap before response deadline',state()[0]==1 and state()[5]==1)
call('Tick',0x1e8);check('tick wrap reaches one-second wait',state()[0]==1 and state()[5]==0)
report={'passed':True,'compiledARM':True,'caseCount':len(cases),'cases':cases,
 'scope':'Original complete HGAVoiceHandler TTS worker executes with empty navigation body, plus original D0:12/13 COPYDATA receiver branches. OS waits/events, transport, log/heap/mutex, CRT memset and Nuance configuration are fixtures. Production ARM packet/retry transitions and faults tested. No speech synthesis or physical arbitration proof.',
 'speechUseSHA256':hashlib.sha256((HERE/'runtime/speech-use.c').read_bytes()).hexdigest(),'speechUseHeaderSHA256':hashlib.sha256((HERE/'runtime/speech-use.h').read_bytes()).hexdigest(),
 'validatorSHA256':hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),'protocolSHA256':hashlib.sha256((HERE/'runtime/protocol.h').read_bytes()).hexdigest(),'originalVoiceSHA256':hashlib.sha256(voice.read_bytes()).hexdigest(),
 'physicalHardwareTested':False,'speechSynthesisImplemented':False,'controllerIntegrated':False}
(HERE.parent/'GMarket-replacement-v1-candidate/speech-use-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','compiledARM','caseCount','scope')},indent=2))
