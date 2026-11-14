"""ARM enrollment-window policy and CE public mailbox ownership/failure tests."""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;OUT=HERE/'build/app-control-tests';OUT.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest();sources=[HERE/n for n in ['app-control.c','ce-app-control.c','tests/app-control-arm.c']]
pins={str(p.relative_to(ROOT)):sha(p) for p in [*sources,HERE/'app-control.h',HERE/'ce-app-control.h',Path(__file__)]};zig=ROOT/'analysis/collector-tools/ziglang/zig.exe';objects=[]
def run(args):
 r=subprocess.run(list(map(str,args)),capture_output=True);assert r.returncode==0,r.stderr.decode(errors='replace')
for p in sources:
 obj=OUT/(p.stem+'.o');run([zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O2','-ffreestanding','-fno-builtin','-fshort-wchar','-I',HERE,'-c',p,'-o',obj]);objects.append(obj)
(OUT/'layout.ld').write_text('ENTRY(Run)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
run([zig,'build-exe',*objects,'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',OUT/'layout.ld','-fentry=Run','-femit-bin='+str(OUT/'harness.elf')])
u=Uc(UC_ARCH_ARM,UC_MODE_ARM);u.mem_map(0x10000,0x500000);u.mem_map(0x700000,0x100000)
with (OUT/'harness.elf').open('rb') as f:
 e=ELFFile(f);sym={s.name:s['st_value'] for s in e.get_section_by_name('.symtab').iter_symbols()}
 for s in e.iter_sections():
  if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS':u.mem_write(s['sh_addr'],s.data())
def put(n,p,offset=0):u.mem_write(sym[n]+offset,struct.pack('<I',p&0xffffffff) if isinstance(p,int) else bytes(p))
def raw(n,size,offset=0):return bytes(u.mem_read(sym[n]+offset,size))
def word(n,offset=0):return struct.unpack('<I',raw(n,4,offset))[0]
def call(op):
 u.reg_write(UC_ARM_REG_R0,op);u.reg_write(UC_ARM_REG_SP,0x7ff000);u.reg_write(UC_ARM_REG_LR,0x500000);u.emu_start(sym['Run'],0x500000,count=10000000);assert u.reg_read(UC_ARM_REG_PC)==0x500000;return u.reg_read(UC_ARM_REG_R0)
def reset():
 for n,size in [('policy',56),('other_policy',56),('shared',128),('publisher',28),('other_publisher',28)]:put(n,bytes(size))
 for n,value in [('session',71),('revision',2),('sequence',1),('operation',1),('argument',0),('now',1000),('state',1),('trusted',0),('epoch',1),('error',0),('busy',0),('capable',1),('wait_result',0),('release_fail',0),('unmap_fail',0),('close_fail',0),('create_fail',0),('waits',0),('releases',0),('held',0),('unmaps',0),('closes',0)]:put(n,value)
 assert call(0)==0 and call(9)==0 and call(4)==0
def request(op=1):put('revision',word('policy',4));put('sequence',word('sequence')+1);put('operation',op);return call(1)
cases=[];assert call(7)==128
reset();assert call(2)==5;assert request()==0 and word('policy',8)==61000 and call(2)==0 and word('policy',16)==1 and word('policy',8)==0 and call(2)==5
cases.append('unknown phone cannot open enrollment; explicit 60-second window is consumed only once')
for i in range(2):assert request()==0 and call(2)==0
assert request()==4;put('session',72);assert call(16)==0 and word('policy',16)==3;call(9);assert request()==4;put('now',301000);call(3);assert word('policy',16)==0 and request()==0 and call(2)==0
cases.append('three attempts per five minutes survive publisher rebind/USB reconnect and reset only when budget interval elapses')
reset();assert request()==0;put('busy',1);call(9);assert request(2)==0 and word('policy',8)==0;assert request()==3;put('capable',0);call(9);assert request()==5
cases.append('cancel closes an open window, busy blocks opening, and unavailable backend never grants enrollment')
reset();before=raw('policy',56);put('session',70);assert call(1)==2 and raw('policy',56)==before;put('session',71);put('revision',1);assert call(1)==2 and word('policy',8)==0;put('revision',2);assert call(1)==2
put('sequence',2);put('operation',99);assert call(1)==1;put('sequence',3);put('operation',1);put('argument',1);assert call(1)==1
cases.append('stale generation/revision, replayed sequence and invalid command payload cannot authorize a window')
reset();assert call(6)==0 and word('shared',56)==1;assert call(6)==3;assert call(5)==0 and word('shared',48)==1 and word('shared',52)==0 and word('shared',56)==0;deadline=word('policy',8)
put('shared',1,56);put('shared',71,72);put('shared',1,60);put('shared',2,64);assert call(5)==2 and word('shared',48)==1 and word('shared',52)==0 and word('policy',8)==deadline
cases.append('one-slot command queue acknowledges once and replay cannot extend the window or overwrite the prior acknowledgement')
for clock in [1000,0xfffffff0,0xffff15a0]:
 reset();put('now',clock);assert request()==0;call(4);assert call(13)==1;deadline=word('policy',8);put('now',deadline-1);call(3);assert word('policy',8);put('now',deadline);call(3);assert word('policy',8)==0
cases.append('window expiry is exact and safe at ordinary time, tick wrap and the zero-deadline sentinel edge')
reset();snapshot=raw('shared',128)
for offset,value in [(0,0),(4,2),(8,129),(12,0),(16,0),(24,6),(32,9),(44,2),(52,6),(76,4),(80,2),(84,1)]:put('shared',snapshot);put('shared',value,offset);assert call(13)==0,(offset,value)
put('shared',snapshot);put('now',4000);assert call(13)==0;reset();put('now',0xfffffff0);call(4);put('now',1984);assert call(13)==1
cases.append('snapshot validation rejects malformed public fields, stale heartbeat and reserved data; heartbeat handles clock wrap')
reset();put('policy',0xffffffff,4);put('state',2);call(9);assert word('policy',4)==0xffffffff and word('policy',52)==0 and word('policy',44)==4
reset();put('sequence',0xffffffff);assert call(1)==0;put('sequence',0);assert call(1)==2;call(8);assert raw('policy',56)==bytes(56)
cases.append('revision and request sequence never wrap; explicit retirement clears the complete policy')
reset();put('shared',bytes(128));assert call(10)==0 and word('publisher',16)==1 and call(13)==1;assert call(14)==3;assert call(15)==0 and word('shared',80)==1;assert call(12)==0 and raw('publisher',28)==bytes(28) and word('shared',80)==0
cases.append('CE publisher claims an empty mapping, rejects a live duplicate and withdraws capability before clean retirement')
reset();put('shared',bytes(128));assert call(10)==0;put('shared',72,12);before=raw('shared',128);assert call(11)==2 and call(12)==0 and raw('shared',128)==before
cases.append('stale publisher cannot poll or clear a replacement generation')
reset();put('shared',bytes(128));put('release_fail',1);assert call(10)==3 and word('held')==1;waits=word('waits');assert call(11)==3 and word('waits')==waits and word('held')==1;put('release_fail',0);assert call(12)==0 and word('held')==0
cases.append('failed mutex release retains ownership and retries without recursively reacquiring the mutex')
for fault,value in [('unmap_fail',1),('close_fail',101),('close_fail',100)]:
 reset();put('shared',bytes(128));assert call(10)==0;put(fault,value);assert call(12)==3 and any(raw('publisher',28));put(fault,0);assert call(12)==0 and raw('publisher',28)==bytes(28)
for fail in [1,2,3]:reset();put('shared',bytes(128));put('create_fail',fail);assert call(10)==5;put('create_fail',0);assert call(12)==0
cases.append('mapping/view/handle creation and cleanup failures keep ownership until cooperative cleanup succeeds')
reset();put('shared',bytes(128));put('wait_result',0x80);assert call(10)==2 and word('held')==0;assert call(12)==0
cases.append('abandoned mutex is refused and released; no unsafe command is consumed')
report=dict(passed=True,compiledARM=True,groups=len(cases),checks=cases,sharedBytes=128,policyBytes=56,publisherBytes=28,sourceSHA256=pins,armSHA256=sha(OUT/'harness.elf'),windowMilliseconds=60000,attemptBudget=3,budgetMilliseconds=300000,nativeCETested=False,receiverPolicyHookIntegrated=False,physicalPhoneTested=False,scope='Production enrollment-window policy and CE public mailbox publisher on ARM with explicit API faults. No crypto/USB work under mailbox lock, no receiver readiness invented; native receiver and UI integration are separate evidence.')
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
