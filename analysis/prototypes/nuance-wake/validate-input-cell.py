"""Original SpeechPAK input Open bridge ARM proof: HANDLE* ABI, no engine/hardware."""
import sys,struct,json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[3];HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import *
p=pefile.PE(str(ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/speechpak_hyundai_api.dll'));image=p.get_memory_mapped_image();BASE=p.OPTIONAL_HEADER.ImageBase
REG=[UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3];OBJ=0x20000000;USER=OBJ+0x100;PRIVATE=OBJ+0x200;CALL=0x30000000;DONE=CALL+0x100;STACK=0x40008000
cases=[]
for returned in [0,1]:
 u=Uc(UC_ARCH_ARM,UC_MODE_ARM);u.mem_map(BASE,(len(image)+4095)&~4095);u.mem_write(BASE,image)
 for a in [OBJ,CALL,0x40000000]:u.mem_map(a,0x10000)
 def put(a,v):u.mem_write(a,struct.pack('<I',v))
 def word(a):return struct.unpack('<I',u.mem_read(a,4))[0]
 put(STACK+0x14,USER);seen=[]
 def code(m,a,size,unused):
  if a==DONE:m.emu_stop();return
  if a==BASE+0x91A0:ret=0
  elif a==CALL:
   args=[m.reg_read(r) for r in REG];seen.append(args[:2]);assert args[:2]==[BASE+0x6AAE8,16000]
   if not returned:put(args[0],PRIVATE)
   ret=returned
  else:return
  m.reg_write(UC_ARM_REG_R0,ret);m.reg_write(UC_ARM_REG_PC,m.reg_read(UC_ARM_REG_LR))
 u.hook_add(UC_HOOK_CODE,code)
 for r,v in zip(REG,[OBJ,16000,CALL,CALL]):u.reg_write(r,v)
 u.reg_write(UC_ARM_REG_SP,STACK);u.reg_write(UC_ARM_REG_LR,DONE);u.emu_start(BASE+0x21500,DONE+4,count=200)
 assert seen and word(OBJ+0x30)==BASE+0x6AAE8 and word(USER)==0
 assert u.reg_read(UC_ARM_REG_R0)==(0 if not returned else 0x87602001)
 assert word(BASE+0x6AAE8)==(PRIVATE if not returned else 0)
 cases.append(dict(case='Original input Open '+('accepted' if not returned else 'reject maps to87602001'),passed=True,callback_cell=hex(BASE+0x6AAE8),rate=16000,provided_userdata_ignored=True))
report=dict(scope='Original ARM input bridge only; fake callback validates writable HANDLEcell ABI, not model recognition.',cases=cases)
(HERE/'input-cell-validation.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8');print(json.dumps(report,indent=2))
