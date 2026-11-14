"""Execute original Navigation caution map initialization, HMI command lookup and acceptance."""
from pathlib import Path
import sys,struct,json,hashlib
ROOT=Path(__file__).resolve().parents[2];sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import *
nav=ROOT/'My Device/DiskA/application/NAVI/HMA2Navi.exe';hmi=ROOT/'My Device/DiskA/Shared/HMI.dll'
u=Uc(UC_ARCH_ARM,UC_MODE_ARM)
for path in (nav,hmi):
 p=pefile.PE(str(path));image=p.get_memory_mapped_image();base=p.OPTIONAL_HEADER.ImageBase;u.mem_map(base,(len(image)+4095)&~4095);u.mem_write(base,image)
u.mem_map(0x700000,0x30000);obj=0x700000;ctx=0x700100;end=0x72fff0;stack=0x72f000
seen=[]
def hook(cpu,address,size,data):
 ret=0
 if address==0x1bf0c:ret=ctx
 elif address in (0x1c034,0x1f82c,0x1aecc,0x1b2f0,0x34630):
  seen.append(dict(function=hex(address),r0=cpu.reg_read(UC_ARM_REG_R0),r1=cpu.reg_read(UC_ARM_REG_R1),r2=cpu.reg_read(UC_ARM_REG_R2)))
 elif address==0x3cfa4:ret=1
 elif address==0x10007518:pass
 else:return
 cpu.reg_write(UC_ARM_REG_R0,ret);cpu.reg_write(UC_ARM_REG_PC,cpu.reg_read(UC_ARM_REG_LR))
u.hook_add(UC_HOOK_CODE,hook)
def call(entry,args=(),extra=()):
 u.reg_write(UC_ARM_REG_SP,stack);u.reg_write(UC_ARM_REG_LR,end)
 for r,v in zip((UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3),args):u.reg_write(r,v)
 if extra:u.mem_write(stack,struct.pack('<'+'I'*len(extra),*extra))
 u.emu_start(entry,end,count=5000);return u.reg_read(UC_ARM_REG_R0)
call(0x1f5648)
assert struct.unpack('<I',u.mem_read(0x232760+16,4))[0]==0x6fbb8
u.mem_write(obj,struct.pack('<I',0x213d80));u.mem_write(obj+0x28,struct.pack('<I',1));u.mem_write(0x700200,struct.pack('<I',0))
cases=[]
for name,msg,wp,lp,visible,want in [('Native Agree',0x111,5,0x41f,1,True),('Hidden caution safe',0x111,5,0x41f,0,False),('Packed WM_COMMAND wrong',0x111,0x41f0005,0,1,False),('BN_CLICKED wrong',0x111,5,0,1,False),('Other command ID wrong',0x111,99,0x41f,1,False),('Other notification wrong',0x111,5,0x420,1,False)]:
 seen.clear();u.mem_write(obj+0x28,struct.pack('<I',visible))
 result=call(0x100062e4,(obj,0x1234,msg,wp),(lp,0x700200));accepted=any(x['function']=='0x1c034' for x in seen)
 assert accepted==want,(name,result,seen)
 if accepted:
  assert seen[0]==dict(function='0x1c034',r0=ctx,r1=0,r2=1)
  assert seen[1]['function']=='0x1f82c' and seen[1]['r1']==200
  assert [x['function'] for x in seen][-2:]==['0x1aecc','0x1b2f0']
 cases.append(dict(case=name,command=[msg,wp,lp],visible=visible,hmiLookupMatched=bool(result),originalAcceptanceReached=accepted,trace=list(seen),passed=True))
# Actual skinned button path preserves public WS_DISABLED and private disabled bit.
ew=ROOT/'My Device/DiskA/Shared/ewclass.dll';pe=pefile.PE(str(ew));image=pe.get_memory_mapped_image();base=pe.OPTIONAL_HEADER.ImageBase
w=Uc(UC_ARCH_ARM,UC_MODE_ARM);w.mem_map(base,(len(image)+4095)&~4095);w.mem_write(base,image);w.mem_map(0x700000,0x30000)
style=0;sent=[]
def buttonhook(cpu,a,size,data):
 r=0
 if a==0x10011c80:
  index=cpu.reg_read(UC_ARM_REG_R1);r=style if index==0xfffffff0 else obj
 elif a==0x10011ce0:r=0x1234
 elif a==0x10011cd0:
  sent.append([cpu.reg_read(x) for x in (UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)])
 elif a in (0x10004d78,0x100125c4,0x10011fdc):pass
 else:return
 cpu.reg_write(UC_ARM_REG_R0,r);cpu.reg_write(UC_ARM_REG_PC,cpu.reg_read(UC_ARM_REG_LR))
w.hook_add(UC_HOOK_CODE,buttonhook)
for name,publicstyle,privateflags,want in [('Enabled real button',0x50000000,0,True),('Public disabled button',0x58000000,0,False),('Private disabled button',0x50000000,1,False),('Hidden real button',0x40000000,0,False)]:
 style=publicstyle;sent.clear();w.mem_write(obj,struct.pack('<I',5));w.mem_write(obj+0x20,struct.pack('<H',privateflags))
 w.reg_write(UC_ARM_REG_SP,stack);w.reg_write(UC_ARM_REG_LR,end)
 for reg,value in zip((UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3),(0x5678,0x201,1,(36<<16)|89)):w.reg_write(reg,value)
 w.emu_start(0x10002e64,end,count=3000);assert bool(sent)==want,(name,sent)
 if want:assert sent==[[0x1234,0x111,5,0x41f]],sent
 cases.append(dict(case=name,buttonMessage=[0x201,1,(36<<16)|89],normalParentNotifications=list(sent),passed=True))
report=dict(method=__doc__,physicalDeviceTested=False,nativeCrossProcessDeliveryTested=False,originalHashes={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in (nav,hmi,ew)},cases=cases)
(ROOT/'analysis/capabilities/agree-splash-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8');print(json.dumps(report,indent=2))
