"""Actual paired event requests without fabricating screen ownership from ACKs."""
from pathlib import Path
HERE=Path(__file__).resolve().parents[1]
parent=HERE/'tests/validate_screen_resource.py';text=parent.read_text();code=text.split('\nchecks=[]',1)[0]
# The parent itself transforms the HID fixture: append our transformations
# before it executes that generated prefix, retaining the same independent phone.
anchor="exec(compile(code,str(parent),'exec'))"
insert="code=code.replace('screen-resource-tests','screen-transfer-tests').replace('screen-resource-arm.c','screen-transfer-arm.c').replace(\"HERE/'screen-resource.c']\",\"HERE/'screen-resource.c',HERE/'screen-transfer.c']\")\n"
assert code.count(anchor)==1;code=code.replace(anchor,insert+anchor);exec(compile(code,str(parent),'exec'))
for p in [HERE/'screen-transfer.h',HERE/'tests/screen-transfer-arm.c',HERE/'tests/validate_screen_resource.py',Path(__file__)]:pins[str(p.relative_to(ROOT))]=base.sha(p)
manifest=json.loads((ROOT/'analysis/carplay-research/projection-reference/manifest.json').read_text());reference=ROOT/'analysis/carplay-research/projection-reference/native/crates/livi-cp/src/video_playback.rs';assert base.sha(reference)==manifest['files']['native/crates/livi-cp/src/video_playback.rs']['sha256'];pins[str(reference.relative_to(ROOT))]=base.sha(reference)
def transfer(borrow=1,id='VideoPlayback'):
 put('transfer_borrow',borrow);put('borrow_id',id.encode()+bytes(96-len(id.encode())));return mode(10)
def expected_value(borrow,id='VideoPlayback'):
 r=dict(resourceID=1,transferType=3 if borrow else 4,borrowID=id)
 if borrow:r.update(transferPriority=500,unborrowConstraint=500)
 return dict(type='changeModes',params=dict(resources=[r]))
def value(entity=1):return dict(type='modesChanged',params=dict(resources=[dict(resourceID=1,entity=entity,permanentEntity=1)]))
checks=[]
start();assert not mode(1) and transfer()==0;seq=base.word('transfer_sequence');poll(lambda m:m[4]==1);raw=output()[0];assert raw==__import__('event_service_vectors').command(base.oracles['bplist'],seq,expected_value(True)) and not mode(1)
incoming([packet(seq)]);poll(lambda m:m[6]==1);assert not mode(1) and mm()[3:6]==[0,0,0]
exchange(command(101,value(1)));assert mode(1)
checks.append('borrow command matches Rust binary plist/wire bytes; queueing and a correlated 200 do not fabricate a screen grant')
assert transfer(0)==0;seq=base.word('transfer_sequence');poll(lambda m:m[4]==2);assert output()[-1]==__import__('event_service_vectors').command(base.oracles['bplist'],seq,expected_value(False))
incoming([packet(seq)]);poll(lambda m:m[6]==2);assert mode(1)
exchange(command(102,value(2)));assert not mode(1)
checks.append('unborrow command omits borrow-only constraints; only a subsequent modesChanged changes current ownership')
assert transfer(1,'AzeraNativeUI')==0;seq=base.word('transfer_sequence');put('borrow_id',b'overwritten\0');poll(lambda m:m[4]==3);assert output()[-1]==__import__('event_service_vectors').command(base.oracles['bplist'],seq,expected_value(True,'AzeraNativeUI'))
incoming([packet(seq,404)]);poll(lambda m:m[6]==3);assert not mode(1) and mm()[4:6]==[2,1]
checks.append('owner ID is copied before return; rejected requests leave authoritative ownership unchanged')
start();assert transfer()==0;assert transfer()==1 and base.word('transfer_sequence')==0;poll(lambda m:m[4]==1)
for i in range(7):assert transfer(i%2)==0;poll(lambda m:m[4]==i+2)
assert transfer()==1 and base.word('transfer_sequence')==0 and meta()[1]==8
checks.append('single-transmit and eight-slot backpressure retain zero output sequence without queue growth or ownership mutation')
start();before=meta()[2]
for b,id in [(2,'x'),(1,''),(1,'x'*96),(1,'bad\n'),(1,'\x7f')]:assert transfer(b,id)==2 and base.word('transfer_sequence')==0 and meta()[2]==before and not mode(1)
assert mode(11)==2 and mode(12)==2
checks.append('invalid action/owner ID/pointers reject without consuming a CSeq')
start();assert transfer()==0;poll(lambda m:m[4]==1);put('now',9000);assert call(61)==5 and not mode(1) and not mm()[8]
start();call(73);assert transfer()==3 and base.word('transfer_sequence')==0 and owner.meta()[0]==1
checks.append('missing reply timeout and replacement generation withdraw policy without stopping a replacement transport')
report=dict(passed=True,compiledARM=True,groups=len(checks),checks=checks,sourceSHA256=pins,armSHA256=base.sha(OUT/'harness.elf'),requestDoesNotGrantOwnership=True,supportedTransfers=[3,4],nativeUSBRequestsTested=False,physicalPhoneTested=False,scope='Production typed screen borrow/unborrow through actual paired event ledger/cipher, independent phone and unchanged Rust plist/RTSP encoders. No inferred grant, native UI request routing or physical acceptance.')
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
