"""ARM policy tests and differential execution of original LibVideo1049BC.
Original OS/backup/comm APIs are fixtures; no display driver or hardware proof.
"""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
BUILD=HERE/'build/dimmer-tests';BUILD.mkdir(parents=True,exist_ok=True)
pins={n:hashlib.sha256((HERE/n).read_bytes()).hexdigest() for n in ['runtime/dimmer.c','runtime/dimmer.h','runtime/protocol.h']}
harness='''
#include "../../runtime/dimmer.c"
GM_DIMMER_OBSERVATION observation;
GM_DIMMER_TARGET_STATE result;
void Entry(void){}
void Configure(GM_U32 connected,GM_U32 known,GM_U32 illuminated,GM_U32 tick){observation.connected=connected;observation.known=known;observation.illumination=illuminated;observation.observed_at=tick;}
GM_U32 Evaluate(GM_U32 mode,GM_U32 level,GM_U32 now,GM_U32 pointers){observation.now=now;return gm_dimmer_evaluate(mode,level,pointers&1?0:&observation,pointers&2?0:&result);}
'''
(BUILD/'harness.c').write_text(harness)
(BUILD/'layout.ld').write_text('ENTRY(Entry)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
for command in [[str(zig),'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O1','-ffreestanding','-fno-builtin','-c',str(BUILD/'harness.c'),'-o',str(BUILD/'harness.o')],[str(zig),'build-exe',str(BUILD/'harness.o'),'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',str(BUILD/'layout.ld'),'-fentry=Entry','-femit-bin='+str(BUILD/'harness.elf')]]:
 r=subprocess.run(command,capture_output=True,text=True)
 if r.returncode:raise RuntimeError(r.stdout+r.stderr)
cpu=Uc(UC_ARCH_ARM,UC_MODE_ARM);cpu.mem_map(0x10000,0x80000);cpu.mem_map(0x700000,0x30000)
with (BUILD/'harness.elf').open('rb') as f:
 elf=ELFFile(f);symbols={s.name:s['st_value'] for s in elf.get_section_by_name('.symtab').iter_symbols()}
 for section in elf.iter_sections():
  if section['sh_flags']&2 and section['sh_type']!='SHT_NOBITS':cpu.mem_write(section['sh_addr'],section.data())
regs=(UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)
def invoke(machine,address,*args):
 for reg,arg in zip(regs,args):machine.reg_write(reg,arg&0xffffffff)
 machine.reg_write(UC_ARM_REG_SP,0x71fff0);machine.reg_write(UC_ARM_REG_LR,0x72fff0)
 machine.emu_start(address,0x72fff0,count=100000)
 assert machine.reg_read(UC_ARM_REG_PC)==0x72fff0,'Incomplete ARM execution'
 return machine.reg_read(UC_ARM_REG_R0)
def call(name,*args):return invoke(cpu,symbols[name],*args)
def evaluate(mode,level,now=1000,pointers=0):
 returned=call('Evaluate',mode,level,now,pointers)
 values=struct.unpack('<5I',cpu.mem_read(symbols['result'],20))
 if not pointers&2:assert returned==values[0]
 return returned,values
cases=[]
def check(name,condition):
 assert condition,name
 cases.append(name)
original=ROOT/'My Device/DiskA/application/AV/LibVideo.dll';pe=pefile.PE(str(original));base=pe.OPTIONAL_HEADER.ImageBase
rom=Uc(UC_ARCH_ARM,UC_MODE_ARM);rom.mem_map(base,(pe.OPTIONAL_HEADER.SizeOfImage+4095)&~4095);rom.mem_write(base,pe.get_memory_mapped_image());rom.mem_map(0x700000,0x30000)
ordinals=json.loads((ROOT/'analysis/bluetooth-re/ordinal-maps.json').read_text());stubs={};writes=[];escape_return=1
for descriptor in pe.DIRECTORY_ENTRY_IMPORT:
 for imp in descriptor.imports:
  address=0x720000+len(stubs)*16
  stubs[address]=imp.name.decode() if imp.name else ordinals.get(descriptor.dll.decode().lower(),{}).get(str(imp.ordinal),str(imp.ordinal))
  rom.mem_write(imp.address,struct.pack('<I',address))
def original_hook(machine,address,size,unused):
 name=stubs.get(address)
 if name is None:return
 args=[machine.reg_read(r) for r in regs];sp=machine.reg_read(UC_ARM_REG_SP)
 if name=='ExtEscape':
  check('Original ExtEscape ABI '+str(len(cases)),args[1:3]==[0x18a94,4] and struct.unpack('<2I',machine.mem_read(sp,8))==(0,0))
  writes.append(struct.unpack('<I',machine.mem_read(args[3],4))[0])
 machine.reg_write(UC_ARM_REG_R0,(escape_return if name=='ExtEscape' else 1)&0xffffffff)
 machine.reg_write(UC_ARM_REG_PC,machine.reg_read(UC_ARM_REG_LR))
rom.hook_add(UC_HOOK_CODE,original_hook,begin=0x720000,end=0x72ffef)
invoke(rom,0x101364)
check('Original constructor brightness table',bytes(rom.mem_read(0x10a28c,11))==bytes(range(80,131,5)))
def original_target(mode,level,illum):
 rom.mem_write(0x700000,bytes(512));rom.mem_write(0x70002c,struct.pack('<I',0x700800))
 for offset,value in [(0xb4,level),(0xd0,mode),(0xdc,illum)]:rom.mem_write(0x700000+offset,struct.pack('<I',value))
 writes.clear();returned=invoke(rom,0x1049bc,0x700000,1,level,1)
 assert returned==1 and len(writes)==1
 return writes[0]
for mode in range(3):
 for level in range(11):
  for illum in (0,1):
   call('Configure',1,1,illum,1000);returned,values=evaluate(mode,level)
   expected=original_target(mode,level,illum)
   check('Original ARM differential '+str((mode,level,illum)),returned==0 and values[1]==1 and values[2]==expected and values[3]==int(mode==2 or mode==1 and illum))
for failed in (0,0xffffffff):
 escape_return=failed
 check('Original ignores setter failure '+hex(failed),original_target(1,5,1)==30)
escape_return=1
for mode,level in [(3,5),(0xffffffff,5),(0,11),(1,0xffffffff)]:
 returned,v=evaluate(mode,level);check('Bounds fail closed '+str((mode,level)),returned==1 and v[1:4]==(0,0,0))
for connected,known,illum,expected in [(0,1,1,2),(1,0,1,3),(2,1,1,1),(1,2,1,1),(1,1,2,1)]:
 call('Configure',connected,known,illum,1000);returned,v=evaluate(1,5)
 check('Observation gate '+str((connected,known,illum)),returned==expected and v[1:4]==(0,0,0))
call('Configure',1,1,1,1000)
for now,expected in [(1000,0),(4000,0),(4001,4),(999,4),(0x800003e8,4)]:
 returned,v=evaluate(1,5,now);check('Fresh boundary '+str(now),returned==expected and v[1]==int(expected==0) and v[2]==(30 if expected==0 else 0))
call('Configure',1,1,1,0xfffffff0)
returned,v=evaluate(1,5,0x20);check('Tick wrap fresh',returned==0 and v[2]==30 and v[4]==48)
for mode in (0,2):
 returned,v=evaluate(mode,5,0,1);check('Manual modes independent of observation '+str(mode),returned==0 and v[2]==(105 if mode==0 else 30))
returned,v=evaluate(1,5,0,1);check('Auto null observation rejected',returned==1 and v[1:4]==(0,0,0))
check('Null output rejected',evaluate(0,5,0,2)[0]==1)
report={'producerSHA256':hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),'compiledARM':True,'controllerIntegrated':False,'nativeDriverTested':False,'physicalHardwareTested':False,'passed':True,'cases':len(cases),'checks':cases,'source_sha256':pins,'original':str(original),'original_sha256':hashlib.sha256(original.read_bytes()).hexdigest(),'original_arm_entries':['00101364','001049BC'],'differential_combinations':66,'boundaries':['Original import APIs simulated; exact original brightness algorithm and constructor executed','No physical driver, native display, persistence, page, or async-worker integration proof','Policy computes a target; it does not authorize writes or claim hardware confirmation']}
serialized=json.dumps(report,indent=2)+'\n'
(BUILD/'dimmer-validation.json').write_text(serialized)
(HERE.parent/'GMarket-replacement-v1-candidate/dimmer-arm-validation.json').write_text(serialized)
print(json.dumps({'passed':True,'cases':len(cases),'differential_combinations':66,'report':str(BUILD/'dimmer-validation.json')}))
