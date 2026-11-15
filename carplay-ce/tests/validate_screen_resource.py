"""Paired screen ownership snapshots, bounded parsing and atomic replacement."""
from pathlib import Path
HERE=Path(__file__).resolve().parents[1]
parent=HERE/'tests/validate_hid_input_mode.py';code=parent.read_text().split('checks=[]',1)[0]
code=code.replace('hid-input-mode-tests','screen-resource-tests').replace('hid-input-mode.c','screen-resource.c').replace('hid-input-mode.h','screen-resource.h').replace('hid-input-mode-arm.c','screen-resource-arm.c').replace('cp_hid_mode_request(&hid_mode,&hid_parser','cp_screen_resource_request(&resource,&resource_parser')
exec(compile(code,str(parent),'exec'))
for p in [parent,HERE/'tests/validate_screen_resource.py']:pins[str(p.relative_to(ROOT))]=base.sha(p)
def value(entity=1,permanent=1):return dict(type='modesChanged',params=dict(resources=[dict(resourceID=1,entity=entity,permanentEntity=permanent)]))
checks=[]
start();assert mode(1)==0 and mm()[3:6]==[0,0,0]
for obj in [value(3),value(False),value('1'),value(permanent=3),dict(type='modesChanged',params=dict(resources=[dict(resourceID=1,entity=1),dict(resourceID=1,entity=2)]))]:exchange(command(1,obj),400);assert mm()[3:6]==[0,0,0] and mm()[9:11]==[0,0]
checks.append('unknown ownership is unavailable; invalid initial grants and duplicate main-screen entries cannot authorize input')
p=command(2,value());incoming([p[:17],p[17:51],p[51:]]);poll(lambda m:m[5]==6 and not m[12] and not owner.meta()[21]);assert output()[-1]==base.expected(p,200) and mode(1)==1 and mm()[3:6]==[1,1,1] and mm()[9:11]==[1,1]
exchange(command(3,value(2,1)));assert not mode(1) and mm()[3:6]==[1,2,1] and mm()[9:11]==[2,2]
exchange(command(4,value()));assert mode(1) and mm()[9:11]==[3,3]
exchange(command(5,value()));assert mode(1) and mm()[9:11]==[4,3]
checks.append('current entity controls grants and borrowed-screen withdrawal independently of permanent owner; duplicate snapshots are idempotent')
saved=mm()[3:6]+mm()[9:11]
invalid=[value(0xffffffffffffffff),dict(type='modesChanged',params=dict(resources=True)),dict(type='modesChanged',params=dict(resources=[dict(resourceID=1,entity=2),False])),dict(type='modesChanged',params=dict(resources=[dict(resourceID=1,entity=2),dict(resourceID=1,entity=1)]))]
for i,obj in enumerate(invalid):exchange(command(10+i,obj),400);assert mm()[3:6]+mm()[9:11]==saved
for obj in [dict(type='modesChanged',params=dict(appStates=[])),dict(type='modesChanged',params=dict(resources=[dict(resourceID=2,entity=1)])),dict(type='modesChanged',params=dict(resources=[])),dict(type='other',payload=bytes(9000))]:exchange(command(20,obj),404);assert mm()[3:6]+mm()[9:11]==saved
checks.append('malformed multi-entry snapshots roll back atomically; audio/app-state-only and unrelated notifications leave screen state unchanged')
exchange(command(21,dict(type='modesChanged',params=dict(resources=[dict(resourceID=2,entity=2),dict(resourceID=1,entity=0)]))));assert not mode(1) and mm()[4:6]==[0,1]
exchange(command(22,dict(type='modesChanged',params=dict(resources=[dict(resourceID=1,entity=1)]))));assert mode(1) and mm()[4:6]==[1,1]
for p in [command(23,value(),content_type='text/plain'),command(24,body=b'not plist'),command(25,body=plistlib.dumps(value(0.0),fmt=plistlib.FMT_BINARY))]:exchange(p,400)
assert mode(7)==400 and mode(8)==400 and mm()[7]==1
checks.append('none/controller changes and omitted permanent ownership preserve the expected snapshot; malformed scalars/media/spans erase parser without partial updates')
mode(9);before=mm()[9:11];exchange(command(26,value(2,1)),500);assert mm()[9:11]==before and mode(1)
mode(6);exchange(command(27,value()),500);assert mm()[9]==0xffffffff and mode(1)
checks.append('acceptance and revision exhaustion reject without wrapping or changing current screen ownership')
mode(4);assert not mode(1) and not any(mm()[:6]) and not mm()[8];assert mode(0)==3;mode(5)
start();exchange(command(28,value()));call(73);assert not mode(1) and not any(mm()[:6]) and owner.meta()[0]==1
checks.append('pairing loss and replacement generation erase only local ownership and never stop the replacement event backend')
start();exchange(command(29,value()));bad=bytearray(base.record(read,command(30,value(2)),inbound));bad[-1]^=1;owner.feed(bytes(bad))
for _ in range(1000):
 r=call(61)
 if r>1:break
assert r>1 and not mode(1) and not any(mm()[:6]);mode(2);assert mm()[7]==1 and not mm()[8]
checks.append('event authentication failure and explicit stop withdraw local ownership and erase all borrowed references')
report=dict(passed=True,compiledARM=True,groups=len(checks),contextBytes=36,checks=checks,sourceSHA256=pins,armSHA256=base.sha(OUT/'harness.elf'),pairedEventRequestsTested=True,currentEntityControlsFocus=True,resourceRequestsImplemented=False,nativeUSBFocusTested=False,physicalPhoneTested=False,scope='Main-screen modesChanged policy in actual paired event service/AEAD, independent phone and Rust wire oracle. No audio ownership, factory UI integration or physical acceptance.')
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
