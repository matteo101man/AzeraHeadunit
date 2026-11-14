"""Execute original LibRadio and LibSound ARM code at explicit import boundaries.
Analysis only: never loads a library into a native process or enables readiness.
"""
from pathlib import Path
import hashlib,json,struct,sys
ROOT=Path(__file__).resolve().parents[2];HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
regs=(UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)
sha=lambda path:hashlib.sha256(path.read_bytes()).hexdigest()
cases=[];traces=[]
def check(name,ok):
 if not ok:raise AssertionError(name)
 cases.append(name)
def image(name):
 path=ROOT/'analysis/emulator-tools/virtual-DiskA/application/AV'/name
 pe=pefile.PE(str(path));data=pe.get_memory_mapped_image();base=pe.OPTIONAL_HEADER.ImageBase
 cpu=Uc(UC_ARCH_ARM,UC_MODE_ARM);cpu.mem_map(base,(len(data)+4095)&~4095);cpu.mem_write(base,data);cpu.mem_map(0x700000,0x20000)
 return path,pe,cpu
radio,pe,cpu=image('LibRadio.dll');STATE=0x700000;packets=[];authority=[];backups=[]
def put(address,value):cpu.mem_write(address,struct.pack('<I',value&0xffffffff))
def word(offset):return struct.unpack('<I',cpu.mem_read(STATE+offset,4))[0]
def hook(u,address,size,unused):
 args=[u.reg_read(r) for r in regs]
 if address==0x710000:
  device,op,n,p=args;packets.append(bytes([device&255,n+1,op&255])+bytes(u.mem_read(p,n)) if n else bytes([device&255,1,op&255]));u.reg_write(UC_ARM_REG_R0,1)
 elif address==0x710004:authority.append(args[0]);u.reg_write(UC_ARM_REG_R0,args[0])
 elif address in (0x710008,0x71000c,0x710010):backups.append((address,args[0]));u.reg_write(UC_ARM_REG_R0,1)
 elif address==0x710014:pass # retail logging boundary
 elif address==0x104c5c:u.mem_write(args[0],bytes([args[1]&255])*args[2])
 elif address==0x104d28:u.mem_write(args[0],bytes(u.mem_read(args[1],args[2])))
 elif address==0x10472c:pass # auxiliary formatter band-selection boundary, not protocol logic
 elif address==0x104d90:u.reg_write(UC_ARM_REG_R0,len(bytes(u.mem_read(args[0],8)).split(b'\0')[0]))
 elif address==0x104770:pass # station-name character conversion boundary
 elif address==0x104d38:pass # security cookie check boundary
 else:return
 u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
cpu.hook_add(UC_HOOK_CODE,hook)
def reset(backup=0xffffffff):
 cpu.mem_write(STATE,bytes(0x10000));put(STATE+0xc,1);put(STATE+0x10,backup)
 for offset in (0x28,0x2c,0x30,0x34,0x40,0x44,0xac,0xb0,0xf4):put(STATE+offset,STATE+0x1000+offset*32)
 cpu.mem_write(0x107068,struct.pack('<I',0x710000));cpu.mem_write(0x107070,struct.pack('<I',0x710004));cpu.mem_write(0x107054,struct.pack('<I',0x710008));cpu.mem_write(0x107058,struct.pack('<I',0x71000c));cpu.mem_write(0x10705c,struct.pack('<I',0x710010));cpu.mem_write(0x107064,struct.pack('<I',0x710014))
 packets.clear();authority.clear();backups.clear()
def call(address,*args):
 for reg,value in zip(regs,args):cpu.reg_write(reg,value&0xffffffff)
 cpu.reg_write(UC_ARM_REG_SP,0x71ef00);cpu.reg_write(UC_ARM_REG_LR,0x71fff0);cpu.emu_start(address,0x71fff0,count=500000)
 assert cpu.reg_read(UC_ARM_REG_PC)==0x71fff0,hex(cpu.reg_read(UC_ARM_REG_PC))
 return cpu.reg_read(UC_ARM_REG_R0)
for band in (0x71,0x81,0x82):
 reset();result=call(0x1033b0,STATE,band)
 check(f'mode start {band:02x} packet order',packets==[bytes([band,1,0x60]),bytes([band,3,0x64,0,0])])
 check(f'mode start {band:02x} local mode and authority',result==1 and authority==[1] and word(0x14)==1 and word(0x10)==1 and cpu.mem_read(STATE+0x18,1)==bytes([band]))
 traces.append({'operation':'modeStart','band':band,'packets':[p.hex() for p in packets],'soundAuthorityCalls':authority[:]})
 for entry,expected in ((0x102e98,bytes([band,2,0x24,0])),(0x102ee4,bytes([band,2,0x25,0])),(0x102f30,bytes([band,1,0x27])),(0x102f5c,bytes([band,1,0x28]))):
  packets.clear();call(entry,STATE);check(f'serializer {entry:x} {band:02x}',packets==[expected])
 for slot in (0,1,6,7,255,256,0xffffffff):
  for entry,op in ((0x103078,0x29),(0x1030c4,0x2a)):
   packets.clear();call(entry,STATE,slot);check(f'preset byte truncation {entry:x} {band:02x} {slot}',packets==[bytes([band,2,op,slot&255])])
 authority.clear();packets.clear();backups.clear();call(0x10179c,STATE,0)
 check(f'mode end {band:02x} release and backup',authority==[0] and len(backups)==2 and word(0x10)==0 and word(0x14)==0 and not packets)
 reset();call(0x1033b0,STATE,band);authority.clear();packets.clear();call(0x10179c,STATE,1)
 check(f'mode end {band:02x} nonzero handoff preserves sound selector',not authority and not packets and word(0x14)==0)
reset();call(0x101000,STATE);check('exported lRadioInit is no-op',not packets and not authority and word(0x14)==0)
reset();call(0x101804,STATE);check('request mode start selector',packets==[bytes.fromhex('8f0101')])
for basic,preset in ((0,0),(0,1),(1,0),(1,1)):
 reset();cpu.mem_write(STATE+0x18,b'\x81');put(STATE+0x38,basic);put(STATE+0x3c,preset);call(0x103564,STATE)
 expected=([bytes.fromhex('81024981')] if not basic else [])+([bytes.fromhex('81024a81')] if not preset else [])
 check(f'missing status queries basic={basic} preset={preset}',packets==expected)
for band in (0x71,0x81,0x82):
 for reported in (1,16,73):
  reset();cpu.mem_write(STATE+0x18,bytes([band]));put(STATE+0x14,1)
  payload=bytes([band,0,1,2,3,4,5,0b101010])+bytes(64);cpu.mem_write(0x70e000,payload)
  bank=call(0x1023d4,STATE,band);call(0x103d1c,STATE,reported,0x70e000)
  preset_pointer=word(0x30)+bank*0xa8
  frequencies=struct.unpack('<6I',cpu.mem_read(preset_pointer,24))
  expected=tuple((53+v)*10 if band==0x71 else (1750+v*4+((0b101010>>v)&1))*5 for v in range(6))
  check(f'original six-slot preset decode {band:02x} declaredLength={reported}',frequencies==expected and word(0x3c)==1)
  traces.append({'operation':'presetDecode','band':band,'declaredApplicationPayloadLength':reported,'fixtureBytesProvided':len(payload),'frequencies':list(frequencies),'slotCount':6,'validityFlag':word(0x3c)})
sound,spe,s=image('LibSound.dll')
def soundcall(value,current=7,previous=2):
 s.mem_write(0x700000,bytes(8)+struct.pack('<2I',current,previous));s.reg_write(UC_ARM_REG_R0,0x700000);s.reg_write(UC_ARM_REG_R1,value&0xffffffff);s.reg_write(UC_ARM_REG_SP,0x71ef00);s.reg_write(UC_ARM_REG_LR,0x71fff0);s.emu_start(0x1014ac,0x71fff0,count=100)
 return s.reg_read(UC_ARM_REG_R0),struct.unpack('<2I',s.mem_read(0x700008,8))
for value in (0,1,3,0x22,0x23,0xffffffff):
 result,state=soundcall(value);check(f'sound authority local store {value}',(result,state)==((value,(value,7 if value else 2)) if value<=0x22 else (0xffffffff,(7,2))))
report={'passed':True,'caseCount':len(cases),'cases':cases,'traces':traces,'scope':'Original ARM LibRadio mode start/end, status query serializers, tune/seek/preset serializers and original LibSound local authority setter. Imports/logging/backup/memcpy/memset and auxiliary band formatter are explicit fixture boundaries; no native hardware readiness or physical car proof.',
 'sourceFilesSHA256':{str(path.relative_to(ROOT)):sha(path) for path in (radio,sound,Path(__file__))},'nativeRun':False,'physicalHardwareTested':False}
(HERE/'original-radio-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({'passed':True,'caseCount':len(cases)}))
