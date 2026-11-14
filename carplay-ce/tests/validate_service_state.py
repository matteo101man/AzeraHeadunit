"""Resident policy, backend leases and CE private bus ownership on ARM."""
from pathlib import Path
import contextlib,importlib.util,io,json,struct
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;OUT=HERE/'build/service-state-tests';OUT.mkdir(parents=True,exist_ok=True)
spec=importlib.util.spec_from_file_location('policy',HERE/'tests/validate_app_control.py');base=importlib.util.module_from_spec(spec)
with contextlib.redirect_stdout(io.StringIO()):spec.loader.exec_module(base)
sources=[HERE/n for n in ['app-control.c','service-state.c','ce-service-bus.c','tests/service-state-arm.c']];pins={str(p.relative_to(ROOT)):base.sha(p) for p in [*sources,HERE/'app-control.h',HERE/'service-state.h',HERE/'ce-service-bus.h',Path(__file__)]};objects=[]
for p in sources:
 obj=OUT/(p.stem+'.o');base.run([base.zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O2','-ffreestanding','-fno-builtin','-fshort-wchar','-I',HERE,'-c',p,'-o',obj]);objects.append(obj)
(OUT/'layout.ld').write_text((base.OUT/'layout.ld').read_text());base.run([base.zig,'build-exe',*objects,'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',OUT/'layout.ld','-fentry=Run','-femit-bin='+str(OUT/'harness.elf')])
u=base.Uc(base.UC_ARCH_ARM,base.UC_MODE_ARM);u.mem_map(0x10000,0x500000);u.mem_map(0x700000,0x100000)
with (OUT/'harness.elf').open('rb') as f:
 e=base.ELFFile(f);symbols={s.name:s['st_value'] for s in e.get_section_by_name('.symtab').iter_symbols()}
 for s in e.iter_sections():
  if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS':u.mem_write(s['sh_addr'],s.data())
def put(n,p,offset=0):u.mem_write(symbols[n]+offset,struct.pack('<I',p&0xffffffff) if isinstance(p,int) else bytes(p))
def raw(n,size):return bytes(u.mem_read(symbols[n],size))
def word(n,offset=0):return struct.unpack('<I',u.mem_read(symbols[n]+offset,4))[0]
def call(op):
 u.reg_write(base.UC_ARM_REG_R0,op);u.reg_write(base.UC_ARM_REG_SP,0x7ff000);u.reg_write(base.UC_ARM_REG_LR,0x500000);u.emu_start(symbols['Run'],0x500000,count=10000000);assert u.reg_read(base.UC_ARM_REG_PC)==0x500000;return u.reg_read(base.UC_ARM_REG_R0)
def reset(begin=True):
 for name,size in [('state',128),('bus',24),('client',24)]:put(name,bytes(size))
 for n,v in [('now',1000),('session',71),('epoch',1),('sequence',1),('ready',1),('trusted',0),('result_state',1),('busy',0),('error',0),('wait_result',0),('release_fail',0),('unmap_fail',0),('close_fail',0),('create_fail',0),('waits',0),('releases',0),('held',0),('closes',0)]:put(n,v)
 if begin:assert call(0)==0
def policy(offset):return word('state',40+offset)
cases=[];assert call(10)==128
reset();assert call(1)==0;deadline=policy(8);put('now',2000);assert call(2)==0 and policy(8)==deadline and call(3)==0 and policy(8)==0 and policy(16)==1 and call(3)==5
cases.append('Pair before USB attach retains its original deadline; the matching connection consumes it once')
reset();assert call(2)==0 and call(3)==5;assert call(1)==0;put('result_state',4);put('trusted',1);put('busy',1);assert call(4)==0 and policy(32)==4;assert call(5)==0 and policy(32)==1 and policy(52)==1 and policy(40)==0 and policy(8)==0 and policy(36)==1
cases.append('trusted connection updates live state and saved-phone count; detach returns to ready waiting without retaining a pairing window')
reset()
for i in [1,2,3]:
 put('epoch',i);put('sequence',i);assert call(1)==0 and call(2)==0 and call(3)==0 and call(5)==0
assert policy(16)==3;put('sequence',4);assert call(1)==4
cases.append('resident attempt budget survives three backend leases and blocks a fourth enrollment window')
reset();assert call(2)==0;before=raw('state',128);put('epoch',2);assert call(4)==2 and call(5)==2 and call(3)==2 and raw('state',128)==before;put('epoch',1);assert call(5)==0 and call(2)==2;put('epoch',0xffffffff);assert call(2)==0 and call(5)==0;put('epoch',0);assert call(2)==2
cases.append('stale USB generations cannot mutate or detach another lease; epochs never wrap or reuse')
reset();assert call(2)==0;put('now',3999);assert call(6)==0 and word('state',36)==0;put('now',4000);assert call(6)==0 and word('state',36)==1 and policy(52)==0 and policy(32)==5;assert call(3)==2 and call(4)==2 and call(2)==3 and call(8)==1;assert call(5)==0
cases.append('lost backend fails closed at exactly three seconds and remains held until cooperative detach')
reset();assert call(2)==0;beat=word('state',12);put('now',2000);assert call(4)==0 and word('state',12)==beat;put('now',5000);assert call(4)==2 and word('state',12)==beat
cases.append('backend progress and stale-backend failure cannot impersonate the resident publisher heartbeat')
reset();assert call(2)==0 and call(7)==3 and policy(52)==0 and call(8)==3;assert call(1)==5 and call(3)==5 and call(5)==0 and call(8)==0 and raw('state',128)==bytes(128)
cases.append('stop withdraws readiness before waiting; live backend prevents final disposal until it retires')
reset();put('session',72);before=raw('state',128);assert call(2)==2 and call(3)==2 and call(5)==2 and raw('state',128)==before
reset();put('now',0xfffffff0);assert call(2)==0;put('now',2983);assert call(6)==0 and word('state',36)==0;put('now',2984);assert call(6)==0 and word('state',36)==1
cases.append('service session rejects stale callers; backend watchdog handles unsigned tick wrap')
reset(False);assert call(11)==0 and policy(52)==0 and call(12)==0;assert call(17)==3;assert call(13)==0 and call(19)==0 and call(15)==0;assert call(14)==0 and call(2)==0 and call(16)==0
assert call(13)==0 and call(7)==3 and call(15)==0;assert call(14)==0 and call(5)==0 and call(16)==0 and call(18)==0;assert call(13)==0 and call(8)==0 and call(15)==0 and call(17)==0 and raw('bus',24)==bytes(24)
cases.append('CE owner/client share the private state; owner cannot close live authority and orderly stop preserves ownership until disposal')
reset(False);put('release_fail',1);assert call(11)==3 and word('held')==1;n=word('waits');assert call(13)==3 and word('waits')==n;put('release_fail',0);assert call(15)==0 and word('held')==0
cases.append('failed gate release retains ownership and prevents recursive acquisition or a second operation')
for fault in [1,2,3]:
 reset(False);put('create_fail',fault);assert call(11)==5;put('create_fail',0);put('close_fail',1)
 if fault!=1:assert call(17)==3
 put('close_fail',0);assert call(17)==0
reset(False);put('wait_result',0x80);assert call(11)==2 and word('held')==0 and word('releases')==1;put('wait_result',0);assert call(17)==0
cases.append('creation and cleanup failures retain handles; abandoned private gates are released and refused')
reset(False);assert call(11)==0;put('now',4000);assert call(12)==5;assert call(13)==0 and call(6)==0 and call(15)==0 and call(18)==0;assert call(12)==0;put('state',72,40);assert call(14)==2 and word('held')==0
cases.append('subscribers refuse expired publisher heartbeats and replacement service sessions')
reset(False);assert call(11)==0 and call(12)==0 and call(19)==0 and call(2)==0;put('now',4000);assert call(14)==2 and call(21)==0 and word('state',24)==0
reset(False);assert call(11)==0;put('session',72);before=raw('state',128);assert call(20)==3 and raw('state',128)==before and call(18)==0;put('now',4000);assert call(20)==0 and policy(0)==72 and call(13)==2 and call(17)==0
cases.append('live duplicate service is refused; a stale idle owner can be replaced with a fresh session without letting the old context clear it')
for offset,value in [(0,99),(4,2),(8,127),(16,2),(20,2),(92,2),(96,1)]:
 reset();put('state',value,offset);put('now',10000);before=raw('state',128);assert call(11)==1 and raw('state',128)==before
reset(False);put('state',1,124);assert call(11)==1
reset();assert call(2)==0;put('now',10000);assert call(11)==3
cases.append('unknown layouts, nonzero empty-state payload and stale held backends are never overwritten on claim')
report=dict(passed=True,compiledARM=True,groups=len(cases),checks=cases,sourceSHA256=pins,armSHA256=base.sha(OUT/'harness.elf'),serviceStateBytes=128,busContextBytes=24,nativeCETested=False,USBReceiverServiceIntegrated=False,physicalPhoneTested=False,scope='Resident pointer-free policy and CE gate/view/handle lifecycle. Actual ARM; CE APIs mocked. No production service executable or migrated USB owner claimed.')
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
