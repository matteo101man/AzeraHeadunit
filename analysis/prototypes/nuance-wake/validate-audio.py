"""ARM tests of private PCM callback adapter and original frame ABI."""
import sys,subprocess,struct,json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[3];HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
import pefile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import *
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe';build=HERE/'build';build.mkdir(exist_ok=True)
(build/'audio.ld').write_text('ENTRY(OfflineCallbacks)\nSECTIONS { . = 0x11000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) *(.comment*) *(.note*) } }')
subprocess.run([str(zig),'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O1','-ffreestanding','-fno-builtin','-c',str(HERE/'offline-audio.c'),'-o',str(build/'audio.o')],check=True,capture_output=True)
subprocess.run([str(zig),'build-exe',str(build/'audio.o'),'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',str(build/'audio.ld'),'-femit-bin='+str(build/'audio.elf'),'-fentry=OfflineCallbacks'],check=True,capture_output=True)
with (build/'audio.elf').open('rb') as f:
 e=ELFFile(f);segments=[(s['p_vaddr'],s.data()) for s in e.iter_segments() if s['p_type']=='PT_LOAD'];symbols={s.name:s['st_value'] for s in e.get_section_by_name('.symtab').iter_symbols()}
u=Uc(UC_ARCH_ARM,UC_MODE_ARM);u.mem_map(0x10000,0x20000)
for a,d in segments:u.mem_write(a,d)
for a in [0x20000000,0x30000000,0x40000000]:u.mem_map(a,0x10000)
S=0x20000000;PCM=S+0x1000;TABLE=S+0x100;PTR=S+0x200;COUNT=S+0x204;DONE=0x30000000
REG=[UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3]
def call(name,args):
 for r,v in zip(REG,args):u.reg_write(r,v)
 u.reg_write(UC_ARM_REG_SP,0x40008000);u.reg_write(UC_ARM_REG_LR,DONE);u.emu_start(symbols[name],DONE,count=10000);return u.reg_read(UC_ARM_REG_R0)
def word(a):return struct.unpack('<I',u.mem_read(a,4))[0]
u.mem_write(S,struct.pack('<6I',PCM,640,0,0,0,0));cases=[]
def check(name,condition):assert condition,name;cases.append({'case':name,'passed':True})
call('OfflineCallbacks',[TABLE,S]);check('original 36byte callback layout',word(TABLE)==36 and word(TABLE+4)==S and word(TABLE+20)==symbols['OfflineGetFrame'])
check('reject unverified rate',call('OfflineOpen',[S,8000])==1)
check('open 16000 and start',call('OfflineOpen',[S,16000])==0 and call('OfflineStart',[S])==0)
check('first320samples borrowed',call('OfflineGetFrame',[S,PTR,COUNT])==0 and word(PTR)==PCM and word(COUNT)==320)
check('wrong frame return rejected',call('OfflineReturnFrame',[S,PCM+2])==1 and word(S+8)==0)
check('matching return advances samples',call('OfflineReturnFrame',[S,PCM])==0 and word(S+8)==320)
call('OfflineGetFrame',[S,PTR,COUNT]);check('second frame byte offset',word(PTR)==PCM+640 and word(COUNT)==320)
call('OfflineReturnFrame',[S,PCM+640]);call('OfflineGetFrame',[S,PTR,COUNT]);check('EOF nullzero and no frame',word(PTR)==0 and word(COUNT)==0 and call('OfflineHasFrame',[S])==0)
call('OfflineStop',[S]);check('stop disables frames',call('OfflineHasFrame',[S])==0)
check('close resets private state',call('OfflineClose',[S])==0 and word(S+20)==0)
# Original Voice GetFrame wrapper demonstrates callback's two output arguments.
pe=pefile.PE(str(ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/HGAVoiceHandler.exe'));base=pe.OPTIONAL_HEADER.ImageBase;image=pe.get_memory_mapped_image()
v=Uc(UC_ARCH_ARM,UC_MODE_ARM);v.mem_map(base,(len(image)+4095)&~4095);v.mem_write(base,image)
for a in [S,DONE,0x40000000]:v.mem_map(a,0x10000)
v.mem_write(S,struct.pack('<I',0x12345678));seen=[]
def original_hook(m,a,size,user):
 if a==0x48FA4:
  seen.append([m.reg_read(r) for r in REG]);m.reg_write(UC_ARM_REG_R0,0);m.reg_write(UC_ARM_REG_PC,m.reg_read(UC_ARM_REG_LR))
 elif a==DONE:m.emu_stop()
v.hook_add(UC_HOOK_CODE,original_hook)
for r,value in zip(REG,[S,PTR,COUNT,0]):v.reg_write(r,value)
v.reg_write(UC_ARM_REG_SP,0x40008000);v.reg_write(UC_ARM_REG_LR,DONE);v.emu_start(0x4143C,DONE+4,count=1000)
check('original ARM GetFrame output order',len(seen)==1 and seen[0][:3]==[0x12345678,COUNT,PTR])
report={'scope':'Private memory adapter and original ARM wrapper ABI; no actual recognizer, recording, microphone or EOF engine behavior demonstrated','cases':cases}
(HERE/'audio-validation.json').write_text(json.dumps(report,indent=2),encoding='utf-8');print(json.dumps(report,indent=2))
