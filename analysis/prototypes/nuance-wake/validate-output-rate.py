"""Original ARM output-adapter and PPL sample-rate setter evidence; no engine run."""
from pathlib import Path
import sys, struct, json
ROOT=Path(__file__).resolve().parents[3];HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import *
p=pefile.PE(str(ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/speechpak_hyundai_api.dll'))
image=p.get_memory_mapped_image();BASE=p.OPTIONAL_HEADER.ImageBase
OBJ=0x20000000;ADAPTER=OBJ+0x100;PAK=OBJ+0x300;VT=OBJ+0x400;CALL=0x30000000;DONE=CALL+0x100;STACK=0x40008000
regs=[UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3]
cases=[]
def machine():
 u=Uc(UC_ARCH_ARM,UC_MODE_ARM);u.mem_map(BASE,(len(image)+4095)&~4095);u.mem_write(BASE,image)
 for a in [OBJ,CALL,0x40000000]:u.mem_map(a,0x10000)
 return u
def put(u,a,v):u.mem_write(a,struct.pack('<I',v))
def word(u,a):return struct.unpack('<I',u.mem_read(a,4))[0]
for rate in [0,22050]:
 u=machine();put(u,ADAPTER,VT);put(u,VT+0x4c,0);put(u,OBJ+8,rate);put(u,OBJ+0x1c,CALL);put(u,OBJ+0x20,CALL)
 for offset in range(0x24,0x3c,4):put(u,OBJ+offset,CALL)
 opened=[];fault_cleanup=[]
 def hook(m,a,size,unused):
  if a==DONE:m.emu_stop();return
  if a==BASE+0x9290:ret=ADAPTER
  elif a==BASE+0x91a0:ret=0
  elif a==CALL:
   opened.append([m.reg_read(UC_ARM_REG_R0),m.reg_read(UC_ARM_REG_R1)]);ret=0
  elif a==BASE+0x1a534:
   fault_cleanup.append(m.reg_read(UC_ARM_REG_R2));m.emu_stop();return
  else:return
  m.reg_write(UC_ARM_REG_R0,ret);m.reg_write(UC_ARM_REG_PC,m.reg_read(UC_ARM_REG_LR))
 u.hook_add(UC_HOOK_CODE,hook)
 for r,v in zip(regs,[OBJ,0,OBJ+0x500,0]):u.reg_write(r,v)
 u.reg_write(UC_ARM_REG_SP,STACK);u.reg_write(UC_ARM_REG_LR,DONE)
 u.emu_start(BASE+0x1a490,DONE+4,count=250)
 if rate==0:
  assert not opened and fault_cleanup==[0]
  cases.append(dict(case='Zero output rate returns before vtable; caller attempts NULL cleanup',passed=True,cleanup_target=0))
 else:
  assert opened==[[CALL,22050]] and not fault_cleanup and u.reg_read(UC_ARM_REG_R0)==0
  assert word(u,OBJ+0x500)==ADAPTER+4
  cases.append(dict(case='Positive output rate invokes Open and returns valid output interface',passed=True,rate=22050))
u=machine();put(u,OBJ+0x14,PAK);put(u,PAK,VT);put(u,VT+0x7c,BASE+0x8ef8);put(u,ADAPTER,VT);put(u,VT+0x4c,CALL)
def hook(m,a,size,unused):
 if a==BASE+0xa174:m.emu_stop();return
 if a==CALL:m.reg_write(UC_ARM_REG_R0,0);m.reg_write(UC_ARM_REG_PC,m.reg_read(UC_ARM_REG_LR))
u.hook_add(UC_HOOK_CODE,hook);u.reg_write(UC_ARM_REG_R7,OBJ);u.reg_write(UC_ARM_REG_R6,ADAPTER);u.reg_write(UC_ARM_REG_SP,STACK)
u.emu_start(BASE+0xa128,DONE,count=100)
assert word(u,PAK+0x58)==22000 and u.reg_read(UC_ARM_REG_R0)==0
cases.append(dict(case='Original PPL fallback-rate branch invokes actual PAK setter',passed=True,engine_output_rate=22000))
voice=pefile.PE(str(ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/HGAVoiceHandler.exe'))
vb=voice.get_memory_mapped_image();vbase=voice.OPTIONAL_HEADER.ImageBase
u=Uc(UC_ARCH_ARM,UC_MODE_ARM);u.mem_map(vbase,(len(vb)+4095)&~4095);u.mem_write(vbase,vb)
for a in [OBJ,CALL,0x40000000]:u.mem_map(a,0x10000)
ctx=OBJ+0x100;put(u,OBJ,ctx);put(u,ctx,PAK);put(u,ctx+0x13c,OBJ+0x600);put(u,ctx+0x140,123)
literal=struct.unpack_from('<I',vb,0x4524c-vbase)[0];put(u,literal+0x2c,OBJ+0x700)
pplcalls=[]
def hook(m,a,size,unused):
 if a==0x44ff8:m.emu_stop();return
 if a==0x49094:
  args=[m.reg_read(r) for r in regs];pplcalls.append(args)
  put(m,args[3],OBJ+0x800+len(pplcalls)*16)
  m.reg_write(UC_ARM_REG_R0,0);m.reg_write(UC_ARM_REG_PC,m.reg_read(UC_ARM_REG_LR))
u.hook_add(UC_HOOK_CODE,hook);u.reg_write(UC_ARM_REG_R8,OBJ);u.reg_write(UC_ARM_REG_SP,STACK)
u.emu_start(0x44fa0,CALL,count=100)
assert pplcalls==[[PAK,0,0,OBJ+0x700],[PAK,OBJ+0x600,123,ctx+4]]
cases.append(dict(case='Actual factory ARM calls empty PPL then prompts PPL before CNC',passed=True,calls=pplcalls))
report=dict(scope='Original ARM paths with allocation/base-init/output callback mocked; no acoustic model, native DLL or hardware proof.',cases=cases)
(HERE/'output-rate-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
