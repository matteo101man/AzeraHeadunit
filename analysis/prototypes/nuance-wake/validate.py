"""Build/test ARM dialog bridge with explicit API fixtures, not speech fixtures."""
import sys,subprocess,struct,json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[3];HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import *
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe';build=HERE/'build';build.mkdir(exist_ok=True)
(build/'layout.ld').write_text('ENTRY(NuanceProbeDialog)\nSECTIONS { . = 0x11000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) *(.comment*) *(.note*) } }')
common=[str(zig),'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm']
subprocess.run(common+['-O1','-ffreestanding','-fno-builtin','-fno-stack-protector','-c',str(HERE/'bridge.c'),'-o',str(build/'bridge.o')],check=True,capture_output=True)
subprocess.run([str(zig),'build-exe',str(build/'bridge.o'),'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',str(build/'layout.ld'),'-femit-bin='+str(build/'bridge.elf'),'-fentry=NuanceProbeDialog'],check=True,capture_output=True)
with (build/'bridge.elf').open('rb') as f:
 elf=ELFFile(f);entry=elf.header['e_entry'];segments=[(s['p_vaddr'],s.data()) for s in elf.iter_segments() if s['p_type']=='PT_LOAD']
REG=[UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3]
API=0x20000000;DEV=API+0x100;DIALOG=API+0x200;RESULT=API+0x300;CHOICE=API+0x400;VALUES=API+0x500;TEXT=API+0x600;CALL=0x30000000;DONE=CALL+0x200
NAMES=['reset','add','commit','create_dialog','run','create_result','choice','slot','close_result','close_dialog']
def test(name,expected,phrase='hey jarvis',choice='>s.line_userselection<',count=1,fail=None,owner=1):
 u=Uc(UC_ARCH_ARM,UC_MODE_ARM);u.mem_map(0x10000,0x20000)
 for a,d in segments:u.mem_write(a,d)
 for a in [API,CALL,0x40000000]:u.mem_map(a,0x10000)
 def put(a,v):u.mem_write(a,struct.pack('<I',v))
 def string(a):return bytes(u.mem_read(a,128)).split(b'\0')[0].decode()
 for i,n in enumerate(NAMES):put(API+i*4,CALL+i*16)
 u.mem_write(CHOICE,choice.encode()+b'\0');u.mem_write(TEXT,phrase.encode()+b'\0');put(VALUES,TEXT)
 calls=[]
 def hook(m,a,size,user):
  if a==DONE:m.emu_stop();return
  if CALL<=a<CALL+len(NAMES)*16:
   i=(a-CALL)//16;n=NAMES[i];args=[m.reg_read(r) for r in REG];calls.append(n);ret=7 if fail==n else 0
   if n in ['reset','add','commit','create_dialog']:assert args[0]==DEV
   if n=='add':
    assert string(args[1])=='s.line_userselection' and args[3]==2
    ptrs=struct.unpack('<2I',m.mem_read(args[2],8));assert [string(p) for p in ptrs]==['hey jarvis','HEY JARVIS']
   if n=='create_dialog' and not ret:assert string(args[1])=='LineSelUser';put(args[2],DIALOG)
   if n=='create_result' and not ret:put(args[1],RESULT)
   if n=='choice' and not ret:put(args[1],CHOICE)
   if n=='slot' and not ret:assert string(args[1])=='s.line_userselection';put(args[2],VALUES);put(args[3],count)
   m.reg_write(UC_ARM_REG_R0,ret);m.reg_write(UC_ARM_REG_PC,m.reg_read(UC_ARM_REG_LR))
 u.hook_add(UC_HOOK_CODE,hook)
 for r,v in zip(REG,[API,DEV,owner,0]):u.reg_write(r,v)
 u.reg_write(UC_ARM_REG_SP,0x40008000);u.reg_write(UC_ARM_REG_LR,DONE);u.emu_start(entry,DONE+4,count=20000)
 result=u.reg_read(UC_ARM_REG_R0);result=result-2**32 if result>=2**31 else result
 assert result==expected,(name,result,expected)
 if 'create_result' in calls and fail!='create_result':assert 'close_result' in calls
 if 'run' in calls:assert 'close_dialog' in calls
 return {'case':name,'result':result,'passed':True}
cases=[test('exact lower case result fixture',1),test('exact upper case result fixture',1,phrase='HEY JARVIS'),test('wrong semantic choice',0,choice='>cancel<'),test('noise is not phrase',0,phrase='noise'),test('extra words rejected',0,phrase='hey jarvis stop'),test('multiple values rejected',0,count=2),test('empty values rejected',0,count=0),test('unverified private owner rejected',-1,owner=0),test('run error cleanup',-6,fail='run'),test('slot error cleanup',-9,fail='slot'),test('result close failure',-10,fail='close_result'),test('dialog close failure',-11,fail='close_dialog')]
report={'scope':'Compiled ARM bridge with API result fixtures only. No actual model, voice recording, recognition or wake detection claimed. Original wrapper ABI is separately tested by nuance-wrapper-abi-probe.py.','cases':cases}
(HERE/'validation.json').write_text(json.dumps(report,indent=2),encoding='utf-8');print(json.dumps(report,indent=2))
