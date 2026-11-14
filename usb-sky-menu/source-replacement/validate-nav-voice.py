"""Differential ARM test of the recovered bootstrap against original UComH code.
The OEM packet accessors execute unchanged. Only OS/log/output/next-state entry
boundaries are stubbed; this does not test the physical MIM device or full boot.
"""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
import pefile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
BUILD=HERE/'build/nav-voice-tests';BUILD.mkdir(parents=True,exist_ok=True)
(BUILD/'harness.c').write_text('#include "../../runtime/nav-voice.c"\nGM_NAV_VOICE state;GM_NAV_VOICE_REQUEST output;GM_U8 frame[GM_NAV_VOICE_FRAME+1];\nvoid Entry(void){gm_nav_voice_reset(&state,1);}\nGM_U32 Admit(GM_U32 tag,GM_U32 n,int trusted){return gm_nav_voice_admit(&state,tag,frame,n,trusted);}\nGM_U32 Take(void){return gm_nav_voice_take(&state,&output);}\nvoid Disconnect(void){gm_nav_voice_disconnect(&state);}\nGM_U32 Size(void){return sizeof state;}\nvoid MaxSequence(void){state.sequence=0xffffffffu;}\n')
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
nav=ROOT/'My Device/DiskA/application/NAVI/HMA2Navi.exe'
voice=ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/HGAVoiceHandler.exe'
def original(path):
 pe=pefile.PE(str(path));base=pe.OPTIONAL_HEADER.ImageBase;image=pe.get_memory_mapped_image();u=Uc(UC_ARCH_ARM,UC_MODE_ARM);u.mem_map(base,(len(image)+4095)&~4095);u.mem_write(base,image);u.mem_map(0x700000,0x100000);return u
navi=original(nav);vh=original(voice);APP=0x700000;CONFIG=0x710000;SOURCE=0x730000;WRAPPER=0x740000
frames=[];allow=1;available=1;blocked=0

def return_to_caller(u):u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
def nav_hook(u,pc,size,unused):
 if pc in (0xcfba0,0xcfc58):
  dst,a,n=[u.reg_read(r) for r in regs[:3]]
  
  try:u.mem_write(dst,bytes([a&255])*n if pc==0xcfba0 else bytes(u.mem_read(a,n)))
  except Exception as e:raise RuntimeError(f'copy pc={pc:x} dst={dst:x} src={a:x} size={n:x} lr={u.reg_read(UC_ARM_REG_LR):x}') from e
  u.reg_write(UC_ARM_REG_R0,dst)
 elif pc==0x1bf0c:u.reg_write(UC_ARM_REG_R0,APP)
 elif pc==0x5abac:u.reg_write(UC_ARM_REG_R0,blocked)
 elif pc in (0x29b70,0x11008,0xcfbb0,0x232524,0x232520):pass
 elif pc==0x2a088:u.reg_write(UC_ARM_REG_R0,allow)
 elif pc==0xcf524:
  address=u.reg_read(UC_ARM_REG_R0);label=bytes(u.mem_read(address,40)).decode('utf-16le').split('\0')[0]
  assert label=='VoiceHandlerClass';u.reg_write(UC_ARM_REG_R0,123 if available else 0)
 elif pc==0xcf514:
  assert u.reg_read(UC_ARM_REG_R0)==123 and u.reg_read(UC_ARM_REG_R1)==0x4a and u.reg_read(UC_ARM_REG_R2)==0
  tag,n,p=struct.unpack('<3I',u.mem_read(u.reg_read(UC_ARM_REG_R3),12));frames.append((tag,bytes(u.mem_read(p,n))));u.reg_write(UC_ARM_REG_R0,1)
 else:return
 return_to_caller(u)
navi.hook_add(UC_HOOK_CODE,nav_hook)
# osapi mutex functions are imported through IAT, so replace only those APIs.
for slot,stub in ((0x232524,0x750000),(0x232520,0x750004)):
 navi.mem_write(slot,struct.pack('<I',stub));navi.mem_write(stub,bytes.fromhex('0ef0a0e1'))

def original_call(u,fn,*args):
 for reg,arg in zip(regs,args):u.reg_write(reg,arg)
 u.reg_write(UC_ARM_REG_SP,0x7eef00);u.reg_write(UC_ARM_REG_LR,0x7efff0)
 u.emu_start(fn,0x7efff0,count=500000)
 assert u.reg_read(UC_ARM_REG_PC)==0x7efff0

def sender(fn,body,enabled=1):
 navi.mem_write(APP,bytes(64));navi.mem_write(APP+8,struct.pack('<4I',enabled,0x760000,0,CONFIG));navi.mem_write(CONFIG+0x7740,body);frames.clear()
 original_call(navi,fn,APP if fn==0x1ff4c else WRAPPER);return list(frames)

def voice_hook(u,pc,size,unused):
 if pc==0x4949c:
  dst,src,n=[u.reg_read(r) for r in regs[:3]];u.mem_write(dst,bytes(u.mem_read(src,n)));u.reg_write(UC_ARM_REG_R0,dst)
 elif pc in (0x48d74,0x48d64,0x3d2f8):pass
 else:return
 return_to_caller(u)
vh.hook_add(UC_HOOK_CODE,voice_hook)

def pending(action,body=None):
 if body is not None:vh.mem_write(SOURCE,body)
 original_call(vh,0x30fa0,APP,APP,SOURCE if body is not None else 0,action);return vh.reg_read(UC_ARM_REG_R0)
cases=[]
def check(name,ok):
 if not ok:raise AssertionError(name)
 cases.append(name)
patterns=[bytes(2792),bytes([255])*2792,bytes(i%256 for i in range(2792)),bytes((i*37+19)&255 for i in range(2792))]
for fn in (0x1ff4c,0x49d34):
 for i,body in enumerate(patterns):
  sent=sender(fn,body);check(f'original navigation frame {fn:x}:{i}',sent==[(0,b'\x60\x00\xfc\xb1'+body)])
  call('Entry');cpu.mem_write(symbols['frame'],sent[0][1]);check(f'production frame admitted {fn:x}:{i}',call('Admit',0,2796,1)==1)
  cpu.mem_write(symbols['frame'],bytes(2796));check(f'copied request independent of sender {fn:x}:{i}',call('Take')==0 and data('output',2800)==struct.pack('<2I',1,1)+body)
  check(f'no automatic repeated speech request {fn:x}:{i}',call('Take')==2)
for fn in (0x1ff4c,0x49d34):
 check('sound disabled suppresses request '+hex(fn),sender(fn,patterns[0],enabled=0)==[])
 allow=0;check('navigation permission blocks request '+hex(fn),sender(fn,patterns[0])==[]);allow=1
 blocked=1;check('navigation state blocks request '+hex(fn),sender(fn,patterns[0])==[]);blocked=0
 available=0;check('missing voice window no submission '+hex(fn),sender(fn,patterns[0])==[]);available=1
call('Entry');vh.mem_write(APP,bytes(0x1b400))
for i,body in enumerate(patterns[:3]):
 cpu.mem_write(symbols['frame'],b'\x60\x00\xfc\xb1'+body);ret=pending(1,body)
 check('two pending buffers OEM parity '+str(i),call('Admit',0,2796,1)==(1 if ret else 4) and ret==(1 if i<2 else 0))
for i,body in enumerate(patterns[:2]):
 check('OEM FIFO dequeue '+str(i),pending(0)==1 and bytes(vh.mem_read(APP+0x114b4,2792))==body)
 check('production FIFO dequeue '+str(i),call('Take')==0 and data('output',2800)==struct.pack('<2I',1,i+1)+body)
check('empty queue OEM parity',pending(0)==0 and call('Take')==2)
for n,tag,trusted in ((0,0,1),(3,0,1),(257,0,1),(2795,0,1),(2797,0,1),(2796,1,1),(2796,0,0)):
 cpu.mem_write(symbols['frame'],b'\x60\x00\xfc\xb1'+patterns[0]);before=data('state',call('Size'))
 check(f'bad frame immutable {n}:{tag}:{trusted}',call('Admit',tag,n,trusted)==(8 if not trusted else 3) and data('state',call('Size'))==before)
for j in range(4):
 p=bytearray(b'\x60\x00\xfc\xb1'+patterns[0]);p[j]^=1;cpu.mem_write(symbols['frame'],bytes(p));before=data('state',call('Size'))
 check('header byte checked '+str(j),call('Admit',0,2796,1)==3 and data('state',call('Size'))==before)
call('MaxSequence');cpu.mem_write(symbols['frame'],b'\x60\x00\xfc\xb1'+patterns[0]);before=data('state',call('Size'))
check('sequence wrap rejected without mutation',call('Admit',0,2796,1)==8 and data('state',call('Size'))==before)
call('Entry');call('Admit',0,2796,1);call('Disconnect');check('disconnect clears queue and authority',data('state',call('Size'))==bytes(call('Size')) and call('Take')==2 and call('Admit',0,2796,1)==8)
report={'passed':True,'compiledARM':True,'caseCount':len(cases),'cases':cases,'scope':'Both original HMA navigation speech senders and two-pending-buffer voice helper execute in ARM; OS permission/log/mutex/send and CRT copy boundaries simulated; body remains opaque',
 'navVoiceSHA256':hashlib.sha256((HERE/'runtime/nav-voice.c').read_bytes()).hexdigest(),'navVoiceHeaderSHA256':hashlib.sha256((HERE/'runtime/nav-voice.h').read_bytes()).hexdigest(),
 'originalNavigationSHA256':hashlib.sha256(nav.read_bytes()).hexdigest(),'originalVoiceSHA256':hashlib.sha256(voice.read_bytes()).hexdigest(),'speechSynthesisImplemented':False,'physicalHardwareTested':False,'nativeEndpointTested':False}
(HERE.parent/'GMarket-replacement-v1-candidate/nav-voice-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','compiledARM','caseCount','scope')},indent=2))
