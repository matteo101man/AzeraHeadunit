"""Real RTSP admission through the resident CE bus, independent phone crypto."""
from pathlib import Path
import contextlib,importlib.util,io,json,struct
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;OUT=HERE/'build/service-receiver-tests';OUT.mkdir(parents=True,exist_ok=True)
spec=importlib.util.spec_from_file_location('enrollment',HERE/'tests/validate_enrollment_channel.py');lab=importlib.util.module_from_spec(spec)
with contextlib.redirect_stdout(io.StringIO()):spec.loader.exec_module(lab)
base=lab.base;sources=[p for p in lab.sources if p.name!='enrollment-channel-arm.c']+[HERE/n for n in ['app-control.c','service-state.c','ce-service-bus.c','service-receiver.c','tests/service-receiver-arm.c']];pins=dict(lab.pins)
for p in [*sources,HERE/'service-state.h',HERE/'ce-service-bus.h',HERE/'service-receiver.h',HERE/'app-control.h',HERE/'tests/enrollment-channel-arm.c',Path(__file__)]:pins[str(p.relative_to(ROOT))]=base.sha(p)
objects=[]
for p in sources:
 obj=OUT/(p.stem+'.o');base.run([base.zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O2','-ffreestanding','-fno-builtin','-fshort-wchar','-I',HERE,'-c',p,'-o',obj]);objects.append(obj)
(OUT/'layout.ld').write_text((lab.OUT/'layout.ld').read_text());base.run([base.zig,'build-exe',*objects,base.srp_archive,base.archive,'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',OUT/'layout.ld','-fentry=Run','-femit-bin='+str(OUT/'harness.elf')])
lab.u=base.Uc(base.UC_ARCH_ARM,base.UC_MODE_ARM);lab.u.mem_map(0x10000,0x500000);lab.u.mem_map(0x700000,0x100000)
with (OUT/'harness.elf').open('rb') as f:
 e=base.ELFFile(f);lab.sym={s.name:s['st_value'] for s in e.get_section_by_name('.symtab').iter_symbols()}
 for s in e.iter_sections():
  if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS':lab.u.mem_write(s['sh_addr'],s.data())
call,put,word,raw,push,pump,captured,meta=lab.call,lab.put,lab.word,lab.raw,lab.push,lab.pump,lab.captured,lab.meta
def sm():call(44);return list(struct.unpack('<16I',raw('service_meta',64)))
def start(pair=False):lab.setup(False);assert call(40)==0;assert not pair or call(41)==0;assert call(42)==0
def exchange():
 for i,count in [(1,1),(3,2),(5,3)]:push(lab.requests[i]);pump(lambda:meta()[8]==count);assert captured().endswith(lab.expected[i])
def verify(count):
 push(lab.pv1);pump(lambda:meta()[8]==count+1);push(lab.pv3+base.record(lab.read,lab.info,0));pump(lambda:meta()[8]==count+3);assert captured().endswith(base.record(lab.write,lab.info_reply,0))
cases=[]
start();push(lab.requests[1]);pump(lambda:meta()[8]==1);assert captured()==base.expected(lab.requests[1],470) and sm()[2]==0 and sm()[9:11]==[0,0] and sm()[13]==0
cases.append('missing permission is rejected at the actual setup request with no entropy, save or retained private gate')
start(True);deadline=sm()[1];push(base.req('GET','/info',99));pump(lambda:meta()[8]==1);assert sm()[1]==deadline and sm()[2]==0 and call(31)==2
cases.append('ordinary info does not consume permission; manual enrollment cannot bypass the resident hook')
start(True);exchange();verify(3);assert captured()==lab.full_expected and sm()[:9]==[4,0,1,1,1,1,71,1,1] and sm()[9:11]==[1,1] and sm()[13]==0
(OUT/'wire.bin').write_bytes(captured());call(4);pump(lambda:not meta()[0]);assert call(43)==0 and call(47)==0 and sm()[0]==1 and sm()[4:9]==[1,1,0,0,0]
cases.append('resident admission completes durable M1-M6, pair verification and encrypted info with exact independent wire bytes; retired control releases only its backend lease')
call(2);assert call(35)==0
for n,v in [('epoch',72),('lease',2),('now',1000),('in_at',0),('in_bytes',0),('out_bytes',0),('write_budget',32768),('read_limit',1024),('write_limit',1024)]:put(n,v)
call(5);assert call(0)==0 and call(40)==0 and call(42)==0;verify(0);assert sm()[0]==4 and sm()[2]==0 and sm()[9:11]==[1,1]
cases.append('trusted reconnect verifies through the resident adapter without a Pair action, new setup entropy or save')
start(True);assert call(45)==3;push(lab.requests[1]);pump(lambda:meta()[8]==1);assert captured()==base.expected(lab.requests[1],470) and sm()[2]==0
cases.append('resident stop withdraws admission before a new handshake')
start(True);call(46);put('now',4000);push(lab.requests[1]);pump(lambda:meta()[8]==1);assert captured()==base.expected(lab.requests[1],470) and sm()[2]==0
call(50);assert call(43)==0 and call(47)==0 and sm()[6:9]==[0,0,0]
cases.append('dead publisher cannot admit work, but an already retired backend can release its own stale-publisher lease')
start(True);assert call(43)==3 and call(47)==3 and sm()[8]==1;call(49);push(lab.requests[1]);pump(lambda:meta()[8]==1);assert captured()==base.expected(lab.requests[1],470) and sm()[2]==0
cases.append('live channel prevents client retirement; replacement service session cannot authorize an old hook')
start(True);put('gate_wait',258);push(lab.requests[1]);pump(lambda:meta()[8]==1);assert captured()==base.expected(lab.requests[1],470) and sm()[2]==0;put('gate_wait',0);assert sm()[13]==0
cases.append('private gate contention denies setup without consuming permission or leaking ownership')
lab.setup(False);assert call(52)==0;call(49);assert call(53)==2 and sm()[6:9]==[0,0,0]
lab.setup(False);assert call(52)==0 and call(45)==0 and call(53)==5 and sm()[6:9]==[0,0,0]
cases.append('a generation joined before store loading cannot activate after resident replacement or shutdown')
report=dict(passed=True,compiledARM=True,groups=len(cases),checks=cases,sourceSHA256=pins,armSHA256=base.sha(OUT/'harness.elf'),wireSHA256=base.sha(OUT/'wire.bin'),wireBytes=len(lab.full_expected),backendContextBytes=sm()[11],channelContextBytes=sm()[12],residentRTSPAdmissionIntegrated=True,nativeUSBTested=False,physicalPhoneTested=False,scope='Production resident-bus receiver adapter with actual RTSP/TCP/SRP/store/pair/cipher and independent phone. CE gate/queues/files/entropy mocked; no native USB claim here.')
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
