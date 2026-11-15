"""Actual encrypted initial-session SETUP/commit/teardown on ARM."""
from pathlib import Path
import contextlib,importlib.util,io,json,plistlib,struct,subprocess
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;OUT=HERE/'build/session-setup-tests';OUT.mkdir(parents=True,exist_ok=True)
spec=importlib.util.spec_from_file_location('control',HERE/'tests/validate_control_channel.py');base=importlib.util.module_from_spec(spec)
with contextlib.redirect_stdout(io.StringIO()):spec.loader.exec_module(base)
sources=[p for p in base.sources if p.name!='control-channel-arm.c']+[HERE/n for n in ['bplist-view.c','screen-offer.c','screen-stream.c','screen-stream-ip6.c','screen-setup.c','timing.c','timing-ip6.c','event-ip6.c','session-setup.c','tests/session-setup-arm.c']];pins=dict(base.pins)
for p in [*sources,*[HERE/n for n in ['bplist-view.h','screen-offer.h','screen-stream.h','screen-stream-ip6.h','screen-setup.h','timing.h','timing-ip6.h','event-ip6.h','session-setup.h','ip6.h','tests/control-channel-arm.c']],Path(__file__)]:pins[str(p.relative_to(ROOT))]=base.sha(p)
objects=[]
for p in sources:
 obj=OUT/(p.stem+'.o');base.run([base.zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O2','-ffreestanding','-fno-builtin','-I',HERE,'-c',p,'-o',obj]);objects.append(obj)
(OUT/'layout.ld').write_text((base.OUT/'layout.ld').read_text());base.run([base.zig,'build-exe',*objects,base.srp_archive,base.archive,'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',OUT/'layout.ld','-fentry=Run','-femit-bin='+str(OUT/'harness.elf')])
base.u=base.Uc(base.UC_ARCH_ARM,base.UC_MODE_ARM);base.u.mem_map(0x10000,0x500000);base.u.mem_map(0x700000,0x100000)
with (OUT/'harness.elf').open('rb') as f:
 e=base.ELFFile(f);base.symbols={s.name:s['st_value'] for s in e.get_section_by_name('.symtab').iter_symbols()}
 for s in e.iter_sections():
  if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS':base.u.mem_write(s['sh_addr'],s.data())
call,put,feed,view,advance,drain,req,record=base.call,base.put,base.feed,base.view,base.advance,base.drain,base.req,base.record
def meta():call(44);return list(struct.unpack('<32I',base.u.mem_read(base.symbols['session_meta'],128)))
def bp(v):return plistlib.dumps(v,fmt=plistlib.FMT_BINARY,sort_keys=False)
offer=bp(dict(timingPort=45402,timingProtocol='NTP',keepAliveLowPower=False));screen=bp(dict(streams=[dict(type=110,streamConnectionID=71)]))
def reply(v):
 r=subprocess.run([str(base.oracles['bplist'])],input=(base.tree(v).hex()+'\n').encode(),capture_output=True);assert not r.returncode;return bytes.fromhex(r.stdout.decode().strip())
initial_reply=reply(dict(timingPort=45401,eventPort=45403,enabledFeatures=[]));screen_reply=reply(dict(streams=[dict(type=110,dataPort=45400)]))
def start(enabled=True):
 global read,write,nonce
 call(50);put('enabled',int(enabled));read,write=base.handshake();nonce=0
def stage(body=offer,method='SETUP',status=200,out=None):
 global nonce
 q=req(method,'rtsp://headunit/session',10+nonce,body);wire=record(read,q,nonce);assert feed(wire)==(0,len(wire));out=initial_reply if out is None and status==200 and method=='SETUP' else out or b'';actual,t=view();assert actual==record(write,base.expected(q,status,out,'application/x-apple-binary-plist' if out else None),nonce);nonce+=1;return actual,t
def rpc(*a,**k):p,t=stage(*a,**k);assert advance(t,len(p))==0;return p
cases=[]
start(False);rpc(status=500);assert meta()[10]==0
start();rpc(screen,status=400);assert meta()[18]==0
cases.append('default disabled SETUP stays unavailable; a screen offer before initial session commit allocates nothing')
start();p,t=stage();assert meta()[1:8]==[1,0,1,1,0,1,0];assert call(40)==0 and meta()[14]==0;assert advance(t,len(p)-1)==0 and meta()[2]==0;assert call(40)==0 and meta()[14]==0;assert advance(t,1)==0 and meta()[2:8]==[1,1,1,1,1,1];assert call(40)==0 and meta()[14]==1
cases.append('actual Rust-equivalent initial plist reply reserves timing/events and commits both only at the final encrypted reply byte')
rpc(screen,out=screen_reply);assert meta()[8:10]==[1,1];rpc(bp(dict(streams=[dict(type=110)])),'TEARDOWN',out=b'');assert meta()[2]==1 and meta()[4:8]==[1,1,1,1] and meta()[8:10]==[0,0]
rpc(screen,status=500);assert meta()[18]==1
cases.append('post-initial screen route uses the existing key/ID backend; stream teardown retains timing/events and rejects reused screen IDs')
rpc(b'','TEARDOWN',out=b'');assert meta()[2]==0 and meta()[4]==meta()[6]==0;rpc(status=500);assert meta()[10]==1;call(6);assert call(41)==1
cases.append('full session teardown retires all channels and same verified shared secret cannot rearm event nonces')
for body,status in [(b'bplist00',400),(bp([]),400),(bp(dict(timingPort=65536)),400),(bp(dict(timingPort=True)),400),(bp(dict(timingProtocol='PTP')),400),(bp(dict(keepAliveLowPower='yes')),400),(bp(dict(keepAliveLowPower=True)),500)]:
 start();rpc(body,status=status);assert meta()[10]==meta()[17]==0
cases.append('malformed/type-invalid/unsupported initial offers never allocate or claim unsupported PTP/low-power services')
start();put('listen_error',4);rpc(status=500);assert meta()[4]==meta()[6]==0 and meta()[10:12]==[1,1];put('listen_error',0);rpc(status=500);assert meta()[10]==1
cases.append('event listener allocation failure rolls back timing and burns session/event shared-secret reservations')
start();put('udp_error',1);rpc(status=500);assert meta()[4]==meta()[6]==0 and meta()[10:12]==[1,0];put('udp_error',0);rpc(status=500);assert meta()[10]==1
cases.append('timing allocation failure exposes no event port and cannot retry the same shared-secret reservation')
start();p,t=stage();put('lease',2);before=meta()[11:15]+meta()[24:26];assert advance(t,len(p))==2 and call(41)==1 and meta()[11:15]+meta()[24:26]==before
cases.append('generation changes reject initial commit and stop without touching replacement UDP/TCP resources')
start();stage();put('now',11000);assert call(5)==5 and call(41)==1 and meta()[11]==1
cases.append('unsent initial reply timeout retires prepared timing/event listeners through the control callback')
start();rpc();put('unlisten_error',4);call(6);assert call(41)==1 and meta()[15]==1 and meta()[21]==1;assert call(40)==1;put('unlisten_error',0);assert call(40)==7 and meta()[15]==0
cases.append('retryable event listener cleanup survives control erasure while all live authority and timing state withdraw immediately')
report=dict(passed=True,compiledARM=True,groups=len(cases),checks=cases,contextBytes=meta()[16],sourceSHA256=pins,armSHA256=base.sha(OUT/'harness.elf'),initialReplySHA256=__import__('hashlib').sha256(initial_reply).hexdigest(),actualEncryptedInitialSETUP=True,lastReplyByteCommitVerified=True,screenTimingEventsComposed=True,nativeTCPTested=False,physicalPhoneTested=False)
(OUT/'initial-reply.bin').write_bytes(initial_reply);(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
