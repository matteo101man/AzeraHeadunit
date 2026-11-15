"""Fault-injected ARM owner tests around the actual integer clock."""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
from timing_vectors import packet,Q
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;OUT=HERE/'build/timing-ip6-tests';OUT.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest();zig=ROOT/'analysis/collector-tools/ziglang/zig.exe';sources=[HERE/'timing.c',HERE/'timing-ip6.c',HERE/'tests/timing-ip6-arm.c']
pins={str(p.relative_to(ROOT)):sha(p) for p in [*sources,HERE/'timing.h',HERE/'timing-ip6.h',HERE/'ip6.h',HERE/'tests/timing_vectors.py',Path(__file__)]}
def run(cmd):
 r=subprocess.run([str(x) for x in cmd],capture_output=True);assert not r.returncode,r.stderr.decode(errors='replace')
objects=[]
for p in sources:
 obj=OUT/(p.stem+'.o');run([zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O2','-ffreestanding','-fno-builtin','-I',HERE,'-c',p,'-o',obj]);objects.append(obj)
(OUT/'layout.ld').write_text('ENTRY(Run)\nSECTIONS { . = 0x10000; .text : { *(.text*) } .rodata : { *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } }\n');run([zig,'build-exe',*objects,'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',OUT/'layout.ld','-fentry=Run','-femit-bin='+str(OUT/'harness.elf')])
u=Uc(UC_ARCH_ARM,UC_MODE_ARM);u.mem_map(0x10000,0x500000);u.mem_map(0x700000,0x100000)
with (OUT/'harness.elf').open('rb') as f:
 e=ELFFile(f);symbols={s.name:s['st_value'] for s in e.get_section_by_name('.symtab').iter_symbols()}
 for s in e.iter_sections():
  if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS':u.mem_write(s['sh_addr'],s.data())
def put(n,v):u.mem_write(symbols[n],struct.pack('<I',v) if isinstance(v,int) else v)
def call(op):
 u.reg_write(UC_ARM_REG_R0,op);u.reg_write(UC_ARM_REG_SP,0x7ff000);u.reg_write(UC_ARM_REG_LR,0x600000);u.emu_start(symbols['Run'],0x600000,count=1000000);assert u.reg_read(UC_ARM_REG_PC)==0x600000;return u.reg_read(UC_ARM_REG_R0)
def meta():call(4);return list(struct.unpack('<32I',u.mem_read(symbols['meta'],128)))
def start(commit=True):
 call(6);assert call(0)==0
 if commit:assert call(2)==0
def receive(p,port=45402,bad=False):put('input',p);put('input_bytes',len(p));put('queued',1);put('from_port',port);put('bad_peer',int(bad));return call(1)
cases=[]
start(False);before=meta()[16:18];put('queued',1);put('input_bytes',32);assert call(1)==1 and meta()[16:18]==before and meta()[18]==0;assert call(2)==0 and call(2)==3;put('queued',0);assert call(1)==0 and meta()[12]==1
cases.append('prepare reserves UDP but performs no traffic until one-time commit')
start(False);put('now',11000);assert call(1)==3 and call(5)==1 and meta()[15]==1
start(False);put('now',11000);assert call(2)==3 and call(5)==1
cases.append('uncommitted reservation and late commit expire and retire socket/clock')
start();assert receive(packet(t3=123),bad=True)==1;assert receive(packet(t3=123),port=45403)==1;assert meta()[10]==2 and meta()[9]==0 and meta()[7]==0
assert receive(packet(t3=123))==0;reply=bytes(u.mem_read(symbols['sent'],32));assert reply==packet(211,123,3890000000*Q,3890000000*Q) and meta()[13]==1
cases.append('address and configured source port filter precede any clock or response processing')
start();put('peer_port',0);call(3);assert call(0)==0 and call(2)==0;assert call(1)==1 and meta()[17]==0
assert receive(packet(t3=99),port=45403)==0 and meta()[12]==0 and meta()[13]==1
cases.append('peer without a timing port can request answers without outbound synchronization')
start();put('send_error',1);assert call(1)==1;first=bytes(u.mem_read(symbols['owner'],1736));assert meta()[18]==1
put('now',1500);assert call(1)==1;assert meta()[16]==1
put('send_error',0);assert call(1)==0 and meta()[12]==1 and meta()[18]==0
assert call(1)==1 and meta()[12]==1
cases.append('bounded send retry retains one packet and pauses reads; success schedules the next request')
start();put('send_error',1);assert call(1)==1;put('now',2000);assert call(1)==1 and meta()[11]==1 and meta()[18]==0
put('send_error',0);assert call(1)==0;assert meta()[12]==1 and bytes(u.mem_read(symbols['sent'],32))[24:]!=packet(t3=3890000000*Q)[24:]
cases.append('blocked stale request expires and is replaced with a fresh timestamp')
start();assert receive(b'bad')==1 and meta()[10]==1
for n in range(2):
 put('now',1000+n*1000);assert call(1)==0;t=int.from_bytes(bytes(u.mem_read(symbols['sent'],32))[24:],'big');put('now',1040+n*1000);assert receive(packet(211,t,t+5*Q+Q//50,t+5*Q+Q//50))==1
assert meta()[6:8]==[1,2]
cases.append('real clock requests and two matched replies synchronize while malformed datagrams are ignored')
start();put('read_error',4);assert call(1)==4 and call(5)==1 and meta()[15]==1
start();put('send_error',4);assert call(1)==4 and call(5)==1
cases.append('fatal read/send failures immediately erase timing and retire the owned UDP slot')
start();put('lease',8);before=meta()[15:18];assert call(1)==3 and call(5)==1 and meta()[15:18]==before and meta()[26]==1
start(False);put('lease',8);assert call(2)==3 and call(5)==1 and meta()[15]==0
cases.append('stale generation stops without closing, sending or reading a replacement UDP slot')
start();assert call(1)==0;call(3);call(3);assert call(5)==1 and meta()[15]==1
call(6);put('open_error',1);assert call(0)==1 and call(5)==1 and meta()[15]==0
call(6);put('open_error',4);assert call(0)==4 and call(5)==1
cases.append('idempotent stop and failed open leave no clock, peer, packet or lease ownership')
report=dict(passed=True,compiledARM=True,groups=len(cases),checks=cases,contextBytes=meta()[20],sourceSHA256=pins,armSHA256=sha(OUT/'harness.elf'),actualTimingCore=True,UDPAPIsMocked=True,nativeUDPTested=False,RTSPIntegrated=False,physicalPhoneTested=False)
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
