"""Actual encrypted RTSP dispatch and screen setup lifecycle on ARM."""
from pathlib import Path
import contextlib,importlib.util,io,json,plistlib,struct,subprocess
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;OUT=HERE/'build/screen-setup-tests';OUT.mkdir(parents=True,exist_ok=True)
spec=importlib.util.spec_from_file_location('control',HERE/'tests/validate_control_channel.py');base=importlib.util.module_from_spec(spec)
with contextlib.redirect_stdout(io.StringIO()):spec.loader.exec_module(base)
sources=[p for p in base.sources if p.name!='control-channel-arm.c']+[HERE/n for n in ['bplist-view.c','screen-offer.c','screen-stream.c','screen-stream-ip6.c','screen-setup.c','tests/screen-setup-arm.c']];pins=dict(base.pins)
for p in [*sources,*[HERE/n for n in ['bplist-view.h','screen-offer.h','screen-stream.h','screen-stream-ip6.h','screen-setup.h','ip6.h','tests/control-channel-arm.c']],Path(__file__)]:pins[str(p.relative_to(ROOT))]=base.sha(p)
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
def mm():call(44);return list(struct.unpack('<24I',base.u.mem_read(base.symbols['media_meta'],96)))
def offer(i=71):return plistlib.dumps(dict(streams=[dict(type=110,streamConnectionID=i)]),fmt=plistlib.FMT_BINARY,sort_keys=False)
response_tree=dict(streams=[dict(type=110,dataPort=45400)]);r=subprocess.run([str(base.oracles['bplist'])],input=(base.tree(response_tree).hex()+'\n').encode(),capture_output=True);assert r.returncode==0;response_body=bytes.fromhex(r.stdout.decode().strip());assert plistlib.loads(response_body)==response_tree
def start(enabled=True):
 global read,write,shared,rx_nonce,tx_nonce
 call(50);put('enabled',int(enabled));phone,client=base.setup();q=req('SETUP','rtsp://headunit/session',1,offer());assert feed(q)[0]==0 and drain()==base.expected(q,470) and mm()[11]==0
 q=req('POST','/pair-verify',2,base.tlv([(6,b'\1'),(3,base.public(client))]));assert feed(q)[0]==0;m2=drain();fields=base.untlv(m2.split(b'\r\n\r\n',1)[1]);shared=client.exchange(base.x25519.X25519PublicKey.from_public_bytes(fields[3]));hkdf=lambda salt,info:base.HKDF(base.hashes.SHA512(),32,salt,info).derive(shared);key=hkdf(b'Pair-Verify-Encrypt-Salt',b'Pair-Verify-Encrypt-Info');sub=base.untlv(base.ChaCha20Poly1305(key).decrypt(bytes(4)+b'PV-Msg02',fields[5],b''));base.ed25519.Ed25519PrivateKey.from_private_bytes(bytes(range(1,33))).public_key().verify(sub[10],fields[3]+sub[1]+base.public(client))
 sig=phone.sign(base.public(client)+b'phone'+fields[3]);q=req('POST','/pair-verify',3,base.tlv([(6,b'\3'),(5,base.ChaCha20Poly1305(key).encrypt(bytes(4)+b'PV-Msg03',base.tlv([(1,b'phone'),(10,sig)]),b''))]));assert feed(q)[0]==0;assert drain()==base.expected(q,200,b'\6\1\4','application/pairing+tlv8');read=hkdf(b'Control-Salt',b'Control-Write-Encryption-Key');write=hkdf(b'Control-Salt',b'Control-Read-Encryption-Key');rx_nonce=tx_nonce=0
def stage(body=None,method='SETUP',status=200):
 global rx_nonce,tx_nonce
 body=offer() if body is None else body;q=req(method,'rtsp://headunit/session',10+rx_nonce,body);wire=record(read,q,rx_nonce);rx_nonce+=1;assert feed(wire)==(0,len(wire));want=record(write,base.expected(q,status,response_body if status==200 and method=='SETUP' else b'','application/x-apple-binary-plist' if status==200 and method=='SETUP' else None),tx_nonce);tx_nonce+=1;actual,t=view();assert actual==want;return actual,t
def rpc(body=None,method='SETUP',status=200):actual,t=stage(body,method,status);assert advance(t,len(actual))==0;return actual
def picture(data=b'authenticated picture',identifier=71):
 key=base.HKDF(base.hashes.SHA512(),32,b'DataStream-Salt'+str(identifier).encode(),b'DataStream-Output-Encryption-Key').derive(shared);h=bytearray(128);struct.pack_into('<I',h,0,len(data)+16);return bytes(h)+base.ChaCha20Poly1305(key).encrypt(bytes(12),data,bytes(h))
def media_poll():
 for _ in range(10000):
  r=call(40)
  if r!=1:return r
 raise AssertionError(('Media stalled',mm()))
cases=[]
start(False);rpc(status=500);assert mm()[11]==0 and mm()[8]==0
cases.append('default-disabled media keeps legacy encrypted SETUP rejection and allocates no listener or stream ID')
start();wire,t=stage();assert mm()[0:5]==[1,1,1,0,0];put('tcp_state',2);put('tcp_input',picture());put('tcp_bytes',len(picture()));assert call(40)==1 and call(41)==1 and mm()[9]==0
assert advance(t,len(wire)-1)==0 and mm()[3]==0 and call(40)==1 and mm()[9]==0;assert advance(t,1)==0 and mm()[3]==1
assert media_poll()==0;assert call(41)==0;p=bytes(base.u.mem_read(base.word('view'),base.word('view_bytes')));token=base.word('view_token');assert p==b'authenticated picture' and mm()[1:5]==[0,1,1,1] and mm()[13]==0
put('media_token',token+1);assert call(42)==3;put('media_token',token);assert call(42)==0;put('tcp_state',3);assert media_poll()==7 and call(45)==1
cases.append('real encrypted setup reply and last-tag-byte commit gate screen reads; accepted peer receives the paired key and listener is removed before one-use frame delivery')
rpc(status=500);assert mm()[8]==1 and mm()[1:5]==[0,0,0,0];rpc(offer(72));assert mm()[8]==2 and mm()[3]==1
rpc(plistlib.dumps(dict(streams=[dict(type=110)]),fmt=plistlib.FMT_BINARY),'TEARDOWN');assert call(45)==1 and mm()[8]==2
rpc(offer(72),status=500)
cases.append('clean screen EOF and explicit stream teardown preserve ID reservations; replay cannot restart a key while fresh ID setup succeeds')
start();rpc();rpc(b'not plist','TEARDOWN',400);assert mm()[1:4]==[1,1,1];rpc(b'','TEARDOWN');assert call(45)==1
cases.append('malformed teardown leaves the active stream intact; valid session teardown retires its resources')
start();rpc();put('tcp_state',2);put('bad_peer',1);assert call(40)==4 and call(45)==1 and mm()[9]==0
cases.append('screen connection from a different IPv6 peer is rejected before any frame read')
start();wire,t=stage();before=mm()[10:13];put('lease',2);put('tcp_state',2);assert advance(t,len(wire))==2 and mm()[10:13]==before and base.meta()[0]==0
cases.append('stale network generation cannot commit setup or unlisten/abort the replacement generation')
start();stage();put('now',11000);assert call(5)==5 and call(45)==1 and mm()[0]==0
cases.append('an unsent setup response times out and withdraws the listener and key through the control stop callback')
start();rpc();put('unlisten_error',4);call(6);assert mm()[0:3]==[0,1,1] and mm()[5]==1 and call(40)==1;put('unlisten_error',0);assert call(40)==7 and call(45)==1
cases.append('failed listener cleanup retains authority for retry after control retirement without retaining a control pointer or live key')
start();put('listen_error',4);rpc(status=500);assert mm()[8]==1 and mm()[1]==0;put('listen_error',0);rpc(status=500);rpc(offer(72));assert mm()[8]==2
cases.append('listener allocation failure burns its ID, exports no success and allows a new ID after recovery')
start();rpc(b'bplist00',status=400);assert mm()[8]==mm()[11]==0;assert call(46)==2
rpc();call(6);assert call(45)==1 and base.call(8)==1
cases.append('invalid setup has no resource side effects, backend binding is one-time, and control stop erases callbacks and media secrets')
report=dict(passed=True,compiledARM=True,groups=len(cases),checks=cases,contextBytes=mm()[15],controlContextBytes=base.context_bytes,sourceSHA256=pins,armSHA256=base.sha(OUT/'harness.elf'),referenceReplySHA256=__import__('hashlib').sha256(response_body).hexdigest(),actualEncryptedRTSPSetupTested=True,fullSetupReplyCommitVerified=True,peerAddressBound=True,nativeTCPTested=False,hardwareDecoderTested=False,physicalPhoneTested=False)
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
