"""Authenticated RECORD shares the real media reply/commit lifecycle on ARM."""
from pathlib import Path
HERE=Path(__file__).resolve().parents[1]
parent=HERE/'tests/validate_session_setup.py';code=parent.read_text().split('\ncases=[]',1)[0].replace("OUT=HERE/'build/session-setup-tests'","OUT=HERE/'build/record-tests'").replace("'tests/session-setup-arm.c']","'build/record-tests/fixture.c']")
out=HERE/'build/record-tests';out.mkdir(parents=True,exist_ok=True)
fixture=(HERE/'tests/record-arm.c').read_text().replace('/* @SESSION_FIXTURE@ */',(HERE/'tests/session-setup-arm.c').read_text().replace('uint32_t Run(uint32_t op)','uint32_t SessionRun(uint32_t op)'))
(out/'fixture.c').write_text(fixture)
code=code.replace("'-fno-builtin','-I',HERE","'-fno-builtin','-I',HERE,'-I',HERE/'tests'")
exec(compile(code,str(parent),'exec'))
for p in [parent,Path(__file__),HERE/'tests/record-arm.c',HERE/'tests/session-setup-arm.c']:pins[str(p.relative_to(ROOT))]=base.sha(p)
cases=[]
start(False);rpc(b'','RECORD',500);assert not call(60)
call(50);put('enabled',1);base.setup();q=req('RECORD','/s',1);assert feed(q)==(0,len(q));assert drain()==base.expected(q,470) and not call(60)
cases.append('default/unconfigured and unpaired RECORD cannot enter a started state or invoke an encrypted media handler')
start();rpc(b'','RECORD',500);assert not call(60) and meta()[10]==0
rpc();p,t=stage(b'','RECORD',out=b'');assert not call(60) and meta()[1]==1 and meta()[3]==1
assert advance(t,len(p)-1)==0 and not call(60);assert advance(t,1)==0 and call(60) and meta()[3]==3 and not meta()[1]
cases.append('initial timing/events must commit first; only the final authenticated RECORD reply byte commits started state with unchanged context bytes')
before=meta()[10:15];rpc(b'','RECORD',out=b'');assert call(60) and meta()[10:15]==before
rpc(screen,out=screen_reply);assert call(60);rpc(bp(dict(streams=[dict(type=110)])),'TEARDOWN',out=b'');assert call(60)
rpc(b'','TEARDOWN',out=b'');assert not call(60) and meta()[3]==1;rpc(b'','RECORD',500);assert not call(60)
cases.append('duplicate RECORD is idempotent; screen-only teardown retains start, full teardown withdraws it while retaining one-use session reservation')
start();rpc();rpc(b'not-empty','RECORD',400);assert not call(60);p,t=stage(b'','RECORD',out=b'');call(6);assert not call(60) and call(41)==1
start();rpc();stage(b'','RECORD',out=b'');put('now',11000);assert call(5)==5 and not call(60) and call(41)==1
cases.append('nonempty RECORD is refused; stop and pending reply timeout withdraw all start authority and prepared resources')
for fault in [62,63]:
 start();rpc();call(fault);rpc(b'','RECORD',500);assert not call(60)
start();rpc();call(61);rpc(b'','RECORD',500);assert not call(60)
cases.append('uncommitted child timing/events and media cookie exhaustion cannot fabricate RECORD success or wrap counters')
start();rpc();p,t=stage(b'','RECORD',out=b'');call(65);before=meta()[11:15]+meta()[24:26];assert advance(t,len(p))==2 and not call(60) and meta()[11:15]+meta()[24:26]==before
for fault in [64,67]:
 start();rpc();rpc(b'','RECORD',out=b'');assert call(60);call(fault);assert not call(60)
cases.append('replacement generation, loss of pairing and closed input immediately invalidate started state without retiring replacement resources')
for fault in [1,2]:
 start();rpc();put('record_fault',fault);call(66);q=req('RECORD','/s',11);wire=record(read,q,nonce);r,n=feed(wire);assert r==2 and not call(60) and call(41)==1
cases.append('zero commit cookie or a nonempty reply with null storage from a faulty RECORD backend fails closed through real channel cleanup')
report=dict(passed=True,compiledARM=True,groups=len(cases),checks=cases,sourceSHA256=pins,armSHA256=base.sha(OUT/'harness.elf'),contextBytes=meta()[16],mediaOpsBytes=20,lastReplyByteCommitVerified=True,recordDoesNotGrantResources=True,nativeUSBRecordTested=False,physicalPhoneTested=False,scope='Production control/session RECORD dispatch and prepare/commit/stop on ARM with real paired encryption, independent phone signatures/cipher and Rust RTSP encoder. Synthetic UDP/TCP allocation; no initial resource advertisement, automatic screen/audio ownership or physical acceptance.')
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
