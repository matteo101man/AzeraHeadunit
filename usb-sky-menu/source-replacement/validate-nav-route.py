"""Verify MCU-to-navigation routes against the original ARM dispatcher."""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
import pefile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_PC,UC_ARM_REG_SP,UC_ARM_REG_LR
BUILD=HERE/'build/nav-route-tests';BUILD.mkdir(parents=True,exist_ok=True)
(BUILD/'harness.c').write_text('''#include "../../runtime/legacy.c"
#include "../../runtime/nav-route.c"
GM_LEGACY registry;GM_LEGACY_INPUT input;GM_LEGACY_OUTPUT output;GM_U8 packet[257];
void Entry(void){gm_legacy_reset(&registry);}
void Reset(void){gm_legacy_reset(&registry);}
GM_U32 Copy(GM_U32 tag,GM_U32 n){return gm_legacy_copy(&input,tag,n,packet);}
GM_U32 Register(GM_U32 id,GM_U32 window,int authenticated){return gm_legacy_register(&registry,id,window,authenticated);}
GM_U32 Route(GM_U32 n,int trusted){return gm_route_navigation(&registry,packet,n,trusted);}
GM_U32 Take(void){return gm_legacy_take(&registry,&output);}
GM_U32 Size(void){return sizeof registry;}
GM_U32 InputSize(void){return sizeof input;}
void Disconnect(void){gm_legacy_disconnect(&registry);}
void Fill(void){registry.count=8;}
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
cpu=Uc(UC_ARCH_ARM,UC_MODE_ARM);cpu.mem_map(0x10000,0x80000);cpu.mem_map(0x700000,0x20000)
for a,data in sections:cpu.mem_write(a,data)
regs=(UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)
def call(name,*args):
 for r,a in zip(regs,args):cpu.reg_write(r,a&0xffffffff)
 cpu.reg_write(UC_ARM_REG_SP,0x71ef00);cpu.reg_write(UC_ARM_REG_LR,0x8fff0)
 cpu.emu_start(symbols[name],0x8fff0,count=200000);return cpu.reg_read(UC_ARM_REG_R0)
def data(name,n):return bytes(cpu.mem_read(symbols[name],n))
def outputs():
 out=[]
 while call('Take')==0:
  window,tag,n=struct.unpack('<3I',data('output',12));out.append((window,tag,data('output',12+n)[12:]))
 return out
cases=[]
def check(name,condition):
 if not condition:raise AssertionError(name)
 cases.append({'name':name,'passed':True})
call('Entry')
for tag,n,p in ((0,1,b'\x60'),(123,1,b'\xff'),(0,0,b''),(0,2,b'\xe0\x01'),(1,3,b'\xe0\x01\x12'),(0,4,b'\xe0\x01\x12\x00'),(0,258,b'\x00')):
 if p:cpu.mem_write(symbols['packet'],p)
 before=data('input',call('InputSize'));check(f'invalid COPYDATA {tag}:{n}:{p.hex()}',call('Copy',tag,n)==3 and data('input',call('InputSize'))==before)
for id in (0x40,0x60,0x70):
 cpu.mem_write(symbols['packet'],bytes([id]));check('one byte registration '+str(id),call('Copy',123,1)==1 and struct.unpack('<3I',data('input',12))==(1,123,1))
cpu.mem_write(symbols['packet'],bytes([0xe0,1,0x12]));check('application packet distinguished',call('Copy',0,3)==1 and struct.unpack('<3I',data('input',12))==(2,0,3))
cpu.mem_write(symbols['packet'],b'\x00'*3);check('admission owns copied bytes',data('input',15)[12:]==bytes([0xe0,1,0x12]))
for id,window,auth in ((0x60,0,1),(0x60,123,0),(0xff,123,1)):
 before=data('registry',call('Size'));check(f'reject untrusted registration {id}:{window}:{auth}',call('Register',id,window,auth) in (3,8) and data('registry',call('Size'))==before)
original=ROOT/'My Device/DiskA/application/UComH_New.exe';pe=pefile.PE(str(original));base=pe.OPTIONAL_HEADER.ImageBase;image=pe.get_memory_mapped_image()
oem=Uc(UC_ARCH_ARM,UC_MODE_ARM);oem.mem_map(base,(len(image)+4095)&~4095);oem.mem_write(base,image);oem.mem_map(0x700000,0x20000)
maps=json.loads((ROOT/'analysis/bluetooth-re/ordinal-maps.json').read_text())
iat=next(i.address for d in pe.DIRECTORY_ENTRY_IMPORT for i in d.imports if (i.name.decode() if i.name else maps[d.dll.decode().lower()][str(i.ordinal)])=='SendMessageW')
STUB=0x704000;APP=0x700000;oem.mem_write(STUB,bytes.fromhex('0ef0a0e1'));oem.mem_write(iat,struct.pack('<I',STUB))
native=[];handles={}
def hook(u,address,size,unused):
 if address==0x15a9c:u.reg_write(UC_ARM_REG_R0,handles.get(u.reg_read(UC_ARM_REG_R1),0))
 elif address==0x225bc:
  u.mem_write(u.reg_read(UC_ARM_REG_R0),bytes(8))
 elif address in (0x225f8,0x14550):pass
 elif address==STUB:
  assert u.reg_read(UC_ARM_REG_R1)==0x4a and u.reg_read(UC_ARM_REG_R2)==0
  tag,n,p=struct.unpack('<3I',u.mem_read(u.reg_read(UC_ARM_REG_R3),12))
  native.append((u.reg_read(UC_ARM_REG_R0),tag,bytes(u.mem_read(p,n))));u.reg_write(UC_ARM_REG_R0,1)
 else:return
 u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
oem.hook_add(UC_HOOK_CODE,hook)
def introduction(nav,media):
 handles.clear();handles.update({0x60:nav,0x70:media});native.clear();oem.mem_write(APP,bytes(1024))
 oem.reg_write(UC_ARM_REG_R0,APP);oem.reg_write(UC_ARM_REG_SP,0x71ef00);oem.reg_write(UC_ARM_REG_LR,0x71fff0)
 oem.emu_start(0x179f0,0x71fff0,count=100000);return list(native)
PACKET=0x706000

def original_route(p):
 handles.clear();handles.update({0x60:123});native.clear();oem.mem_write(APP,bytes(2048));oem.mem_write(PACKET,p)
 for reg,arg in zip(regs,(APP,PACKET,len(p))):oem.reg_write(reg,arg)
 oem.reg_write(UC_ARM_REG_SP,0x71ef00);oem.reg_write(UC_ARM_REG_LR,0x71fff0)
 oem.emu_start(0x215e0,0x71fff0,count=100000)
 assert oem.reg_read(UC_ARM_REG_PC)==0x71fff0
 return [x for x in native if x[0]==123]

routed=((0xe0,0xde),(0x60,0x7e),(0x71,0x59),(0x81,0x59),(0x82,0x59))
for device,function in routed:
 for size in (3,4,7,257):
  p=bytes([device,size-2,function])+bytes((i*37)&255 for i in range(size-3))
  call('Reset');call('Register',0x60,123,1);outputs();cpu.mem_write(symbols['packet'],p)
  check(f'route admitted {device:x}:{function:x}:{size}',call('Route',size,1)==1)
  check(f'original ARM route parity {device:x}:{function:x}:{size}',outputs()==original_route(p)==[(123,0,p)])
  cpu.mem_write(symbols['packet'],bytes(size))
for p in (b'',b'\xe0\x01',b'\xe0\x00\xde',b'\xe0\x01\xde\x00'):
 call('Reset');call('Register',0x60,123,1);outputs()
 if p:cpu.mem_write(symbols['packet'],p)
 before=data('registry',call('Size'));check('malformed route '+p.hex(),call('Route',len(p),1)==3 and data('registry',call('Size'))==before)
call('Reset');call('Register',0x60,123,1);outputs();cpu.mem_write(symbols['packet'],bytes.fromhex('e001de'))
before=data('registry',call('Size'));check('untrusted MCU origin rejected',call('Route',3,0)==8 and data('registry',call('Size'))==before)
call('Reset');check('absent navigation unavailable',call('Route',3,1)==2)
call('Register',0x60,123,1);outputs();call('Fill');before=data('registry',call('Size'))
check('full routing queue unchanged',call('Route',3,1)==4 and data('registry',call('Size'))==before)
call('Reset');call('Register',0x60,123,1);outputs()
for device in range(256):
 p=bytes([device,1,0x59]);cpu.mem_write(symbols['packet'],p)
 result=call('Route',3,1)
 check('function 59 device allowlist '+str(device),result==(1 if device in (0x71,0x81,0x82) else 2))
 outputs()
for device,function in ((0xe0,0xdd),(0x60,0x7d),(0x71,0x58),(0x81,0x58),(0x82,0x58)):
 cpu.mem_write(symbols['packet'],bytes([device,1,function]));before=data('registry',call('Size'))
 check('adjacent function not invented '+str((device,function)),call('Route',3,1)==2 and data('registry',call('Size'))==before)
call('Reset');call('Register',0x60,123,1);outputs();p=bytes.fromhex('e002de73');cpu.mem_write(symbols['packet'],p);call('Route',4,1);cpu.mem_write(symbols['packet'],bytes(4))
check('queued event owns its payload',outputs()==[(123,0,p)])
for i in range(8):cpu.mem_write(symbols['packet'],bytes.fromhex('e001de'));check('bounded routing '+str(i),call('Route',3,1)==1)
check('routing refuses ninth event',call('Route',3,1)==4)
call('Disconnect');check('disconnect drops pending events and authority',data('registry',call('Size'))==bytes(call('Size')))
report={'passed':True,'compiledARM':True,'caseCount':len(cases),'cases':cases,'scope':'Five direct MCU-to-navigation routes compared with original ARM dispatcher and serializer; OS lock, lookup, log and send boundaries simulated',
 'navRouteSHA256':hashlib.sha256((HERE/'runtime/nav-route.c').read_bytes()).hexdigest(),'navRouteHeaderSHA256':hashlib.sha256((HERE/'runtime/nav-route.h').read_bytes()).hexdigest(),
 'productionLegacySHA256':hashlib.sha256((HERE/'runtime/legacy.c').read_bytes()).hexdigest(),
 'originalSHA256':hashlib.sha256(original.read_bytes()).hexdigest(),'physicalHardwareTested':False,'fullNavigationCompatibilityTested':False}
(HERE.parent/'GMarket-replacement-v1-candidate/nav-route-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','compiledARM','caseCount','scope')},indent=2))
