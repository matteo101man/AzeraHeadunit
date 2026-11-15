"""Suspend/resume actual ARM input owner without contact replay or counter reset."""
from pathlib import Path
HERE=Path(__file__).resolve().parents[1]
parent=HERE/'tests/validate_projection_input.py';code=parent.read_text().split('\nchecks=[]',1)[0].replace('build/projection-input-tests','build/projection-focus-tests')
old="(HERE/'tests/projection-input-arm.c').read_text().replace('/* @TOUCH_FIXTURE@ */',fixture)"
new="(HERE/'tests/projection-focus-arm.c').read_text().replace('/* @PROJECTION_FIXTURE@ */',"+old+".replace('uint32_t Run(uint32_t op)','uint32_t ProjectionRun(uint32_t op)'))"
assert code.count(old)==1;code=code.replace(old,new).replace("HERE/'projection-input-owner.c',OUT/'fixture.c'","HERE/'projection-input-owner.c',HERE/'projection-focus.c',OUT/'fixture.c'")
exec(compile(code,str(parent),'exec'))
for p in [parent,HERE/'projection-focus.h',HERE/'tests/projection-focus-arm.c',Path(__file__)]:pins[str(p.relative_to(ROOT))]=base.sha(p)
checks=[]
begin();assert submit(1)==0;drain();assert submit(2,400,220)==0 and call(125)==0
stale_work=bytes(base.u.mem_read(base.symbols['pi_work'],52))
assert call(150)==0 and pm()[1]==2 and pm()[6]==0 and pm()[12:14]==[1,0] and pm()[7:9]==[2,2]
before=bytes(base.u.mem_read(base.symbols['pi_shared'],480));assert call(150)==0 and bytes(base.u.mem_read(base.symbols['pi_shared'],480))==before
assert call(151)==0 and call(152)==1;drain();assert call(152)==0 and pm()[1]==0 and pm()[13]==1
base.u.mem_write(base.symbols['pi_work'],stale_work)
assert call(126)==3 and call(127)==3 and pm()[3]==0
put('pi_client',88);assert call(122)==0 and submit(1,699,399)==0;drain()
reports=[plistlib.loads(p.split(b'\r\n\r\n',1)[1])['hidReport'] for p in output()];assert len(reports)==3 and [x[1] for x in reports]==[1,0,1]
assert reports[1]==bytes([0,0,0,0,0,0,1,0,0,0,0,0]) and reports[2]==bytes([0,1,32,3,224,1,1,0,0,0,0,0])
checks.append('focus loss drops queued/detached moves, withdraws client/readiness and orders all-up before a fresh down; stale work cannot replay after resume')
assert pm()[7:9]==[3,3] and pm()[12]==1;assert call(153)==0 and call(152)==3
checks.append('shared input and cancellation counters remain monotonic; terminal protocol faults cannot be resumed as focus pauses')
begin();assert call(150)==0;assert call(151)==0 and call(152)==0
assert pm()[5]==0 and not output()
checks.append('idle focus pause/resume creates no fake HID report or new contact')
for field,value in [(3,901),(4,72),(5,2),(8,640),(10,1)]:
 begin();modify(field,value);before=bytes(base.u.mem_read(base.symbols['pi_shared'],480));assert call(150)==3 and bytes(base.u.mem_read(base.symbols['pi_shared'],480))==before
begin();assert call(150)==0;modify(3,901);before=bytes(base.u.mem_read(base.symbols['pi_shared'],480));assert call(152)==3 and bytes(base.u.mem_read(base.symbols['pi_shared'],480))==before
checks.append('foreign session/epoch/revision/geometry and replacement maps are rejected without mutation')
begin();assert submit(1)==0;drain();assert call(154)==0 and call(150)==4 and pm()[12]==0xffffffff and not pm()[13];assert call(151)==0;drain();assert call(152)==4 and pm()[1]==1
assert [plistlib.loads(p.split(b'\r\n\r\n',1)[1])['hidReport'][1] for p in output()]==[1,0]
checks.append('cancellation exhaustion withdraws input, still permits ordered release and never wraps or resumes')
begin();call(73);before=bytes(base.u.mem_read(base.symbols['pi_shared'],480));assert call(150)==3 and bytes(base.u.mem_read(base.symbols['pi_shared'],480))==before
checks.append('stale event generations cannot alter input readiness through focus operations')
report=dict(passed=True,compiledARM=True,groups=len(checks),checks=checks,sourceSHA256=pins,armSHA256=base.sha(OUT/'harness.elf'),ownerContextBytes=376,sharedContextBytes=480,noSharedABIChange=True,orderedReleaseVerified=True,staleWorkRejected=True,nativeUIFocusTested=False,physicalPhoneTested=False,scope='Production projection input owner plus reversible focus policy on ARM; real HID/event cipher and independent phone bytes. Explicit local map/mutex fixture, no native UI focus proof here.')
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
