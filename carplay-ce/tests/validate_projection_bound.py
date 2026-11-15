"""Match video identity/geometry before any UI claim, message or lease refresh."""
from pathlib import Path
base=Path(__file__).with_name('validate_projection_client.py').read_text();base=base[:base.index('checks=[]')].replace('build/projection-client-tests','build/projection-bound-tests').replace('tests/projection-client-arm.c','tests/projection-bound-arm.c')
exec(compile(base,str(Path(__file__)),'exec'))
pins[str(Path(__file__).with_name('validate_projection_client.py').relative_to(ROOT))]=sha(Path(__file__).with_name('validate_projection_client.py'))
checks=[]
call(0);assert call(10)==0;assert call(11)==0 and meta()[8]==1;assert call(12)==0;assert call(4)==0
checks.append('matching rendered receiver/session/stream/geometry admits one claim and ordinary input with one IPC lock per operation')
for field in range(9):
 call(0);u.mem_write(symbols['match']+field*4,struct.pack('<I',[901,72,2,640,360,1,1,640,360][field]));before=bytes(u.mem_read(symbols['mapping'],480));assert call(10)==1 and meta()[:8]==[0]*8 and bytes(u.mem_read(symbols['mapping'],480))==before
checks.append('every identity and viewport field is checked before claiming; mismatch leaves the complete mapping untouched')
for field,bad in [(3,901),(4,72),(5,2),(8,640),(9,360),(10,1),(11,1),(12,640),(13,360)]:
 call(0);assert call(10)==0;shared(field,bad);before=bytes(u.mem_read(symbols['mapping'],480));assert call(11)==3 and call(4)==0 and bytes(u.mem_read(symbols['mapping'],480))==before
call(0);assert call(10)==0;shared(12,640);before=bytes(u.mem_read(symbols['mapping'],480));assert call(12)==3 and call(4)==0 and bytes(u.mem_read(symbols['mapping'],480))==before
checks.append('changed geometry or generation cannot accept contacts or heartbeat refresh; close never cancels into mismatched metadata')
call(0);put('release_ok',0);assert call(10)==1 and meta()[:3]==[0,1,1];put('release_ok',1);assert call(4)==0 and meta()[:8]==[0]*8
call(0);put('lock_result',128);before=bytes(u.mem_read(symbols['mapping'],480));assert call(10)==1 and bytes(u.mem_read(symbols['mapping'],480))==before
call(0);assert call(10)==0;put('lock_result',258);assert call(11)==1 and meta()[3]==1;put('lock_result',0);assert call(12)==0 and meta()[3]==0;assert call(4)==0
checks.append('failed open unlock, abandoned lock and nonblocking contention retain ownership or request release without replaying a dropped contact')
report=dict(passed=True,compiledARM=True,groups=len(checks),checks=checks,sourceSHA256=pins,armSHA256=sha(OUT/'harness.elf'),clientBytes=64,matchBytes=36,nativeOSInThisProof=False)
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
