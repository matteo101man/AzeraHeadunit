"""Compare production controller observations to original ARM LibSystem.
Original video/log/GDI imports are fixtures, never physical camera evidence.
"""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
import pefile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
BUILD=HERE/'build/vehicle-tests';BUILD.mkdir(parents=True,exist_ok=True)
(BUILD/'harness.c').write_text('''#include "../../runtime/core.c"
GM_CORE core;GM_U8 packet[257];
void Entry(void){gm_reset(&core,123);}
GM_U32 Receive(GM_U32 n,GM_U32 now){return gm_receive(&core,packet,n,now);}
void Tick(GM_U32 now){gm_tick(&core,now);}
void Disconnect(void){gm_disconnected(&core,0);}
GM_U32 Valid(void){return core.state.valid;}
int Reverse(void){return core.state.reverse;}
int Illumination(void){return core.state.illumination;}
int Ignition(void){return core.state.ignition;}
GM_U32 At(void){return core.state.system_at;}
GM_U32 Revision(void){return core.state.revision;}
GM_U32 Gates(void){return core.state.hardware_ready|core.state.initialization_ready;}
GM_U32 CoreSize(void){return sizeof core;}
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
cpu=Uc(UC_ARCH_ARM,UC_MODE_ARM);cpu.mem_map(0x10000,0x80000);cpu.mem_map(0x700000,0x30000)
for address,raw in sections:cpu.mem_write(address,raw)
regs=(UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)
def execute(address,*args):
 for r,a in zip(regs,args):cpu.reg_write(r,a&0xffffffff)
 cpu.reg_write(UC_ARM_REG_SP,0x71fff0);cpu.reg_write(UC_ARM_REG_LR,0x8fff0)
 cpu.emu_start(address,0x8fff0,count=100000)
 assert cpu.reg_read(UC_ARM_REG_PC)==0x8fff0,'Incomplete ARM execution '+hex(address)
 return cpu.reg_read(UC_ARM_REG_R0)
def call(name,*args):return execute(symbols[name],*args)
def receive(raw,now):cpu.mem_write(symbols['packet'],raw);return call('Receive',len(raw),now)
original=ROOT/'My Device/DiskA/application/AV/LibSystem.dll'
pe=pefile.PE(str(original));base=pe.OPTIONAL_HEADER.ImageBase
cpu.mem_map(base,(pe.OPTIONAL_HEADER.SizeOfImage+4095)&~4095);cpu.mem_write(base,pe.get_memory_mapped_image())
stubs={}
for d in pe.DIRECTORY_ENTRY_IMPORT:
 for imp in d.imports:
  address=0x720000+len(stubs)*16;name=imp.name.decode() if imp.name else d.dll.decode()+':'+str(imp.ordinal)
  stubs[address]=name;cpu.mem_write(imp.address,struct.pack('<I',address))
events=[]
def hook(uc,address,size,unused):
 if address in stubs:
  events.append((stubs[address],uc.reg_read(UC_ARM_REG_R0),uc.reg_read(UC_ARM_REG_R1)))
  uc.reg_write(UC_ARM_REG_R0,1);uc.reg_write(UC_ARM_REG_PC,uc.reg_read(UC_ARM_REG_LR))
cpu.hook_add(UC_HOOK_CODE,hook,begin=0x720000,end=0x72ffff)
def word(address):return struct.unpack('<I',cpu.mem_read(address,4))[0]
def original_receive(first,second,old_reverse,old_illumination):
 cpu.mem_write(0x700000,bytes(512))
 for off,value in ((0x30,old_reverse*2),(0x3c,old_reverse),(0xec,old_illumination),(0x18,0)):
  cpu.mem_write(0x700000+off,struct.pack('<I',value))
 cpu.mem_write(0x700400,bytes([first,second]));events.clear()
 result=execute(0x101c9c,0x700000,3,0x700400)
 return word(0x700030),word(0x7000ec),result,list(events)
cases=[];comparisons=0
def check(name,ok):
 if not ok:raise AssertionError(name)
 cases.append(name)
call('Entry');check('initial unknown vehicle state',call('Reverse')==0xffffffff and call('Illumination')==0xffffffff and call('Ignition')==0xffffffff and call('Valid')==0)
# The complete first-byte domain, representative independent second-byte fields,
# and every previous reverse/illumination combination. Original instructions
# execute for each comparison; no local recreation of the original decoder.
for old_reverse,old_illumination in ((0,0),(0,1),(1,0),(1,1)):
 for second in (0,1,4,12,16,64,128,255):
  for first in range(256):
   original_reverse,original_illumination,_,_=original_receive(first,second,old_reverse,old_illumination)
   call('Entry');assert receive(bytes([0xe0,3,0x95,first,second]),100)==1
   assert call('Reverse')*2==original_reverse and call('Illumination')==original_illumination,(first,second,old_reverse,old_illumination)
   assert call('Valid')==160 and call('Ignition')==0xffffffff and call('Gates')==0
   comparisons+=1
 check('original field parity for previous state '+str((old_reverse,old_illumination)),True)
# The active camera is requested again even when the factory field is unchanged.
_,_,_,events=original_receive(4,0,1,0)
check('factory repeated active reverse still requests video',any(n=='lVideoSetRearviewStatus' and a==2 for n,a,b in events) and any(n=='lVideoShowRearView' and a==1 for n,a,b in events))
for first in (0,1,4,5):
 call('Entry');check('valid observation revision '+str(first),receive(bytes([0xe0,3,0x95,first,0]),200)==1 and call('At')==200 and call('Revision')==1)
 check('repeated observation refreshes receipt '+str(first),receive(bytes([0xe0,3,0x95,first,0]),250)==1 and call('At')==250 and call('Revision')==2)
for raw in (b'\xe0\x01\x95',b'\xe0\x02\x95\x04',b'\xe0\x03\x95\x04',b'\xe0\x04\x95\x04\x00',b'\xd0\x03\x95\x04\x00',b'\xe0\x03\x94\x04\x00'):
 call('Entry');receive(b'\xe0\x03\x95\x05\x00',200);before=bytes(cpu.mem_read(symbols['core'],call('CoreSize')))
 check('invalid packet leaves observation unchanged '+raw.hex(),receive(raw,300)==0 and bytes(cpu.mem_read(symbols['core'],call('CoreSize')))==before)
call('Entry');check('bounded extension keeps original fixed fields',receive(b'\xe0\x04\x95\x05\xff\x00',100)==1 and call('Reverse')==1 and call('Illumination')==1)
for start in (100,0xfffff800):
 call('Entry');receive(b'\xe0\x03\x95\x05\x00',start)
 call('Tick',(start+3000)&0xffffffff);check('receipt valid through boundary '+str(start),call('Valid')&160==160)
 call('Tick',(start+3001)&0xffffffff);check('receipt expiry and wrap '+str(start),call('Valid')&160==0)
call('Entry');receive(b'\xe0\x03\x95\x05\x00',100);call('Disconnect')
check('disconnect revokes observations',call('Valid')==0 and call('Reverse')==0xffffffff and call('Illumination')==0xffffffff and call('Gates')==0)
files=['runtime/core.c','runtime/core.h','runtime/protocol.h','runtime/bootstrap.c','runtime/bootstrap.h','runtime/stream.c','runtime/stream.h','runtime/lifecycle.c','runtime/lifecycle.h']
report={'passed':True,'compiledARM':True,'caseCount':len(cases),'cases':cases,'originalARMComparisons':comparisons,
 'sourceFilesSHA256':{p:hashlib.sha256((HERE/p).read_bytes()).hexdigest() for p in files},
 'producerSHA256':hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),'originalLibSystemSHA256':hashlib.sha256(original.read_bytes()).hexdigest(),
 'originalHandler':'0x101c9c','scope':'Controller reverse and illumination observations compared with original ARM decoding; original video, GDI and log imports simulated.',
 'cameraPresented':False,'dimmingImplemented':False,'physicalReadiness':False}
OUT=HERE.parent/'GMarket-replacement-v1-candidate';(OUT/'vehicle-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({'passed':True,'caseCount':len(cases),'originalARMComparisons':comparisons,'physicalReadiness':False}))
