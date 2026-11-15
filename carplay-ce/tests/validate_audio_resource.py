"""Paired event ownership and independent factory-authority gate, on ARM."""
from pathlib import Path
parent=Path(__file__).with_name('validate_hid_input_mode.py');code=parent.read_text().split('checks=[]',1)[0]
code=code.replace('hid-input-mode-tests','audio-resource-tests').replace("HERE/'hid-input-mode.c'","HERE/'screen-resource.c',HERE/'audio-resource.c',HERE/'media-resources.c',HERE/'audio-resource-gate.c'").replace('hid-input-mode.h','audio-resource.h').replace('hid-input-mode-arm.c','audio-resource-arm.c').replace('cp_hid_mode_request(&hid_mode,&hid_parser','cp_media_resources_request(&resources,&resource_parser')
exec(compile(code,str(parent),'exec'))
for p in [parent,Path(__file__),HERE/'media-resources.h',HERE/'screen-resource.h',HERE/'audio-resource-gate.h',HERE/'audio-stream.h']:pins[str(p.relative_to(ROOT))]=base.sha(p)
reference=HERE/'tests/reference/audio-resource-reference.json';manifest=json.loads(reference.read_text());pins[str(reference.relative_to(ROOT))]=base.sha(reference)
for name,item in manifest['files'].items():
 p=ROOT/'analysis/carplay-research/audio-resource-reference'/name;assert base.sha(p)==item['sha256'];pins[str(p.relative_to(ROOT))]=base.sha(p)
def mm():mode(3);return list(struct.unpack('<24I',base.u.mem_read(base.symbols['mode_meta'],96)))
def value(entity=1,permanent=1,screen=1):return dict(type='modesChanged',params=dict(resources=[dict(resourceID=1,entity=screen,permanentEntity=screen),dict(resourceID=2,entity=entity,permanentEntity=permanent)]))
checks=[];start();assert mode(10)==0 and mode(11)==1 and mm()[12]==0
exchange(command(1,value()));assert mode(1)==1 and mm()[11]==1;assert mode(11)==0 and mm()[12]>0;first=mm()[12]
exchange(command(2,value(2,1)));assert not mode(1) and mode(11)==1 and mm()[12]==0 and mm()[11]==1
exchange(command(3,value()));assert mode(11)==0 and mm()[12]>first and mm()[15]==1
checks.append('paired current main-audio entity grants/withdraws a monotonic output token independently from screen and permanent ownership')
saved=mm()[12:16];exchange(command(4,value()));assert mode(11)==0 and mm()[12:16]==saved
exchange(command(5,value(permanent=2,screen=2)));assert mode(11)==0 and mm()[12:16]==saved and not mm()[11]
exchange(command(6,dict(type='modesChanged',params=dict(resources=[dict(resourceID=2,entity=1)]))));assert mm()[5]==2 and mode(11)==0 and mm()[12:16]==saved
checks.append('duplicate snapshots and permanent/screen-only changes preserve an existing audio token without glitches or unnecessary reopen')
mode(12);assert mode(11)==1 and mm()[12]==0;exchange(command(7,value()));assert mode(1) and mode(11)==1 and mm()[12]==0
mode(13);assert mode(11)==0;granted=mm()[12];assert granted>saved[0]
base.put('factory_lease',9);assert mode(11)==0 and mm()[12]>granted and mm()[15]==3
checks.append('phone ownership alone cannot acquire local output; losing/changing the separately supplied factory lease revokes or rotates authority')
before=mm()[3:6]+mm()[9:19]
invalid=[value(entity=3),value(entity=True),value(permanent=3),value(screen=3),dict(type='modesChanged',params=dict(resources=[dict(resourceID=2,entity=2),dict(resourceID=1,entity=False)])),dict(type='modesChanged',params=dict(resources=[dict(resourceID=1,entity=1),dict(resourceID=2,entity=2),dict(resourceID=2,entity=1)])),dict(type='modesChanged',params=dict(resources=[dict(resourceID=1,entity=2),dict(resourceID=2,entity=3)]))]
for i,obj in enumerate(invalid):exchange(command(20+i,obj),400);assert mm()[3:6]+mm()[9:19]==before
exchange(command(39,body=plistlib.dumps(value(entity=1.0),fmt=plistlib.FMT_BINARY)),400);assert mm()[3:6]+mm()[9:19]==before
checks.append('malformed or duplicate screen/audio snapshots stage both policies and commit neither, preventing partial cross-resource grants')
for obj in [dict(type='modesChanged',params=dict(appStates=[])),dict(type='modesChanged',params=dict(resources=[])),dict(type='modesChanged',params=dict(resources=[dict(resourceID=99,entity=1)])),dict(type='other')]:exchange(command(40,obj),404);assert mm()[3:6]+mm()[9:19]==before
for p in [command(41,value(),content_type='text/plain'),command(42,body=b'bad'),command(43,value(),body=b'x'*8193)]:exchange(p,400);assert mm()[3:6]+mm()[9:19]==before
assert mode(7)==400 and mode(8)==400 and mm()[7]==1
checks.append('unrelated app/unknown-resource notifications and malformed media/spans change no authority and retain no parser views')
accepted_before=mm()[9];pending_before=meta()[4];base.load(bytes([0,1,67,0,53,0,1,0,0,0,0,0]));assert call(62)==0;poll(lambda m:m[4]==pending_before+1);seq=base.word('command_sequence')
incoming([packet(seq)]);poll(lambda m:m[6]>=1 and not owner.meta()[21]);assert mm()[9]==accepted_before and mode(11)==0 and mm()[12]==before[6]
checks.append('matching successful event command responses retire transactions without creating or changing any ownership grant')
start();mode(10);exchange(command(50,value()));mode(11);old=mm()[12];mode(14);assert mm()[12]==0 and mm()[13]>=old and not mm()[16]
assert mode(10)==0 and mode(11)==0 and mm()[12]>old
mode(14);mode(15);assert mode(10)==6 and mm()[12]==0;mode(16)
assert mode(19)==2 and mode(20)==2
checks.append('stop/rebind never recycles old output generations; token exhaustion and aliased grant/owner storage fail closed')
start();mode(10);exchange(command(51,value()));mode(11);mode(6);saved=mm()[3:6]+mm()[9:11];exchange(command(52,value(2)),500);assert mm()[3:6]+mm()[9:11]==saved
start();mode(10);exchange(command(53,value()));mode(11);mode(9);saved=mm()[3:6]+mm()[9:11];exchange(command(54,value(2)),500);assert mm()[3:6]+mm()[9:11]==saved
checks.append('snapshot acceptance/revision exhaustion does not wrap or partially alter either resource policy')
for loss in [4,17,18,21,22,23]:
 start();mode(10);exchange(command(60,value()));mode(11);mode(loss);assert mode(11)==3 and mm()[12]==0 and not mm()[16] and not mode(1)
start();mode(10);exchange(command(61,value()));mode(11);call(73);assert mode(11)==3 and mm()[12]==0 and owner.meta()[0]==1
checks.append('control pairing/cipher loss and event epoch replacement withdraw only local output while preserving replacement backend ownership')
start();mode(10);exchange(command(62,value()));mode(11);bad=bytearray(base.record(read,command(63,value(2)),inbound));bad[-1]^=1;owner.feed(bytes(bad))
for _ in range(1000):
 r=call(61)
 if r>1:break
assert r>1 and mode(11)==3 and mm()[12]==0 and not mode(1)
checks.append('an actual event AEAD failure retires the service and invalidates the derived audio output grant')
report=dict(passed=True,compiledARM=True,groups=len(checks),checks=checks,contextBytes=36,gateBytes=mm()[19],sourceSHA256=pins,armSHA256=base.sha(OUT/'harness.elf'),pairedEventRequestsTested=True,atomicScreenAudioSnapshots=True,independentFactoryAuthorityRequired=True,ACKsGrantNothing=True,resourceRequestsImplemented=False,nativeCETested=False,physicalPhoneTested=False,scope='Production audio/screen modesChanged parsing and two-authority output gate under actual pair-verified event AEAD/service, independent Python phone and Rust replies. No factory acquisition, playback device, resident USB worker or physical phone proof in this test.')
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
