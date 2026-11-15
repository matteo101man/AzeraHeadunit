"""Actual paired/encrypted RTSP audio SETUP, RECORD, UDP and teardown on ARM."""
from pathlib import Path
parent=Path(__file__).with_name('validate_session_setup.py');source=parent.read_text().split('\ncases=[]',1)[0]
source=source.replace("OUT=HERE/'build/session-setup-tests'","OUT=HERE/'build/audio-session-tests'")
source=source.replace("'session-setup.c','tests/session-setup-arm.c'","'session-setup.c','audio-stream.c','audio-offer.c','audio-ip6.c','audio-session.c','tests/audio-session-arm.c'")
exec(compile(source,str(parent),'exec'))
for p in [parent,HERE/'tests/session-setup-arm.c',*[HERE/n for n in ['audio-stream.h','audio-offer.h','audio-ip6.h','audio-session.h']]]:pins[str(p.relative_to(ROOT))]=base.sha(p)
def audio():call(63);return list(struct.unpack('<32I',base.u.mem_read(base.symbols['audio_meta'],128)))
def raw(name,n):return bytes(base.u.mem_read(base.symbols[name],n))
handshakes=[];messages=[];advances=[]
def start(enabled=True):
 global read,write,nonce,shared
 call(50);put('enabled',int(enabled));phone,client=base.setup();nonce=0
 m1=req('POST','/pair-verify',2,base.tlv([(6,b'\1'),(3,base.public(client))]));assert feed(m1)==(0,len(m1));m2=drain();body=m2.split(b'\r\n\r\n',1)[1];fields=base.untlv(body)
 shared=client.exchange(base.x25519.X25519PublicKey.from_public_bytes(fields[3]));derive=lambda salt,label:base.HKDF(base.hashes.SHA512(),32,salt,label).derive(shared)
 key=derive(b'Pair-Verify-Encrypt-Salt',b'Pair-Verify-Encrypt-Info');sub=base.untlv(base.ChaCha20Poly1305(key).decrypt(bytes(4)+b'PV-Msg02',fields[5],b''))
 assert sub[1]==b'AZERA-CIPHER';base.ed25519.Ed25519PrivateKey.from_private_bytes(bytes(range(1,33))).public_key().verify(sub[10],fields[3]+sub[1]+base.public(client))
 sig=phone.sign(base.public(client)+b'phone'+fields[3]);m3=req('POST','/pair-verify',3,base.tlv([(6,b'\3'),(5,base.ChaCha20Poly1305(key).encrypt(bytes(4)+b'PV-Msg03',base.tlv([(1,b'phone'),(10,sig)]),b''))]));assert feed(m3)==(0,len(m3));m4=drain();assert m4==base.expected(m3,200,b'\6\1\4','application/pairing+tlv8')
 handshakes.append(dict(request1=m1.hex(),response2=m2.hex(),request3=m3.hex(),response4=m4.hex(),clientPrivate=client.private_bytes(base.serialization.Encoding.Raw,base.serialization.PrivateFormat.Raw,base.serialization.NoEncryption()).hex(),phonePublic=base.public(phone).hex()))
 read=derive(b'Control-Salt',b'Control-Write-Encryption-Key');write=derive(b'Control-Salt',b'Control-Read-Encryption-Key')
def audio_offer(identifier=72,kind=100,fmt=0x10,**extra):return bp(dict(streams=[dict(type=kind,audioFormat=fmt,streamConnectionID=identifier,**extra)]))
def audio_reply(identifier=72,kind=100):return reply(dict(streams=[dict(type=kind,dataPort=45500,controlPort=45501,streamConnectionID=identifier)]))
def prepared(identifier=72,**extra):return stage(audio_offer(identifier,**extra),out=audio_reply(identifier,extra.get('kind',100)))
def begin_audio(recorded=False,identifier=72,**extra):
 start();rpc()
 if recorded:rpc(b'','RECORD',out=b'')
 p,t=prepared(identifier,**extra);assert advance(t,len(p))==0
def packet(identifier=72,counter=0,payload=None):
 if payload is None:payload=struct.pack('>320h',*[i-160 for i in range(320)])
 key=base.HKDF(base.hashes.SHA512(),32,b'DataStream-Salt'+str(identifier).encode(),b'DataStream-Output-Encryption-Key').derive(shared)
 h=struct.pack('>BBHII',0x80,100,counter,counter*320,0);return h+base.ChaCha20Poly1305(key).encrypt(bytes(4)+struct.pack('<Q',counter),payload,h[4:])+struct.pack('<Q',counter)
def receive(p):put('audio_input',p);put('audio_input_bytes',len(p));put('udp_queued',1);return call(40)
def output():assert call(61)==0;return bytes(base.u.mem_read(base.word('audio_view'),base.word('audio_bytes'))),base.word('audio_token')
def erased():assert call(64)==1

original_stage=stage;original_advance=advance
def stage(body=offer,method='SETUP',status=200,out=None):
 counter=nonce;result,t=original_stage(body,method,status,out)
 request=req(method,'rtsp://headunit/session',10+counter,body)
 messages.append(dict(handshake=len(handshakes)-1,counter=counter,request=record(read,request,counter).hex(),response=result.hex(),token=t,status=status))
 return result,t
def advance(t,n):
 before=audio();r=original_advance(t,n);advances.append(dict(handshake=len(handshakes)-1,token=t,bytes=n,result=r,before=before[:17],after=audio()[:17]));return r
def save_trace():
 p=OUT/'protocol-trace.json';p.write_text(json.dumps(dict(scope='Synthetic test credentials only; independent phone fixture, not a real iPhone pairing.',handshakes=handshakes,messages=messages,advances=advances),indent=2)+'\n');return base.sha(p)
cases=[]
start(False);rpc(audio_offer(),status=500)
call(50);put('enabled',1);base.setup();q=req('SETUP','/s',1,audio_offer());assert feed(q)==(0,len(q));assert drain()==base.expected(q,470)
start();rpc(audio_offer(),status=400,out=b'');assert audio()[7]==0 and audio()[18:20]==[0,0]
cases.append('disabled, unpaired and pre-initial audio requests cannot reserve IDs, derive keys or open sockets')
start();rpc();p,t=prepared(framesPerPacket=320,audioType='media');assert audio()[2:7]==[1,1,3,0,0] and audio()[7]==1
assert receive(packet())==0 and call(61)==1
assert advance(t,len(p)-1)==0 and audio()[5:7]==[0,0];assert advance(t,1)==0 and audio()[5:7]==[1,0]
assert receive(packet())==0 and call(61)==1
p,t=stage(b'','RECORD',out=b'');assert not call(60);assert advance(t,len(p)-1)==0 and audio()[6]==0;assert advance(t,1)==0 and call(60) and audio()[6]==1 and call(61)==1
assert receive(packet())==0 and output()[0]==struct.pack('>320h',*[i-160 for i in range(320)])
cases.append('only final encrypted SETUP/RECORD reply bytes commit ports/start; pre-RECORD datagrams flush without nonce consumption')
before=audio()[18:22];rpc(b'','RECORD',out=b'');assert audio()[18:22]==before and audio()[6]==1
assert call(62)==0;rpc(bp(dict(streams=[dict(type=100,streamConnectionID=72)])),'TEARDOWN',out=b'');assert audio()[3:7]==[0,0,0,0] and audio()[9]==1 and call(60)
rpc(audio_offer('72'),status=500,out=b'');assert audio()[7]==1
p,t=prepared('next');assert audio()[6]==0;assert advance(t,len(p))==0 and audio()[6]==1
cases.append('duplicate RECORD is idempotent; audio-only teardown retains session start and ID reservations; later audio starts at its SETUP commit')
begin_audio(True,identifier='a'*96,audioType='speechRecognition',dataPort=7001);assert audio()[22]==7001
assert receive(packet('a'*96))==0;held=output();rpc(bp(dict(streams=[dict(type=101)])),'TEARDOWN',status=400,out=b'');assert output()==held
rpc(bp(dict(streams=[dict(type=100,streamConnectionID='other')])),'TEARDOWN',status=400,out=b'');assert output()==held
rpc(bp(dict(streams=[dict(type=100,streamConnectionID='a'*96)])),'TEARDOWN',out=b'');erased()
cases.append('string response identity and optional phone microphone destination survive; wrong type/ID teardown cannot steal a live stream')
for identifier in [0,2**64-1,'72']:
 begin_audio(True,identifier=identifier);assert audio()[6]==1
cases.append('uint64 boundaries and numeric-looking string IDs produce exact independent Rust-equivalent encrypted plist replies')
start();rpc();rpc(screen,out=screen_reply);rpc(audio_offer(71),status=500,out=b'');assert audio()[7]==1 and audio()[10:12]==[1,1]
rpc(audio_offer(72),out=audio_reply());assert audio()[7]==2 and audio()[10:12]==[1,1]
rpc(bp(dict(streams=[dict(type=100)])),'TEARDOWN',out=b'');assert audio()[10:12]==[1,1]
rpc(bp(dict(streams=[dict(type=110)])),'TEARDOWN',out=b'');rpc(bp(dict(streams=[dict(type=110,streamConnectionID='72')])),status=500,out=b'');assert audio()[7]==2
cases.append('concurrent screen/audio share one ID ledger; cross-type reuse fails in both directions and selective teardown preserves the other stream')
for body in [audio_offer(fmt=0x400000),audio_offer(framesPerPacket=709),audio_offer(dataPort=65536),bp(dict(streams=[])),bp(dict(streams=[dict(type=100,audioFormat=0x10,streamConnectionID=1),dict(type=110,streamConnectionID=2)]))]:
 start();rpc();rpc(body,status=400,out=b'');assert audio()[7]==0 and audio()[18:20]==[0,0]
cases.append('unsupported codecs, transport-oversized frames, invalid ports and mixed/multiple offers reject before partial allocation or ID reservation')
start();rpc();put('fail_audio',1);rpc(audio_offer(),status=500,out=b'');assert audio()[7]==1 and audio()[18:20]==[0,0];erased()
put('fail_audio',0);rpc(audio_offer(),status=500,out=b'');rpc(audio_offer(73),out=audio_reply(73));assert audio()[7]==2
cases.append('second-port allocation failure rolls back the first socket and burns the reserved ID before any retry')
begin_audio(True);assert receive(packet())==0;put('audio_close_error',1);rpc(bp(dict(streams=[dict(type=100)])),'TEARDOWN',status=500,out=b'');assert audio()[13]==1 and audio()[4]==2;erased();assert call(40)==0
put('audio_close_error',0);assert call(40)==0 and audio()[13]==0 and audio()[4]==0
rpc(audio_offer(73),out=audio_reply(73));assert audio()[6]==1
cases.append('failed audio socket close retains cleanup while withdrawing keys immediately; stepping retires it before a fresh-ID stream')
begin_audio(True);put('audio_close_error',1);call(6);assert audio()[0:2]==[0,1] and audio()[4]==2;erased();assert call(40)==1
put('audio_close_error',0);assert call(40)==7 and audio()[0:2]==[0,0] and audio()[4]==0
cases.append('control stop erases all secrets while retryable audio cleanup stays owned outside the erased channel until the final socket closes')
begin_audio(False);p,t=stage(b'','RECORD',out=b'');put('audio_read_error',1);assert advance(t,len(p))==2;assert not call(60) and audio()[0:2]==[0,0];erased()
cases.append('failure while flushing pre-RECORD UDP at final reply commit rolls back started state and retires the complete composite session')
start();rpc();p,t=prepared();put('lease',2);before=meta()[11];assert advance(t,len(p))==2;assert meta()[11]==before and audio()[0:2]==[0,0];erased()
begin_audio(True);call(66);before=meta()[11];assert call(40)==3;assert meta()[11]==before+3;erased()
cases.append('lease replacement cannot close replacement sockets; loss of authenticated control withdraws audio and all original session channels')
start();rpc();stage(audio_offer(),out=audio_reply());put('now',11000);assert call(5)==5;erased();assert audio()[0:2]==[0,0]
begin_audio(False);put('now',11000);assert call(40)==2;erased();assert audio()[0:2]==[0,0]
cases.append('pending encrypted reply timeout and missing RECORD timeout retire every prepared child through the composite stop callback')
begin_audio(True);rpc(screen,out=screen_reply);rpc(bp(dict(streams=[])),'TEARDOWN',out=b'');assert audio()[3:7]==[0,0,0,0] and audio()[10:12]==[0,0] and call(60)
rpc(audio_offer(73),out=audio_reply(73));rpc(b'','TEARDOWN',out=b'');erased();assert not call(60) and audio()[9]==0
rpc(status=500);assert audio()[7]==3;call(6);assert audio()[0:2]==[0,0]
cases.append('empty stream teardown retires screen/audio but retains RECORD; full teardown retires timing/events/start and cannot restart the same secret')
report=dict(passed=True,protocolTraceSHA256=save_trace(),compiledARM=True,groups=len(cases),checks=cases,contextBytes=audio()[14],underlyingSessionBytes=meta()[16],sourceSHA256=pins,armSHA256=base.sha(OUT/'harness.elf'),actualPairVerify=True,actualEncryptedAudioSETUP=True,lastReplyByteCommitVerified=True,sharedScreenAudioLedger=True,UDPBoundaryMocked=True,nativeCETested=False,physicalPhoneTested=False,scope='Production pair-verify, control cipher, RTSP, composite initial/screen/audio router and audio packet crypto on ARM. Independent Python phone handshake/HKDF/AEAD and Rust plist/RTSP response oracles. UDP calls are fault-injected; no capability advertisement, physical phone, jitter/RTCP, microphone device or factory output grant.')
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
