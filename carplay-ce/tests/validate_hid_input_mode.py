"""Paired event AEAD -> strict pen mode policy -> independently decoded replies."""
from pathlib import Path
HERE=Path(__file__).resolve().parents[1]
base_file=HERE/'tests/validate_event_service.py';code=base_file.read_text().split('cases=[]',1)[0]
code=code.replace("OUT=HERE/'build/event-service-tests'","OUT=HERE/'build/hid-input-mode-tests'")
code=code.replace("[HERE/'event-message.c',HERE/'event-service.c']","[HERE/'event-message.c',HERE/'event-service.c',HERE/'bplist-view.c',HERE/'hid-input-mode.c']")
old="(HERE/'tests/event-service-arm.c').read_text().replace('/* @EVENT_OWNER_FIXTURE@ */',fixture)"
new="(HERE/'tests/hid-input-mode-arm.c').read_text().replace('/* @SERVICE_FIXTURE@ */',"+old+".replace('return handler_status;','return cp_hid_mode_request(&hid_mode,&hid_parser,p,v);'))"
assert code.count(old)==1;code=code.replace(old,new);exec(compile(code,str(base_file),'exec'))
for p in [base_file,HERE/'hid-input-mode.h',HERE/'bplist-view.h',HERE/'tests/hid-input-mode-arm.c']:
 pins[str(p.relative_to(ROOT))]=base.sha(p)

def mode(op):
 base.u.reg_write(base.UC_ARM_REG_R0,op);base.u.reg_write(base.UC_ARM_REG_SP,0x7ff000);base.u.reg_write(base.UC_ARM_REG_LR,0x500000);base.u.emu_start(base.symbols['Mode'],0x500000,count=100000000);assert base.u.reg_read(base.UC_ARM_REG_PC)==0x500000;return base.u.reg_read(base.UC_ARM_REG_R0)
def mm():mode(3);return list(struct.unpack('<12I',base.u.mem_read(base.symbols['mode_meta'],48)))
service_start=start
def start():
 global inbound
 mode(2);service_start();inbound=0;assert mode(0)==0 and not mode(1)
def incoming(parts):
 global inbound
 data=b''
 for p in parts:data+=base.record(read,p,inbound);inbound+=1
 owner.feed(data)
def command(seq,obj=None,body=None,path='/command',method='POST',content_type='application/x-apple-binary-plist'):
 if body is None:body=reference_plist(base.oracles['bplist'],obj)
 p=base.req(method,path,seq,body)
 if content_type:p=p.replace(b'\r\nContent-Length:',b'\r\nContent-Type: '+content_type.encode()+b'\r\nContent-Length:')
 return p
def value(mode_value=0,uuid='2a2a2a2a'):return dict(type='hidSetInputMode',params=dict(hidInputMode=mode_value,uuid=uuid))
def exchange(p,status=200):
 before=len(output());requests=meta()[5];incoming([p]);poll(lambda m:m[5]==requests+1 and not m[12] and not owner.meta()[21]);assert output()[before:]==[base.expected(p,status)] and mm()[7]==1
checks=[]
start();p=command(101,value());incoming([p[:19],p[19:47],p[47:]]);poll(lambda m:m[5]==1 and not m[12] and not owner.meta()[21]);assert output()==[base.expected(p,200)] and mode(1)==1 and mm()[3:6]==[1,1,1] and mm()[6:8]==[28,1]
checks.append('default mode uses nested params and exact advertised UUID; cross-record authenticated request produces independently decrypted Rust-matching 200 and erases parser')
exchange(command(102,value()));assert mm()[3:6]==[1,2,1]
base.load(bytes([0,1,67,0,53,0,1,0,0,0,0,0]));assert call(62)==0;poll(lambda m:m[4]==1);seq=base.word('command_sequence');before=len(output());q=command(103,value());incoming([q+packet(seq)]);poll(lambda m:m[5]==3 and m[6]==1 and not m[12] and not owner.meta()[21]);assert output()[before:]==[base.expected(q,200)] and mm()[3:6]==[1,3,1]
checks.append('duplicate default requests are idempotent while a real HID report is in flight; interleaved phone response still completes its exact sequence')
invalid=[(value(n),400) for n in [1,2,3,4,255,0xffffffffffffffff]]+[(value(False),400),(value('0'),400),(value(uuid='other'),404),(dict(type='unknown'),404),(dict(type='hidSetInputMode'),400),(dict(type='hidSetInputMode',params=[]),400),(dict(type='hidSetInputMode',params=dict(uuid='2a2a2a2a')),400),(True,400)]
for i,(obj,status) in enumerate(invalid):exchange(command(110+i,obj),status);assert mm()[3:6]==[1,3,1]
exchange(command(139,dict(type='labEvent',value=1),content_type=None),404);assert mm()[3:6]==[1,3,1]
exchange(command(138,dict(type='other',payload=bytes(9000))),404);assert mm()[3:6]==[1,3,1]
checks.append('unsupported character/scrolling/dialpad modes, invalid scalars/shapes and foreign devices never change arming or report acceptance')
for body in [b'not a plist',b'x'*8193,plistlib.dumps(value(0.0),fmt=plistlib.FMT_BINARY)]:exchange(command(140,body=body),400)
exchange(command(141,value(),content_type='text/plain'),400);exchange(command(142,value(),method='GET'),404);exchange(command(143,value(),path='/wrong'),404);assert mm()[3:6]==[1,3,1]
checks.append('malformed/oversized bodies, real/bool/string modes and wrong method/path/media type return explicit failures without stale parser state')
assert mode(7)==400 and mode(8)==400 and mm()[7]==1
mode(6);exchange(command(144,value()),500);assert mm()[3:6]==[1,0xffffffff,1]
checks.append('invalid borrowed spans fail before access; acceptance counter exhaustion returns 500 without wrap')
mode(4);assert mode(1)==0 and not any(mm()[:6]) and not mm()[8];assert mode(0)==3;mode(5)
start();exchange(command(145,value()));assert mode(1)==1;call(73);assert mode(1)==0 and not any(mm()[:6]) and not mm()[8];assert owner.meta()[0]==1
checks.append('loss of pairing and replacement event generation erase only local mode state; replacement transport remains owned by its real owner')
start();exchange(command(146,value()));tampered=bytearray(base.record(read,command(147,value()),inbound));tampered[-1]^=1;owner.feed(bytes(tampered))
for _ in range(1000):
 r=call(61)
 if r>1:break
assert r>1 and not mode(1) and not any(mm()[:6]);mode(2);assert mm()[7]==1 and not mm()[8]
checks.append('bad event authentication closes the actual event service; ready/stop erase arming and borrowed references')
report=dict(passed=True,compiledARM=True,groups=len(checks),contextBytes=28,checks=checks,sourceSHA256=pins,armSHA256=base.sha(OUT/'harness.elf'),pairedEventRequestsTested=True,supportedMode=0,unsupportedModesAreDisableCommands=False,productionHIDAdvertised=False,nativeUSBModeTested=False,physicalPhoneTested=False,scope='Production default pen input-mode policy under actual event message/service/AEAD and independent paired phone crypto. Explicit TCP/mutex fixtures; native USB arming and physical acceptance remain separate.')
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
