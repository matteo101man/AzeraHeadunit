"""Policy admission at the real RTSP setup boundary, with independent phone crypto."""
from pathlib import Path
import contextlib,importlib.util,io,json,struct
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;OUT=HERE/'build/app-channel-tests';OUT.mkdir(parents=True,exist_ok=True)
spec=importlib.util.spec_from_file_location('enrollment',HERE/'tests/validate_enrollment_channel.py');lab=importlib.util.module_from_spec(spec)
with contextlib.redirect_stdout(io.StringIO()):spec.loader.exec_module(lab)
base=lab.base
sources=[p for p in lab.sources if p.name!='enrollment-channel-arm.c']+[HERE/'app-control.c',HERE/'app-channel.c',HERE/'tests/app-channel-arm.c']
pins=dict(lab.pins)
for p in [*sources,HERE/'app-control.h',HERE/'app-channel.h',HERE/'tests/enrollment-channel-arm.c',Path(__file__)]:pins[str(p.relative_to(ROOT))]=base.sha(p)
objects=[]
for p in sources:
 obj=OUT/(p.stem+'.o');base.run([base.zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O2','-ffreestanding','-fno-builtin','-I',HERE,'-c',p,'-o',obj]);objects.append(obj)
(OUT/'layout.ld').write_text((lab.OUT/'layout.ld').read_text());base.run([base.zig,'build-exe',*objects,base.srp_archive,base.archive,'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',OUT/'layout.ld','-fentry=Run','-femit-bin='+str(OUT/'harness.elf')])
lab.u=base.Uc(base.UC_ARCH_ARM,base.UC_MODE_ARM);lab.u.mem_map(0x10000,0x500000);lab.u.mem_map(0x700000,0x100000)
with (OUT/'harness.elf').open('rb') as f:
 e=base.ELFFile(f);lab.sym={s.name:s['st_value'] for s in e.get_section_by_name('.symtab').iter_symbols()}
 for s in e.iter_sections():
  if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS':lab.u.mem_write(s['sh_addr'],s.data())
call,put,word,raw,push,pump,captured,meta,em=lab.call,lab.put,lab.word,lab.raw,lab.push,lab.pump,lab.captured,lab.meta,lab.em
def app():call(44);return list(struct.unpack('<12I',raw('app_meta',48)))
def start():lab.setup(False);assert call(40)==0
def exchange():
 for i,responses in [(1,1),(3,2),(5,3)]:push(lab.requests[i]);pump(lambda:meta()[8]==responses);assert captured().endswith(lab.expected[i])
def verify(start_count):
 push(lab.pv1);pump(lambda:meta()[8]==start_count+1)
 push(lab.pv3+base.record(lab.read,lab.info,0));pump(lambda:meta()[8]==start_count+3)
 assert captured().endswith(base.record(lab.write,lab.info_reply,0))
cases=[]
start();push(lab.requests[1]);pump(lambda:meta()[8]==1);assert captured()==base.expected(lab.requests[1],470) and app()[1:3]==[0,0] and app()[9:11]==[0,0]
assert call(31)==2 and app()[2]==0
cases.append('new phone without app permission receives 470; no entropy, persistence or manual-enrollment bypass')
start();assert call(41)==0;push(base.req('GET','/info',99));pump(lambda:meta()[8]==1);assert app()[1] and app()[2]==0 and app()[0]==1
cases.append('ordinary info request does not consume the pairing window or arm SRP')
start();assert call(41)==0;put('now',61000);push(lab.requests[1]);pump(lambda:meta()[8]==1);assert captured()==base.expected(lab.requests[1],470) and app()[2]==0
start();assert call(41)==0 and call(45)==0;push(lab.requests[1]);pump(lambda:meta()[8]==1);assert app()[2]==0 and app()[9]==0
cases.append('expired and cancelled permission is refused at dispatch before crypto starts')
start();assert call(41)==0;put('now',60990);push(lab.requests[1][:-1]);assert call(1)==1 and app()[2]==0;put('now',61000);push(lab.requests[1][-1:]);pump(lambda:meta()[8]==1);assert captured()==base.expected(lab.requests[1],470) and app()[2]==0
cases.append('fragmented request arriving after expiry cannot use permission observed on its first byte')
start();assert call(41)==0;exchange();assert app()[2]==1 and app()[5]==1 and app()[1]==0 and app()[9:11]==[1,1]
wire=captured();verify(3);assert app()[0]==4 and app()[3:6]==[1,1,1]
assert captured()==lab.full_expected
(OUT/'wire.bin').write_bytes(captured())
cases.append('app-authorized M1 consumes once; actual M1-M6 durable trust then pair verification and encrypted info match the independent phone bytes')
call(4);pump(lambda:not meta()[0]);assert app()[0]==0 and app()[4]==0 and call(9)==1 and call(43)==0 and raw('app_binding',app()[11])==bytes(app()[11])
cases.append('EOF withdraws capability; retired channel permits complete borrowed-hook cleanup')
# Reload saved trust, then reconnect without granting a new enrollment window.
call(2);assert call(35)==0
for n,value in [('epoch',72),('lease',2),('now',1000),('in_at',0),('in_bytes',0),('out_bytes',0),('write_budget',32768),('read_limit',1024),('write_limit',1024)]:put(n,value)
call(5);assert call(0)==0 and call(40)==0;verify(0);assert app()[0]==4 and app()[2]==0 and app()[9:11]==[1,1]
cases.append('trusted phone reconnects through the gate with no Pair action, no setup entropy and no new save')
start();push(lab.requests[1]);pump(lambda:meta()[8]==1);assert call(41)==0
push(lab.requests[1]);pump(lambda:meta()[8]==2);assert app()[2]==1 and call(45)==0 and app()[0]==2
for i,count in [(3,3),(5,4)]:push(lab.requests[i]);pump(lambda:meta()[8]==count)
verify(4);assert app()[0]==4 and app()[2]==1 and app()[5]==1
cases.append('permission can be granted after an initial refusal on the same connection; Cancel after admission does not abort the ongoing handshake')
start();assert call(43)==3 and app()[7]==1;assert call(41)==0 and call(46)==0;push(lab.requests[1]);pump(lambda:meta()[8]==1);assert captured()==base.expected(lab.requests[1],470) and app()[2]==0
cases.append('live hook cannot be freed; stale publisher session rejects admission without consuming permission')
report=dict(passed=True,compiledARM=True,groups=len(cases),checks=cases,sourceSHA256=pins,armSHA256=base.sha(OUT/'harness.elf'),wireSHA256=base.sha(OUT/'wire.bin'),wireBytes=len(lab.full_expected),policyEnrollmentHookIntegrated=True,trustedReconnectWithoutPair=True,nativeUSBTested=False,physicalPhoneTested=False,scope='Production policy hook called lazily by actual RTSP/TCP dispatch; independent SRP/Ed25519/X25519/cipher phone and durable store. Native USB and real app together remain separate acceptance work.')
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
