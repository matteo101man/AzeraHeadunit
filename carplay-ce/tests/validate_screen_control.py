"""Public UI mailbox -> detached native owner -> real paired event commands."""
from pathlib import Path
HERE=Path(__file__).resolve().parents[1]
parent=HERE/'tests/validate_screen_resource.py';code=parent.read_text().split('\nchecks=[]',1)[0]
anchor="exec(compile(code,str(parent),'exec'))"
insert="""code=code.replace('screen-resource-tests','screen-control-tests').replace('screen-resource-arm.c','screen-control-arm.c').replace("HERE/'screen-resource.c']","HERE/'screen-resource.c',HERE/'screen-transfer.c',HERE/'screen-permanent.c',HERE/'screen-control.c',HERE/'screen-control-owner.c',HERE/'ce-screen-control.c']")
code=code.replace(".replace('return handler_status;','return cp_screen_resource_request(&resource,&resource_parser,p,v);')", ".replace('return handler_status;','return cp_screen_resource_request(&resource,&resource_parser,p,v);').replace('uint32_t i,n=v->bytes;', 'uint32_t i,n=v->bytes;cp_screen_control_response(&screen_owner,e,seq,status);')")
"""
assert code.count(anchor)==1;code=code.replace(anchor,insert+anchor);exec(compile(code,str(parent),'exec'))
for p in [parent,Path(__file__),HERE/'screen-control.h',HERE/'screen-control-owner.h',HERE/'ce-screen-control.h',HERE/'screen-transfer.h',HERE/'screen-permanent.h',HERE/'tests/screen-control-arm.c']:pins[str(p.relative_to(ROOT))]=base.sha(p)
old_start=start
def start():
 mode(29);old_start();assert mode(20)==0
def sm():return list(struct.unpack('<32I',base.u.mem_read(base.symbols['screen_shared'],128)))
def setm(i,v):base.u.mem_write(base.symbols['screen_shared']+i*4,struct.pack('<I',v))
def publish():assert mode(26)==0 and mode(21)==0
def queue(seq=1,op=1):put('sc_sequence',seq);put('sc_operation',op);return mode(22)
def apply():assert mode(23)==0;r=mode(24);assert mode(25)==0;return r
def expected(borrow):
 r=dict(resourceID=1,transferType=3 if borrow else 4,borrowID='AzeraNativeUI')
 if borrow:r.update(transferPriority=500,unborrowConstraint=500)
 return dict(type='changeModes',params=dict(resources=[r]))
def value(entity=1):return dict(type='modesChanged',params=dict(resources=[dict(resourceID=1,entity=entity,permanentEntity=1)]))
checks=[]
start();publish();assert mode(27)==1 and len(sm())==32 and sm()[7:12]==[1,0,0,0,0]
assert queue()==0 and queue()==1 and apply()==7;seq=sm()[14];assert sm()[12:17]==[1,7,seq,0,1] and not sm()[17] and not mode(1)
poll(lambda m:m[4]==1);assert output()[0]==__import__('event_service_vectors').command(base.oracles['bplist'],seq,expected(True));assert queue(2,2)==1
incoming([packet(seq)]);poll(lambda m:m[6]==1);publish();assert sm()[12:17]==[1,0,seq,200,1] and not mode(1)
exchange(command(101,value(2)));publish();assert sm()[8:12]==[1,2,1,1]
assert queue(2,2)==0 and apply()==7;seq=sm()[14];poll(lambda m:m[4]==2);assert output()[-1]==__import__('event_service_vectors').command(base.oracles['bplist'],seq,expected(False))
incoming([packet(seq)]);poll(lambda m:m[6]==2);publish();assert sm()[13]==0 and sm()[9]==2
exchange(command(102,value(1)));publish();assert sm()[9]==1
checks.append('128-byte public mailbox queues exact encrypted borrow/return commands; neither request nor final 200 grants screen ownership')
assert queue(3)==0 and apply()==7;seq=sm()[14];poll(lambda m:m[4]==3);incoming([packet(seq,404)]);poll(lambda m:m[6]==3);publish();assert sm()[12:17]==[3,6,seq,404,1] and sm()[9]==1
for e,q,s in [(71,seq+1,200),(72,seq,200),(71,seq,199)]:put('sc_epoch',e);put('sc_cseq',q);put('sc_status',s);before=sm();assert mode(28) in [2,3];publish();assert sm()==before
assert mode(24)==3 and meta()[3]==3
checks.append('correlated rejection is visible without ownership changes; foreign, duplicate and informational responses and detached-work replay cannot resend')
start();publish();assert queue()==0 and mode(23)==0;put('now',2500);assert mode(24)==5 and mode(25)==0 and sm()[12:16]==[1,5,0,0] and meta()[2]==0
start();publish();assert queue()==0 and mode(23)==0
for field in ['session','epoch','generation']:
 offset={'session':8,'epoch':12,'generation':16}[field];original=bytes(base.u.mem_read(base.symbols['screen_work'],24));base.u.mem_write(base.symbols['screen_work']+offset,struct.pack('<I',999));assert mode(24)==3 and meta()[2]==0;put('screen_work',original)
for i,v in [(3,999),(4,999),(5,999),(1,2),(2,129)]:
 original=bytes(base.u.mem_read(base.symbols['screen_shared'],128));setm(i,v);before=sm();assert mode(25)==3 and sm()==before;put('screen_shared',original)
checks.append('expired local actions never reach transport; detached session/USB generation and replacement mapping identities are fenced without mutation')
start();publish();put('night',0);assert call(63)==0 and queue()==0 and mode(23)==0 and mode(24)==1 and mode(25)==0
assert sm()[12]==0 and sm()[17]==1 and meta()[2]==1;poll(lambda m:m[4]==1);assert mode(24)==7 and mode(25)==0
poll(lambda m:m[4]==2);before=sm();put('sc_epoch',71);put('sc_cseq',sm()[14]);put('sc_status',199);assert mode(28)==2;publish();assert sm()[12:17]==before[12:17]
checks.append('transport backpressure retains the same local slot until accepted; informational responses cannot complete its pending request')
start();publish();assert queue()==0 and apply()==7;poll(lambda m:m[4]==1);put('now',9000);assert call(61)==5 and mode(26)==3 and mode(21)==0 and sm()[7]==0 and sm()[13]==3
start();publish();assert queue()==0 and mode(23)==0;call(73);assert mode(24)==3 and mode(26)==3 and owner.meta()[0]==1
checks.append('event timeout and replacement generation withdraw readiness and pending outcome without touching replacement transport')
start();publish();setm(12,0xffffffff);assert queue()==4
for i,v in [(23,1),(8,2),(9,3),(10,3),(11,1),(7,2)]:
 start();publish();setm(i,v);assert mode(27)==0 and queue()==3
start();publish();assert queue(1,5)==2;put('now',4000);assert mode(27)==0 and queue()==3
checks.append('counter exhaustion, reserved words, invalid ownership snapshots, unknown operations and stale heartbeat reject without issuing commands')
# CE bridge: all protocol work must occur after a successfully released mutex.
start();assert mode(30)==0 and queue()==0;put('release_fail',1);assert mode(31)==1 and meta()[2]==0 and base.word('held')==1
assert mode(31)==1 and meta()[2]==0;put('release_fail',0);assert mode(31)==7 and meta()[3]==1 and base.word('held')==0 and not sm()[17]
poll(lambda m:m[4]==1);incoming([packet(sm()[14])]);poll(lambda m:m[6]==1);assert mode(31)==1 and sm()[13]==0 and mode(32)==0 and not any(sm())
checks.append('CE mapping bridge detaches work under nonblocking mutex, defers backend on failed unlock and sends once after recovery')
start();assert mode(30)==0 and queue()==0;put('release_fail_at',3);assert mode(31)==1 and meta()[3]==1 and not sm()[17]
put('release_fail_at',0);assert mode(31)==1 and meta()[3]==1 and base.word('held')==0;assert mode(32)==0
checks.append('failed release after completed acknowledgment does not replay a cleared mailbox slot or strand the owner')
start();assert mode(30)==0 and queue()==0
for tick in [2000,3000,4000,5000]:
 put('now',tick);assert mode(36)==0 and mode(27)==1 and sm()[6]==tick and sm()[17]==1 and sm()[22]==1000 and meta()[2]==0
assert mode(31)==5 and sm()[12:16]==[1,5,0,0] and not sm()[17] and meta()[2]==0
put('wait_result',258);assert mode(36)==1;put('wait_result',0);put('release_fail',1);assert mode(36)==1 and base.word('held')==1;put('release_fail',0);assert mode(36)==0 and not base.word('held');assert mode(32)==0
checks.append('heartbeat-only input drain keeps the channel live without dispatching or renewing a queued action; expired work still never reaches transport')
start();assert mode(30)==0;assert mode(33)==1 and mode(34)==0 and sm()[7]==1
assert queue()==0;put('wait_result',258);assert mode(31)==1 and meta()[2]==0;put('wait_result',0);assert mode(31)==7 and meta()[3]==1
put('unmap_fail',1);assert mode(32)==1 and not any(sm());put('unmap_fail',0);put('close_fail',101);assert mode(32)==1;put('close_fail',0);assert mode(32)==0
for fail in [1,2,3]:
 start();put('create_fail',fail);assert mode(30)==2;put('create_fail',0);assert mode(32)==0
start();assert mode(30)==0;setm(3,902);before=sm();assert mode(31)==3 and mode(32)==0 and sm()==before
start();assert mode(30)==0;put('wait_result',0x80);assert mode(31)==3 and meta()[2]==0;put('wait_result',0);assert mode(32)==0
checks.append('CE contention, duplicate publisher, partial open and cleanup failures retain ownership for retry; foreign/abandoned mappings never dispatch')
report=dict(passed=True,compiledARM=True,groups=len(checks),checks=checks,sourceSHA256=pins,armSHA256=base.sha(OUT/'harness.elf'),sharedBytes=128,ceBridgeBytes=mode(35),nativeUSBMailboxTested=False,physicalPhoneTested=False,scope='Production public screen mailbox and CE owner bridge on ARM, real paired event encryption plus independent Rust wire oracle. OS handles are explicit failure fixtures; normal app navigation and native USB mailbox proof are separate.')
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
