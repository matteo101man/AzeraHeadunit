"""Execute original LibSound serializers/parsers; explicit import fixtures only."""
from pathlib import Path
import hashlib,json,struct,sys
ROOT=Path(__file__).resolve().parents[2];HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
path=ROOT/'analysis/emulator-tools/virtual-DiskA/application/AV/LibSound.dll';pe=pefile.PE(str(path));data=pe.get_memory_mapped_image();base=pe.OPTIONAL_HEADER.ImageBase
cpu=Uc(UC_ARCH_ARM,UC_MODE_ARM);cpu.mem_map(base,(len(data)+4095)&~4095);cpu.mem_write(base,data);cpu.mem_map(0x700000,0x20000)
STATE=0x700000;PAYLOAD=0x70e000;REGS=[UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3];packets=[];cases=[];vectors=[]
def put(p,value):cpu.mem_write(p,struct.pack('<I',value&0xffffffff))
def word(offset):return struct.unpack('<I',cpu.mem_read(STATE+offset,4))[0]
def hook(u,pc,size,ctx):
 if pc==0x710000:
  dev,op,n,p=[u.reg_read(r) for r in REGS];assert n<=16
  packets.append(bytes((dev&255,n+1,op&255))+bytes(u.mem_read(p,n)));u.reg_write(UC_ARM_REG_R0,1)
 elif pc==0x710004:u.reg_write(UC_ARM_REG_R0,1)
 else:return
 u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
cpu.hook_add(UC_HOOK_CODE,hook)
def reset(mute=-3):
 cpu.mem_write(STATE,bytes(0x1000));put(STATE+0x18,STATE+0x100);put(STATE+0x1c,STATE+0x110);put(STATE+0x2c,mute)
 put(0x104034,0x710000);put(0x104038,0x710004);packets.clear()
def call(address,*args):
 for reg,value in zip(REGS,list(args)+[0]*4):cpu.reg_write(reg,value&0xffffffff)
 cpu.reg_write(UC_ARM_REG_SP,0x71ef00);cpu.reg_write(UC_ARM_REG_LR,0x71fff0);cpu.emu_start(address,0x71fff0,count=200000)
 assert cpu.reg_read(UC_ARM_REG_PC)==0x71fff0;return cpu.reg_read(UC_ARM_REG_R0)
def check(name,value):
 assert value,name;cases.append(name)
for value in [*range(64),255,256,0xffffffff]:
 reset();call(0x101a50,STATE,value);check('direct volume '+str(value),packets==[bytes((0xd0,3,0xa1,value&255,1))])
 if value<64:vectors.append(dict(operation='volume',value=value,packet=packets[0].hex()))
for value in [0,1,2,0x99,255,256]:
 reset();call(0x101880,STATE,value);check('mute serializer '+str(value),packets==[bytes((0xd0,2,0xa2,value&255))]);vectors.append(dict(operation='muteCode',value=value,packet=packets[0].hex()))
reset();call(0x1014e4);check('basic query',packets==[bytes.fromhex('d00149')]);vectors.append(dict(operation='query',packet=packets[0].hex()))
for value in range(256):
 for previous in [-3,-2,-1]:
  reset(previous);cpu.mem_write(PAYLOAD,bytes((value,)));call(0x1015a4,STATE,1,PAYLOAD)
  check('volume status %d previous %d'%(value,previous),word(0x3c)==value&63 and word(0x2c)==((-3 if previous==-3 else -1)&0xffffffff))
for volume in range(64):
 for mute in [0,1,2,0x99]:
  reset();payload=bytes((volume,mute,0x80,5,6,7,8,9,0,10,11,12));cpu.mem_write(PAYLOAD,payload);call(0x101d88,STATE,12,PAYLOAD)
  expected=-1 if mute==1 else -3 if mute==0x99 else -2
  check('full status %d mute %d'%(volume,mute),word(0x3c)==volume and word(0x2c)==expected&0xffffffff and word(0x50)==1 and bytes(cpu.mem_read(STATE+0x100,2))==payload[3:5] and bytes(cpu.mem_read(STATE+0x110,4))==payload[5:9])
for length in range(12):
 reset();cpu.mem_write(PAYLOAD,bytes((17,1))+bytes(10));call(0x101d88,STATE,length,PAYLOAD)
 check('original accepts short declaration with backing bytes '+str(length),word(0x3c)==17 and word(0x50)==1)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
report=dict(passed=True,caseCount=len(cases),cases=cases,vectors=vectors,sourceSHA256={str(p.relative_to(ROOT)):sha(p) for p in [Path(__file__),path]},originalLibSoundARMExecuted=True,nativeRun=False,physicalAudioTested=False,
 scope='Original ARM serializers and scalar/basic parsers; lCommSendData/logging are explicit fixtures. Short-declaration cases always provide 12 backing bytes and establish missing length validation, not an access violation or physical attack.')
(HERE/'original-sound-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ['cases','vectors','sourceSHA256']},indent=2))
