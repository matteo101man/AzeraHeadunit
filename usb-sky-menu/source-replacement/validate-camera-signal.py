"""Production ARM signal parsing; no camera open, driver or frame evidence."""
from pathlib import Path
import hashlib,json,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
BUILD=HERE/'build/camera-signal-tests';BUILD.mkdir(parents=True,exist_ok=True)
(BUILD/'harness.c').write_text('#include "../../runtime/camera-signal.c"\nGM_U8 raw;int present;\nvoid Entry(void){}\nGM_U32 Parse(GM_U32 ok,GM_U32 n,GM_U32 value){raw=value;present=7;return gm_camera_signal_parse(ok,&raw,n,&present);}\nGM_U32 Value(void){return present;}\nGM_U32 Null(void){present=7;return gm_camera_signal_parse(1,0,1,&present);}\nGM_U32 Missing(void){return gm_camera_signal_parse(1,&raw,1,0);}\n')
(BUILD/'layout.ld').write_text('ENTRY(Entry)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
commands=[[str(zig),'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O1','-ffreestanding','-fno-builtin','-c',str(BUILD/'harness.c'),'-o',str(BUILD/'harness.o')],
 [str(zig),'build-exe',str(BUILD/'harness.o'),'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',str(BUILD/'layout.ld'),'-fentry=Entry','-femit-bin='+str(BUILD/'harness.elf')]]
for command in commands:
 r=subprocess.run(command,capture_output=True,text=True)
 if r.returncode:raise RuntimeError(r.stdout+r.stderr)
cpu=Uc(UC_ARCH_ARM,UC_MODE_ARM);cpu.mem_map(0x10000,0x80000);cpu.mem_map(0x700000,0x20000)
with (BUILD/'harness.elf').open('rb') as f:
 elf=ELFFile(f);symbols={s.name:s['st_value'] for s in elf.get_section_by_name('.symtab').iter_symbols()}
 for section in elf.iter_sections():
  if section['sh_flags']&2 and section['sh_type']!='SHT_NOBITS':cpu.mem_write(section['sh_addr'],section.data())
def call(name,*args):
 for r,a in zip((UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2),args):cpu.reg_write(r,a&0xffffffff)
 cpu.reg_write(UC_ARM_REG_SP,0x71fff0);cpu.reg_write(UC_ARM_REG_LR,0x8fff0);cpu.emu_start(symbols[name],0x8fff0,count=10000)
 assert cpu.reg_read(UC_ARM_REG_PC)==0x8fff0
 return cpu.reg_read(UC_ARM_REG_R0)
cases=[]
def check(name,ok):
 if not ok:raise AssertionError(name)
 cases.append(name)
for value in range(256):
 check('signal byte '+str(value),call('Parse',1,1,value)==0 and call('Value')==int(value!=0x4b and value&1!=0))
 check('failed query invalidates byte '+str(value),call('Parse',0,1,value)==7 and call('Value')==0xffffffff)
for n in (0,2,4,257,0xffffffff):check('invalid output length '+str(n),call('Parse',1,n,1)==3 and call('Value')==0xffffffff)
check('null input invalidates output',call('Null')==3 and call('Value')==0xffffffff)
check('missing output rejected',call('Missing')==3)
check('nonzero BOOL supported',call('Parse',0xffffffff,1,1)==0 and call('Value')==1)
evidence=ROOT/'analysis/bluetooth-re/video-contract-validation.json';contract=json.loads(evidence.read_text());assert contract['passed']
assert all('Original camera signal byte '+str(n) in contract['cases'] for n in range(256))
original=ROOT/'My Device/DiskA/application/AV/LibVideo.dll'
assert contract['originalSHA256']==hashlib.sha256(original.read_bytes()).hexdigest()
report={'passed':True,'compiledARM':True,'caseCount':len(cases),'cases':cases,
 'sourceFilesSHA256':{p:hashlib.sha256((HERE/p).read_bytes()).hexdigest() for p in ('runtime/camera-signal.c','runtime/camera-signal.h','runtime/protocol.h')},
 'producerSHA256':hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),'originalLibVideoSHA256':contract['originalSHA256'],
 'originalContractSHA256':hashlib.sha256(evidence.read_bytes()).hexdigest(),
 'scope':'Production ARM parser for successful single-byte signal queries, with failed reads and malformed outputs refused; original ARM signal-byte contract tested separately.',
 'cameraOpened':False,'cameraPresented':False,'physicalReadiness':False}
(HERE.parent/'GMarket-replacement-v1-candidate/camera-signal-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({'passed':True,'caseCount':len(cases),'physicalReadiness':False}))
