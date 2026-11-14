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
BUILD=HERE/'build/display-tests';BUILD.mkdir(parents=True,exist_ok=True)
(BUILD/'harness.c').write_text('#include "../../runtime/display.c"\nGM_DISPLAY state;GM_DISPLAY_PLAN plan;GM_DISPLAY_STEP step;GM_U32 ticket,now;\nvoid Entry(void){gm_display_reset(&state);now=100;}\nGM_U32 Plan(GM_U32 current,GM_U32 target,int flag){return gm_display_plan(&plan,current,target,flag);}\nGM_U32 Observe(GM_U32 mode,int trusted){return gm_display_observe(&state,mode,trusted,now);}\nGM_U32 Begin(GM_U32 target,int flag,GM_U32 deadline){return gm_display_begin(&state,target,flag,now,deadline);}\nGM_U32 Next(void){return gm_display_next(&state,now,&step,&ticket);}\nGM_U32 Sent(GM_U32 epoch,GM_U32 action,GM_U32 result,GM_U32 error){return gm_display_sent(&state,epoch,action,result,error,now);}\nvoid Tick(void){gm_display_tick(&state,now);}\nGM_U32 Release(void){return gm_display_release(&state);}\nvoid Disconnect(void){gm_display_disconnect(&state);}\n')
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
def read(name,n):return bytes(cpu.mem_read(symbols[name],n))
def setnow(n):cpu.mem_write(symbols['now'],struct.pack('<I',n))
def state():return struct.unpack('<12I',read('state',48))
def plan():
 mode,count=struct.unpack('<2I',read('plan',8));events=[]
 for i in range(count):
  kind,recipient,delay=struct.unpack('<3I',read('plan',8+(i+1)*16)[8+i*16:20+i*16])
  packet=read('plan',8+(i+1)*16)[20+i*16:24+i*16]
  events.append(('send',recipient,packet) if kind==1 else ('wait',delay))
 return mode,events
original=ROOT/'My Device/DiskA/application/UComH_New.exe'
pe=pefile.PE(str(original));image=pe.get_memory_mapped_image();base=pe.OPTIONAL_HEADER.ImageBase
oem=Uc(UC_ARCH_ARM,UC_MODE_ARM);oem.mem_map(base,(len(image)+4095)&~4095);oem.mem_write(base,image);oem.mem_map(0x700000,0x20000)
APP=0x700000;STUB=0x704000;events=[]
ordinal_maps=json.loads((ROOT/'analysis/bluetooth-re/ordinal-maps.json').read_text())
iat=next(i.address for d in pe.DIRECTORY_ENTRY_IMPORT for i in d.imports if (i.name.decode() if i.name else ordinal_maps[d.dll.decode().lower()][str(i.ordinal)])=='Sleep')
oem.mem_write(iat,struct.pack('<I',STUB));oem.mem_write(STUB,bytes.fromhex('0ef0a0e1'))
def hook(u,address,size,unused):
 if address in (0x14550,0x383cc):pass
 elif address==0x15a9c:u.reg_write(UC_ARM_REG_R0,u.reg_read(UC_ARM_REG_R1))
 elif address==0x1b844:
  events.append(('send',u.reg_read(UC_ARM_REG_R1),bytes(u.mem_read(u.reg_read(UC_ARM_REG_R2),u.reg_read(UC_ARM_REG_R3)))))
  u.reg_write(UC_ARM_REG_R0,1)
 elif address==STUB:events.append(('wait',u.reg_read(UC_ARM_REG_R0)))
 else:return
 u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
oem.hook_add(UC_HOOK_CODE,hook)
def original_call(fn,*args):
 for reg,arg in zip(regs,args):oem.reg_write(reg,arg)
 oem.reg_write(UC_ARM_REG_SP,0x71ef00);oem.reg_write(UC_ARM_REG_LR,0x71fff0)
 oem.emu_start(fn,0x71fff0,count=200000)
 assert oem.reg_read(UC_ARM_REG_PC)==0x71fff0
cases=[]
def check(name,ok):
 if not ok:raise AssertionError(name)
 cases.append(name)
roles=(0x60,0x70,0xc9,0x31,0x39,0x42,0x43)
for current in range(2,9):
 for target in roles:
  for flag in (0,1):
   oem.mem_write(APP,bytes(2048));oem.mem_write(APP+0x4f4,struct.pack('<I',current));events.clear()
   original_call(0x1d780,APP,target,flag)
   check(f'plan accepted {current}:{target:x}:{flag}',call('Plan',current,target,flag)==0)
   check(f'original ARM notification and delay order {current}:{target:x}:{flag}',plan()[1]==events)
   check(f'factory request leaves observed mode unchanged {current}:{target:x}:{flag}',struct.unpack('<I',oem.mem_read(APP+0x4f4,4))[0]==current)
for mode in range(256):
 call('Entry');call('Observe',3,1);before=state();oem.mem_write(APP+0x4f4,struct.pack('<I',3));original_call(0x1bb44,APP,mode)
 result=call('Observe',mode,1);actual=struct.unpack('<I',oem.mem_read(APP+0x4f4,4))[0]
 check('original ARM mode observation '+str(mode),state()[0]==actual and result==(0 if 2<=mode<=8 or mode==16 else 3))
 if result==3:check('invalid observation preserves state '+str(mode),state()==before)
call('Entry');before=state();check('untrusted media observation rejected',call('Observe',2,0)==8 and state()==before)
check('unknown observation blocks requests',call('Begin',0x60,0,1000)==2)
for current,target,flag in ((0,0x60,0),(9,0x60,0),(2,0x99,0),(2,0x60,2)):
 before=read('plan',104);check('invalid plan immutable '+str((current,target,flag)),call('Plan',current,target,flag) in (2,3) and read('plan',104)==before)
for current in range(2,9):
 for target in roles:
  call('Entry');call('Observe',current,1);check('transaction begins '+str((current,target)),call('Begin',target,0,1000)==1)
  check('pending transaction cannot be replaced '+str((current,target)),call('Begin',target,0,1000)==4 and call('Release')==4)
  call('Plan',current,target,0);expected=[x for x in plan()[1] if x[0]=='send'];actual=[]
  for t in range(100,200):
   setnow(t);result=call('Next')
   if result==0:
    k,recipient,delay=struct.unpack('<3I',read('step',12));actual.append(('send',recipient,read('step',16)[12:]));ticket=struct.unpack('<I',read('ticket',4))[0]
    check(f'single inflight {current}:{target:x}:{ticket}',call('Next')==4)
    check(f'exact submission {current}:{target:x}:{ticket}',call('Sent',1,ticket,5,0)==0)
   elif result==2:break
  check('transaction matches ordered plan '+str((current,target)),actual==expected and state()[4]==2 and state()[0]==current)
  check('submission never changes observed mode '+str((current,target)),state()[0]==current)
  check('explicit release preserves epoch '+str((current,target)),call('Release')==0 and state()[3]==1)
call('Entry');call('Observe',4,1);call('Begin',0x60,0,1000);call('Next');call('Sent',1,1,5,0)
check('factory five millisecond wait begins without blocking',call('Next')==4)
setnow(104);check('wait not completed at four milliseconds',call('Next')==4)
setnow(105);check('wait completed at five milliseconds',call('Next')==0)
before=state();check('wrong epoch or ticket rejected',call('Sent',2,3,5,0)==8 and call('Sent',1,99,5,0)==8 and state()==before)
check('failed notification unknown',call('Sent',1,3,7,1234)==7 and state()[4]==3 and state()[7]==1234 and call('Next')==2)
call('Release');call('Begin',0x60,0,1000);call('Next');check('released old epoch cannot advance new request',call('Sent',1,1,5,0)==8)
call('Entry');call('Observe',2,1);call('Begin',0x60,0,10);call('Next');setnow(110)
check('late completion cannot beat deadline',call('Sent',1,1,5,0)==8 and state()[4]==3 and state()[7]==1460)
call('Entry');call('Observe',2,1);setnow(3100);check('logical display mode persists without periodic refresh',call('Begin',0x60,0,1000)==1);call('Tick');check('tick does not expire logical display mode',state()[1]==1)
for deadline in (0,60001,0xffffffff):check('bounded request deadline '+str(deadline),call('Begin',0x60,0,deadline)==3)
call('Entry');call('Observe',2,1);call('Begin',0x60,0,1000);call('Disconnect');check('disconnect cancels unsent request and invalidates observation',state()[4]==4 and state()[1]==0 and state()[0]==0xffffffff and state()[3]==1)
call('Entry');call('Observe',2,1);call('Begin',0x60,0,1000);call('Next');call('Disconnect');check('disconnect with inflight notification unknown',state()[4]==3 and state()[1]==0 and call('Sent',1,1,5,0)==8)
call('Entry');setnow(0xfffffff0);call('Observe',2,1);call('Begin',0x60,0,32);call('Next');setnow(15);call('Tick');check('wrapped timer before deadline',state()[4]==1);setnow(16);call('Tick');check('wrapped deadline expired',state()[4]==3)
call('Entry');call('Observe',2,1);call('Begin',0x60,0,1000);call('Next');call('Sent',1,1,7,777);evidence=read('state',152)[48:];call('Disconnect')
check('disconnect retains failure and plan evidence',state()[4]==3 and state()[7]==777 and read('state',152)[48:]==evidence and state()[1]==0)
check('release preserves epoch but cannot restore display authority',call('Release')==0 and state()[3]==1 and state()[1]==0 and call('Begin',0x60,0,1000)==2)
call('Observe',3,1);call('Begin',0x70,0,1000);call('Next');call('Sent',2,1,5,0);check('single-recipient plan submitted',state()[4]==2);call('Disconnect')
check('submitted request becomes unknown on disconnect',state()[4]==3 and state()[7]==1167 and state()[1]==0)
report={'passed':True,'compiledARM':True,'caseCount':len(cases),'cases':cases,'scope':'Original ARM display broadcast and media mode-update helpers; OS/log/lookup/send/Sleep boundaries simulated; bounded transaction scheduling, not foreground or audio hardware proof',
 'displaySHA256':hashlib.sha256((HERE/'runtime/display.c').read_bytes()).hexdigest(),'displayHeaderSHA256':hashlib.sha256((HERE/'runtime/display.h').read_bytes()).hexdigest(),'originalSHA256':hashlib.sha256(original.read_bytes()).hexdigest(),
 'physicalHardwareTested':False,'fullArbitrationTested':False,'nativeDeliveryTested':False}
(HERE.parent/'GMarket-replacement-v1-candidate/display-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','compiledARM','caseCount','scope')},indent=2))
