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
BUILD=HERE/'build/bootstrap-tests';BUILD.mkdir(parents=True,exist_ok=True)
(BUILD/'harness.c').write_text('''#include "../../runtime/core.c"
GM_CORE core;GM_U8 packet[257];GM_U32 length,ticket;
void Entry(void){gm_reset(&core,123);}
void Reset(void){gm_reset(&core,123);}
int Attach(GM_U32 now,GM_U32 deadline){return gm_boot_attach(&core.boot,now,deadline);}
int Next(void){return gm_boot_next(&core.boot,packet,&length,&ticket);}
int Written(GM_U32 epoch,GM_U32 action,int ok,GM_U32 actual){return gm_boot_written(&core.boot,epoch,action,ok,actual,112);}
int Receive(GM_U32 n){return gm_receive(&core,packet,n,100);}
void Tick(GM_U32 now){gm_tick(&core,now);}
void Detach(void){gm_boot_detach(&core.boot);}
GM_U32 Boot(void){return (GM_U32)&core.boot;}
GM_U32 Gates(void){return core.state.hardware_ready|core.state.initialization_ready;}
''')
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
 cpu.emu_start(symbols[name],0x8fff0,count=200000);return cpu.reg_read(UC_ARM_REG_R0)
def boot():return struct.unpack('<10I',cpu.mem_read(call('Boot'),40))
def receive(packet):cpu.mem_write(symbols['packet'],packet);return call('Receive',len(packet))
def nextpacket():
 assert call('Next')==1
 n=struct.unpack('<I',cpu.mem_read(symbols['length'],4))[0]
 return bytes(cpu.mem_read(symbols['packet'],n))
original=ROOT/'My Device/DiskA/application/UComH_New.exe'
pe=pefile.PE(str(original));image=pe.get_memory_mapped_image();base=pe.OPTIONAL_HEADER.ImageBase
oem=Uc(UC_ARCH_ARM,UC_MODE_ARM);oem.mem_map(base,(len(image)+4095)&~4095);oem.mem_write(base,image);oem.mem_map(0x700000,0x20000)
STATE=0x700000;APP=0x701000;MSG=0x702000;VTABLE=0x703000;QUERY=0x704000
standby_vtable=struct.unpack('<I',oem.mem_read(0x442c0,4))[0]
standby_entry=struct.unpack('<I',oem.mem_read(standby_vtable+4,4))[0]
oem.mem_write(QUERY,bytes.fromhex('0ef0a0e1')) # bx-free ARM mov pc,lr; identity QueryInterface fixture
oem.mem_write(VTABLE,struct.pack('<II',0,QUERY))
packets=[];entered=[]
def hook(u,address,size,unused):
 if address==0x14550:pass # logging only
 elif address==0x1a214:
  packets.append(bytes(u.mem_read(u.reg_read(UC_ARM_REG_R1),u.reg_read(UC_ARM_REG_R2))))
  u.reg_write(UC_ARM_REG_R0,1)
 elif address==0x37fd0:u.reg_write(UC_ARM_REG_R0,0xffffffff) # no install.a upgrade mode
 elif address==standby_entry:entered.append(u.reg_read(UC_ARM_REG_R0))
 else:return
 u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
oem.hook_add(UC_HOOK_CODE,hook)
def original_call(address,*args):
 for reg,arg in zip(regs,args):oem.reg_write(reg,arg)
 oem.reg_write(UC_ARM_REG_SP,0x71ef00);oem.reg_write(UC_ARM_REG_LR,0x71fff0)
 try:oem.emu_start(address,0x71fff0,count=50000)
 except Exception as e:raise RuntimeError(f'OEM failed at PC={oem.reg_read(UC_ARM_REG_PC):08x} LR={oem.reg_read(UC_ARM_REG_LR):08x} standby={standby_entry:08x}') from e
def original_reset():
 oem.mem_write(STATE,bytes(32));oem.mem_write(APP,bytes(1024));packets.clear();entered.clear()
def original_receive(p):
 oem.mem_write(MSG,struct.pack('<I',VTABLE)+bytes(13)+p+bytes(260-len(p)))
 original_call(0x152c8,STATE,APP,MSG)
def original_state():return tuple(oem.mem_read(STATE+4,2))+(oem.mem_read(APP+0x15c,1)[0],)
cases=[]
def check(name,condition):
 if not condition:raise AssertionError(name)
 cases.append({'name':name,'passed':True})
call('Entry')
check('starts detached and unknown',boot()==(0,0,0,0xffffffff,0,0,0,0,0,0))
for deadline in (0,60001,0xffffffff):check('invalid bounded wait '+str(deadline),call('Attach',100,deadline)==0)
for raw in range(256):
 for order in (0,1):
  call('Reset');original_reset();check(f'attach {raw}:{order}',call('Attach',100,2000)==1)
  original_call(0x14aec,APP)
  check(f'alive serializer {raw}:{order}',nextpacket()==packets.pop()==bytes([0xe0,1,3]))
  check(f'alive exact write {raw}:{order}',call('Written',1,1,1,3)==1)
  sequence=[bytes([0xe0,1,0x13]),bytes([0xe0,2,0x12,raw])]
  if order:sequence.reverse()
  for index,p in enumerate(sequence):
   check(f'accept bootstrap {raw}:{order}:{index}',receive(p)==1);original_receive(p)
   a=boot();expected=original_state()
   check(f'OEM branch parity {raw}:{order}:{index}',a[1:3]==expected[:2] and (not a[2] or a[3]==expected[2]))
  check(f'OEM advances to standby {raw}:{order}',entered==[0x442c0])
  check(f'ACC serializer {raw}:{order}',nextpacket()==packets.pop()==bytes([0xe0,1,2]))
  check(f'ACC write handoff only {raw}:{order}',call('Written',1,2,1,3)==1 and boot()[0]==4 and call('Gates')==0)
  check(f'duplicate bootstrap cannot resend after handoff {raw}:{order}',receive(sequence[0])==0 and call('Next')==0)
call('Reset');call('Attach',100,2000)
for p in (b'',b'\xe0',b'\xe0\x01',b'\xe0\x01\x12',b'\xe0\x00\x13',b'\xe0\x02\x13',b'\xe0\x01\x13\x00',b'\xd0\x01\x13'):
 before=boot();check('malformed or irrelevant '+p.hex(),receive(p)==0 and boot()==before)
check('duplicate attach refused',call('Attach',110,2000)==0)
check('receive may race ahead of write completion',receive(bytes([0xe0,2,0x12,1]))==1 and receive(bytes([0xe0,1,0x13]))==1 and boot()[0]==1)
check('alive still pending exactly once',nextpacket()==bytes([0xe0,1,3]) and call('Next')==0)
check('wrong completion rejected',call('Written',2,1,1,3)==0 and call('Written',1,2,1,3)==0)
check('successful raced completion makes ACC pending',call('Written',1,1,1,3)==1 and boot()[0]==3)
check('one ACC pending',nextpacket()==bytes([0xe0,1,2]) and call('Next')==0)
call('Tick',2100)
check('expired inflight invalidates late completion',boot()[0]==6 and call('Written',1,2,1,3)==0 and call('Next')==0)
for ok,actual,phase in ((0,0,6),(0,1,6),(1,0,6),(1,2,6),(1,4,6)):
 call('Reset');call('Attach',100,2000);nextpacket();call('Written',1,1,ok,actual)
 check(f'failed/short/invalid write {ok}:{actual}',boot()[0]==phase and boot()[8]==112 and call('Next')==0 and call('Gates')==0)
call('Reset');call('Attach',0xfffffff0,2000);nextpacket();call('Written',1,1,1,3);call('Tick',0x7bf)
check('deadline before wrap boundary',boot()[0]==2)
call('Tick',0x7c0);check('deadline expires across tick wrap',boot()[0]==6)
call('Detach');check('detach clears latches and preserves epoch',boot()[0:4]==(0,0,0,0xffffffff) and boot()[9]==1)
call('Attach',5000,2000);nextpacket()
check('previous attachment cannot complete new request',boot()[9]==2 and call('Written',1,1,1,3)==0 and call('Written',2,1,1,3)==1)
report={'passed':True,'compiledARM':True,'caseCount':len(cases),'cases':cases,
 'scope':'Recovered initial handshake and two serializers; original ARM state branch and packet accessors executed with OS/output/next-state boundaries stubbed',
 'originalSHA256':hashlib.sha256(original.read_bytes()).hexdigest(),
 'productionBootstrapSHA256':hashlib.sha256((HERE/'runtime/bootstrap.c').read_bytes()).hexdigest(),
 'productionCoreSHA256':hashlib.sha256((HERE/'runtime/core.c').read_bytes()).hexdigest(),
 'physicalHardwareTested':False,'completeInitializationTested':False}
out=HERE.parent/'GMarket-replacement-v1-candidate';(out/'bootstrap-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','compiledARM','caseCount','scope')},indent=2))
