"""Real ARM Take/Untake and public mailbox versus an unmodified phone model."""
from pathlib import Path
HERE=Path(__file__).resolve().parents[1]
parent=HERE/'tests/validate_screen_control.py';code=parent.read_text().split('\nchecks=[]',1)[0].replace('screen-control-tests','screen-permanent-tests');exec(compile(code,str(parent),'exec'))
import resource_oracle as oracle
reference=oracle.build();model_path=HERE/'build/resource-oracle/build.json'
for p in [parent,Path(__file__),HERE/'tests/resource_oracle.py',model_path]:pins[str(p.relative_to(ROOT))]=base.sha(p)
def notify(seq,value):exchange(command(seq,oracle.wire_value(value)));publish()
def state():return sm()[8:12]
def send(sequence,operation,value):
 assert queue(sequence,operation)==0 and apply()==7;seq=sm()[14];count=meta()[3];poll(lambda m:m[4]==count)
 assert output()[-1]==__import__('event_service_vectors').command(base.oracles['bplist'],seq,value);return seq
def response(seq,status=200):incoming([packet(seq,status)]);count=meta()[6]+1;poll(lambda m:m[6]==count);publish()
checks=[]
take=oracle.permanent(True);untake=oracle.permanent(False);values=oracle.run(['reset',oracle.line(take['params']['resources'][0]),oracle.line(untake['params']['resources'][0])])
start();notify(501,values[0]);assert state()==[1,1,1,1]
seq=send(1,3,take);assert state()==[1,1,1,1];response(seq);assert state()==[1,1,1,1];notify(502,values[1]);assert state()==[1,2,2,2] and not mode(1)
checks.append('Take matches independent Rust bytes; unmodified phone model changes current/permanent ownership, while queue and 200 alone leave both unchanged')
seq=send(2,4,untake);assert state()==[1,2,2,2];response(seq);assert state()==[1,2,2,2];notify(503,values[2]);assert state()==[1,1,1,3] and mode(1)
assert 'borrowID' not in untake['params']['resources'][0] and list(untake['params']['resources'][0])==['resourceID','transferType']
checks.append('Untake omits borrow IDs and take-only constraints, and only the correlated notification returns current/permanent ownership to phone')
seq=send(3,3,take);response(seq,404);assert sm()[13]==6 and state()==[1,1,1,3]
checks.append('rejected permanent transfer exposes failure without granting or withdrawing the last authenticated ownership state')
borrow=dict(type='changeModes',params=dict(resources=[dict(resourceID=1,transferType=3,borrowID='AzeraNativeUI',transferPriority=500,unborrowConstraint=500)]))
unborrow=dict(type='changeModes',params=dict(resources=[dict(resourceID=1,transferType=4,borrowID='AzeraNativeUI')]))
commands=[take,borrow,untake,unborrow];values=oracle.run(['reset']+[oracle.line(c['params']['resources'][0]) for c in commands])
start();notify(510,values[0])
for i,(op,c) in enumerate(zip([3,1,4,2],commands),1):
 seq=send(i,op,c);before=state();response(seq);assert state()==before;notify(510+i,values[i])
 if i==3:assert state()[1:3]==[2,1] and not mode(1)
assert state()[1:3]==[1,1] and mode(1)
checks.append('real phone borrow stack survives Untake: permanent phone ownership does not resume input until the remaining borrow is explicitly returned')
start();before=meta()[2];put('sc_operation',2);assert mode(37)==2 and base.word('sc_cseq')==0 and meta()[2]==before
assert mode(38)==2 and mode(39)==2;publish();assert queue(1,5)==2 and meta()[2]==before
checks.append('invalid booleans/pointers and unknown public operations consume no wire sequence or ownership state')
start();put('sc_operation',1);assert mode(37)==0 and mode(37)==1 and not base.word('sc_cseq');poll(lambda m:m[4]==1)
for i in range(7):put('sc_operation',i%2);assert mode(37)==0;poll(lambda m:m[4]==i+2)
assert mode(37)==1 and not base.word('sc_cseq') and meta()[1]==8
checks.append('permanent transfers retain bounded single-transmit/eight-transaction backpressure with zero output CSeq on WAIT')
start();publish();seq=send(1,3,take);put('now',9000);assert call(61)==5 and mode(26)==3 and mode(21)==0 and not sm()[7] and sm()[13]==3
start();call(73);put('sc_operation',1);assert mode(37)==3 and not base.word('sc_cseq') and owner.meta()[0]==1
checks.append('final reply timeout and stale generation withdraw availability without replay or stopping a replacement backend')
report=dict(passed=True,compiledARM=True,groups=len(checks),checks=checks,sourceSHA256=pins,armSHA256=base.sha(OUT/'harness.elf'),independentPhoneModel=True,phoneModelCommit=reference['commit'],phoneOracleBuildSHA256=base.sha(model_path),supportedPermanentTransfers=[1,2],publicOperations=[3,4],sharedBytes=128,nativeUSBPermanentTested=False,physicalPhoneTested=False,scope='Production ARM typed permanent transfers and named-mailbox policy with actual paired event cipher, Rust wire oracle and unmodified MIT phone resource model. Does not establish Apple iOS or physical compatibility.')
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
