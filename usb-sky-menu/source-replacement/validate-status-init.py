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
BUILD=HERE/'build/status-init-tests';BUILD.mkdir(parents=True,exist_ok=True)
(BUILD/'harness.c').write_text('''#include "../../runtime/status-init.c"
GM_STATUS_INIT state;GM_U8 packet[257];GM_U32 length,ticket;
void Entry(void){gm_init_reset(&state);}
int Begin(GM_U32 now,GM_U32 deadline){return gm_init_begin(&state,now,deadline);}
int Next(void){return gm_init_next(&state,packet,&length,&ticket);}
int Written(GM_U32 epoch,GM_U32 action,int ok,GM_U32 actual){return gm_init_written(&state,epoch,action,ok,actual,112);}
void Tick(GM_U32 now){gm_init_tick(&state,now);}
void Detach(void){gm_init_detach(&state);}
void Abort(void){gm_init_abort(&state,55);}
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
 cpu.emu_start(symbols[name],0x8fff0,count=500000);return cpu.reg_read(UC_ARM_REG_R0)
def state():return struct.unpack('<8I',cpu.mem_read(symbols['state'],32))
def nextpacket():
 assert call('Next')==1
 n=struct.unpack('<I',cpu.mem_read(symbols['length'],4))[0]
 return bytes(cpu.mem_read(symbols['packet'],n))
original=ROOT/'My Device/DiskA/application/UComH_New.exe'
pe=pefile.PE(str(original));image=pe.get_memory_mapped_image();base=pe.OPTIONAL_HEADER.ImageBase
oem=Uc(UC_ARCH_ARM,UC_MODE_ARM);oem.mem_map(base,(len(image)+4095)&~4095);oem.mem_write(base,image);oem.mem_map(0x700000,0x20000)
STATE=0x700000;APP=0x701000;CTX=0x702000;VTABLE=0x703000;QUERY=0x704000;NAME=0x705000
packets=[];media=[]
oem.mem_write(VTABLE,bytes(20)+struct.pack('<I',QUERY));oem.mem_write(NAME,b'STANDBY\0')
def hook(u,address,size,unused):
 if address==0x14550:pass
 elif address==0x385c0:
  a=bytes(u.mem_read(u.reg_read(UC_ARM_REG_R0),32)).split(b'\0')[0]
  b=bytes(u.mem_read(u.reg_read(UC_ARM_REG_R1),32)).split(b'\0')[0]
  u.reg_write(UC_ARM_REG_R0,0 if a==b else 1) # COREDLL strcmp boundary
 elif address==QUERY:u.reg_write(UC_ARM_REG_R0,NAME)
 elif address==0x15a9c:u.reg_write(UC_ARM_REG_R0,700)
 elif address==0x1a214:
  packets.append(bytes(u.mem_read(u.reg_read(UC_ARM_REG_R1),u.reg_read(UC_ARM_REG_R2))));u.reg_write(UC_ARM_REG_R0,1)
 elif address==0x1b844:
  media.append(bytes(u.mem_read(u.reg_read(UC_ARM_REG_R2),u.reg_read(UC_ARM_REG_R3))));u.reg_write(UC_ARM_REG_R0,1)
 else:return
 u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
oem.hook_add(UC_HOOK_CODE,hook)
def original_run(window,power):
 oem.mem_write(STATE,struct.pack('<I',VTABLE)+bytes([0,power&1,(power>>1)&1,0x71,1,2,3,0x81,4,5,6])+bytes(17))
 oem.mem_write(APP,bytes(1024));oem.mem_write(APP+0xc4,struct.pack('<I',STATE));oem.mem_write(APP+0x124,struct.pack('<I',CTX));oem.mem_write(APP+0x134,bytes([window]))
 packets.clear();media.clear()
 oem.reg_write(UC_ARM_REG_R0,APP);oem.reg_write(UC_ARM_REG_SP,0x71ef00);oem.reg_write(UC_ARM_REG_LR,0x71fff0)
 try:oem.emu_start(0x17648,0x71fff0,count=100000)
 except Exception as e:raise RuntimeError(f'PC={oem.reg_read(UC_ARM_REG_PC):x} LR={oem.reg_read(UC_ARM_REG_LR):x}') from e
 assert oem.reg_read(UC_ARM_REG_PC)==0x71fff0
cases=[]
def check(name,ok):
 if not ok:raise AssertionError(name)
 cases.append(name)
expected=[bytes.fromhex('e00185'),bytes.fromhex('d00149'),bytes.fromhex('e0010a')]
for window in (0,1):
 for power in (0,1,2,3):
  original_run(window,power);check(f'OEM ordered query sequence {window}:{power}',packets==expected)
  check(f'OEM startup notifications {window}:{power}',bytes.fromhex('e00112') in media and (power==0 or (bytes.fromhex('e0051471010203') if power&1 else bytes.fromhex('e0051581040506')) in media))
  call('Entry');check('begin '+str((window,power)),call('Begin',100,2000)==1)
  for step,p in enumerate(packets,1):
   check(f'production query {window}:{power}:{step}',nextpacket()==p and state()[3]==step and call('Next')==0)
   check(f'exact submission {window}:{power}:{step}',call('Written',1,step,1,3)==1 and state()[4]==step)
  check('submitted is terminal, no resend '+str((window,power)),state()[0]==2 and call('Next')==0 and call('Begin',101,2000)==0)
call('Entry')
for deadline in (0,60001,0xffffffff):check('bounded deadline '+str(deadline),call('Begin',100,deadline)==0)
check('no request before begin',call('Next')==0)
for ok,actual in ((0,0),(0,3),(1,0),(1,2),(1,4)):
 call('Entry');call('Begin',100,2000);nextpacket();check('uncertain write '+str((ok,actual)),call('Written',1,1,ok,actual)==1 and state()[0]==3 and state()[5]==112 and call('Next')==0)
call('Entry');call('Begin',100,2000);nextpacket();before=state()
check('stale and wrong completions immutable',call('Written',2,1,1,3)==0 and call('Written',1,2,1,3)==0 and state()==before)
call('Tick',2100);check('deadline invalidates in-flight completion',state()[0]==3 and state()[5]==1460 and call('Written',1,1,1,3)==0 and call('Next')==0)
call('Detach');check('detach preserves epoch only',state()==(0,1,0,0,0,0,0,0))
call('Begin',5000,2000);nextpacket();check('new epoch rejects old response',state()[1]==2 and call('Written',1,1,1,3)==0 and call('Written',2,1,1,3)==1)
call('Entry');call('Begin',0xfffffff0,32);nextpacket();call('Tick',15);check('tick wrap before deadline',state()[0]==1);call('Tick',16);check('tick wrap expiry',state()[0]==3)
call('Entry');call('Begin',100,2000);call('Abort');check('unsent request cancelled',state()[0]==4 and call('Next')==0)
call('Entry');call('Begin',100,2000);nextpacket();call('Abort');check('inflight request outcome unknown',state()[0]==3 and call('Written',1,1,1,3)==0)
report={'passed':True,'compiledARM':True,'caseCount':len(cases),'cases':cases,'scope':'Original ARM media-registration routine and serializers; destination lookup, state-name, OS/log/output boundaries simulated; ordered post-handshake query submission, not full initialization',
 'originalSHA256':hashlib.sha256(original.read_bytes()).hexdigest(),'statusInitSHA256':hashlib.sha256((HERE/'runtime/status-init.c').read_bytes()).hexdigest(),'statusInitHeaderSHA256':hashlib.sha256((HERE/'runtime/status-init.h').read_bytes()).hexdigest(),'physicalHardwareTested':False,'completeInitializationTested':False}
(HERE.parent/'GMarket-replacement-v1-candidate/status-init-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','compiledARM','caseCount','scope')},indent=2))
