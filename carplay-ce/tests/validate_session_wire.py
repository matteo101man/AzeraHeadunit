"""Production ARMv4T codec against unchanged pinned LIVI typed wire decoder.
No phone, authentication, network or session lifecycle is simulated here.
"""
from pathlib import Path
import ctypes as ct,hashlib,json,random,re,struct,subprocess,sys
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;OUT=HERE/'build/session-wire-tests';OUT.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
meta=json.loads((HERE/'build/csm-tests/oracle-build.json').read_text());assert meta['passed']
pins=dict(meta['sourceSHA256'])
for p,d in pins.items():assert sha(ROOT/p)==d,p
rlib=HERE/'build/csm-tests/libiap2_csm.rlib';assert sha(rlib)==meta['librarySHA256']
for p in [HERE/n for n in ['csm.c','csm.h','session-wire.c','session-wire.h','tests/session-oracle.rs']]+[Path(__file__),rlib]:pins[str(p.relative_to(ROOT))]=sha(p)
def run(cmd):
 r=subprocess.run([str(x) for x in cmd],capture_output=True);assert r.returncode==0,r.stderr.decode(errors='replace')
run(['rustc','--edition=2024','-O',HERE/'tests/session-oracle.rs','--extern','iap2_csm='+str(rlib),'-o',OUT/'oracle.exe'])
def expand(p):return re.sub(r'^#include "([^"\n]+)"',lambda m:expand(p.parent/m[1] if (p.parent/m[1]).is_file() else HERE/m[1]),p.read_text(),flags=re.M)
(OUT/'harness.c').write_text(expand(HERE/'csm.c')+'\n'+expand(HERE/'session-wire.c')+'\nCP_CSM_BUILD build;CP_SESSION_WIRE decoded;\nuint32_t Seed(void){return sizeof decoded;}\n')
(OUT/'layout.ld').write_text('ENTRY(Seed)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
run([zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O1','-ffreestanding','-fno-builtin','-c',OUT/'harness.c','-o',OUT/'harness.o'])
run([zig,'build-exe',OUT/'harness.o','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',OUT/'layout.ld','-fentry=Seed','-femit-bin='+str(OUT/'harness.elf')])
u=Uc(UC_ARCH_ARM,UC_MODE_ARM);u.mem_map(0x10000,0x500000);u.mem_map(0x700000,0x100000)
with (OUT/'harness.elf').open('rb') as f:
 e=ELFFile(f);symbols={s.name:s['st_value'] for s in e.get_section_by_name('.symtab').iter_symbols()}
 for s in e.iter_sections():
  if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS':u.mem_write(s['sh_addr'],s.data())
def call(name,*args):
 for reg,n in zip([UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3],list(args)+[0]*4):u.reg_write(reg,n)
 for i,n in enumerate(args[4:]):u.mem_write(0x7ff000+i*4,struct.pack('<I',n))
 u.reg_write(UC_ARM_REG_SP,0x7ff000);u.reg_write(UC_ARM_REG_LR,0x500000);u.emu_start(symbols[name],0x500000,count=1000000);assert u.reg_read(UC_ARM_REG_PC)==0x500000,name
 return u.reg_read(UC_ARM_REG_R0)
class Text(ct.LittleEndianStructure):_fields_=[('offset',ct.c_uint32),('bytes',ct.c_uint32)]
class Avail(ct.LittleEndianStructure):_fields_=[('present',ct.c_uint32),('has_available',ct.c_uint32),('available',ct.c_uint32),('identifier',Text)]
class Decoded(ct.LittleEndianStructure):
 _fields_=[('id',ct.c_uint32),('present',ct.c_uint32),('availability',Avail*2),('ip_count',ct.c_uint32*2),('ip',(Text*8)*2)]+[(n,Text) for n in ['bluetooth_id','usb_id','ssid','passphrase','device_id','public_key','source_version','sdk_version','asset_id']]+[(n,ct.c_uint32) for n in ['wireless_present','channel','security','port','mutual_authentication','asset_version']]
assert call('Seed')==ct.sizeof(Decoded)
DATA=0x710000;PTRS=0x740000;STR=0x741000;build=symbols['build'];decoded=symbols['decoded']
def param(i,p):return struct.pack('>HH',len(p)+4,i)+p
def frame(i,p):return struct.pack('>HHH',0x4040,len(p)+6,i)+p
def string(s):return s.encode()+b'\0'
def readbuild():return bytes(u.mem_read(build+8,struct.unpack('<I',u.mem_read(build,4))[0]))
def decode(p):
 u.mem_write(DATA,p);r=call('cp_session_decode',DATA,len(p),decoded)
 return r,Decoded.from_buffer_copy(bytes(u.mem_read(decoded,ct.sizeof(Decoded))))
def text(p,t):return p[t.offset:t.offset+t.bytes].decode()
vectors=[];rng=random.Random(0x4301)
for i in range(160):
 ips=[f'fd00::{j+1:x}' if j%2 else f'192.168.7.{j+1}' for j in range(i%9)];ipbytes=param(0,b''.join(string(s) for s in ips)) if ips else b'';port=rng.randrange(2**32)
 u.mem_write(STR,b'\0'*2048)
 for j,s in enumerate(ips):u.mem_write(STR+j*128,string(s))
 u.mem_write(PTRS,struct.pack('<8I',*[STR+j*128 for j in range(8)]));u.mem_write(STR+1100,string('Azera-test'))
 assert call('cp_session_wired_start',build,PTRS,len(ips),128,port,STR+1100,64)==0
 p=readbuild();assert p==frame(0x4301,param(0,ipbytes)+param(2,struct.pack('>I',port))+param(3,string('Azera-test')))
 r,d=decode(p);assert r==0 and d.ip_count[0]==len(ips) and d.port==port and text(p,d.device_id)=='Azera-test'
 assert [text(p,d.ip[0][j]) for j in range(len(ips))]==ips;vectors.append(p)
 assert call('cp_session_wired_availability',build,i%2,STR+1100,64)==0
 p=readbuild();assert p==frame(0x4300,param(0,param(0,bytes([i%2]))+param(1,string('Azera-test'))))
 r,d=decode(p);assert r==0 and d.availability[0].available==i%2 and text(p,d.availability[0].identifier)=='Azera-test';vectors.append(p)
# Every optional start field, both groups, repeated addresses, UTF-8, enum widths.
p=frame(0x4301,param(0,param(0,string('fe80::1')))+param(1,param(0,string('Azera'))+param(1,string('fixture-pass'))+param(2,b'\x24')+param(3,string('192.168.2.1')+string('fd00::2'))+param(4,b'\x03'))+param(2,struct.pack('>I',49152))+b''.join(param(i,string(s)) for i,s in [(3,'headunit'),(4,'test-key'),(5,'v1'),(6,'sdk')])+param(7,param(0,string('asset-α'))+param(1,struct.pack('>I',0x89abcdef)))+param(8,b'\x01'))
r,d=decode(p);assert r==0 and d.present==511 and list(d.ip_count)==[1,2] and d.channel==36 and d.security==3 and d.mutual_authentication==1 and d.asset_version==0x89abcdef
for key,value in [('ssid','Azera'),('passphrase','fixture-pass'),('device_id','headunit'),('public_key','test-key'),('source_version','v1'),('sdk_version','sdk'),('asset_id','asset-α')]:assert text(p,getattr(d,key))==value
vectors.append(p)
for p in [frame(0x4300,param(0,b'')+param(1,param(0,b'\x00')+param(1,string('bt')))),frame(0x4301,b''),frame(0x4301,param(0,b'')),frame(0x4e0e,param(0,string('bt-1'))+param(1,string('usb-1'))),frame(0x4e0d,param(0,b'\x01'))]:assert decode(p)[0]==0;vectors.append(p)
r=subprocess.run([str(OUT/'oracle.exe')],input=''.join(p.hex()+'\n' for p in vectors).encode(),capture_output=True);assert r.returncode==0,r.stderr.decode()
reference=[bytes.fromhex(s) for s in r.stdout.decode().splitlines()];assert len(reference)==len(vectors)
for i,(actual,expected) in enumerate(zip(reference,vectors)):assert actual==expected,(i,actual.hex(),expected.hex())
# Deliberately stricter malformed policy than permissive reference decoder.
bad=[frame(0x4300,param(0,param(0,x))) for x in [b'',b'\2',b'\0\0']]
bad += [frame(0x4301,param(2,x)) for x in [b'',b'\0',b'\0'*3,b'\0'*5]]
bad += [frame(0x4301,param(3,x)) for x in [b'',b'abc',b'a\0b\0',b'\xc0\xaf\0',b'\xed\xa0\x80\0']]
bad += [frame(0x4301,param(1,param(4,x))) for x in [b'',b'\0',b'\2',b'\5',b'\3\0']]
bad += [frame(0x4301,param(7,x)) for x in [b'',param(0,b'a\0'),param(1,b'\0'*4)]]
bad += [frame(0x4e0e,b''),frame(0x4e0d,b''),frame(0x4301,param(8,b'\2')),frame(0x4301,param(0,param(0,b'x\0')*9))]
bad += [frame(0x4301,param(i,b'')*2) for i in [0,1]]
bad += [frame(0x4300,param(0,param(1,b'a\0')*2)),frame(0x4301,param(7,param(0,b'a\0')*2+param(1,b'\0'*4)))]
bad += [frame(0x4301,param(0,param(0,x))) for x in [b'',b'a\0b',b'x\0'*9,b'a\0\xff\0']]
bad += [frame(0x4301,param(2,b'\0'*4)*2),frame(0x4e0d,param(0,b'\1')*2),frame(0x4e0e,param(0,b'bt\0')*2+param(1,b'usb\0'))]
for p in vectors[-6:]:
 for n in range(len(p)):bad.append(p[:n])
for p in bad:
 assert decode(p)[0]!=0,p.hex();assert bytes(u.mem_read(decoded,ct.sizeof(Decoded)))==bytes(ct.sizeof(Decoded))
# Unknown parameters at both levels are skipped; known duplicate scalars fail.
assert decode(frame(0x4300,param(0,param(30,b'future')+param(0,b'\1'))+param(99,b'future')))[0]==0
assert call('cp_session_wired_start',build,PTRS,9,128,1,0,0)==3 and readbuild()==b''
assert call('cp_session_wired_start',build,0,1,128,1,0,0)==2 and readbuild()==b''
u.mem_write(PTRS,bytes(32));assert call('cp_session_wired_start',build,PTRS,1,128,1,0,0)==2 and readbuild()==b''
u.mem_write(STR,b'x'*128);u.mem_write(PTRS,struct.pack('<I',STR));assert call('cp_session_wired_start',build,PTRS,1,128,1,0,0)==2 and readbuild()==b''
assert call('cp_session_wired_availability',build,2,0,0)==2 and readbuild()==b''
assert call('cp_session_wired_start',build,0,0,0,0,0,0)==0
assert decode(readbuild())[0]==0
assert call('cp_session_wired_availability',build,0,0,0)==0
assert decode(readbuild())[0]==0
# A complete long address list must fit the enclosing message, not merely its
# own group; failure erases the partial output instead of exposing stale bytes.
u.mem_write(STR,b'a'*8170+b'\0');u.mem_write(PTRS,struct.pack('<I',STR))
assert call('cp_session_wired_start',build,PTRS,1,8192,1,0,0)==3 and readbuild()==b''
report=dict(passed=True,compiledARM=True,typedReferenceComparisons=len(vectors),malformedRejections=len(bad),sourceSHA256=pins,executableSHA256=sha(OUT/'oracle.exe'),armSHA256=sha(OUT/'harness.elf'),decodedBytes=ct.sizeof(Decoded),scope='Wire codec only; eight addresses per transport; no session lifecycle, phone, real credentials or projection media.')
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
