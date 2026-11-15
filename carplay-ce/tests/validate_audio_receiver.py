"""Authenticated audio admission and nonblocking native-wave coordination on ARM."""
from pathlib import Path
parent=Path(__file__).with_name('validate_audio_session.py');text=parent.read_text().split('\ncases=[]',1)[0]
bootstrap=Path(__file__).with_name('validate_session_setup.py').read_text().split('\ncases=[]',1)[0]
bootstrap=bootstrap.replace("OUT=HERE/'build/session-setup-tests'","OUT=HERE/'build/audio-receiver-tests'")
bootstrap=bootstrap.replace("'session-setup.c','tests/session-setup-arm.c'","'session-setup.c','audio-stream.c','audio-offer.c','audio-ip6.c','audio-session.c','audio-playback.c','audio-jitter.c','audio-receiver.c','control-channel-ip6.c','tests/audio-receiver-arm.c'")
anchor="exec(compile(source,str(parent),'exec'))";assert text.count(anchor)==1;text=text.replace(anchor,"exec(compile(bootstrap,str(parent),'exec'))");exec(compile(text,str(parent),'exec'))
for p in [parent,HERE/'tests/audio-session-arm.c',*[HERE/n for n in ['audio-receiver.h','audio-playback.h','control-channel-ip6.h']]]:pins[str(p.relative_to(ROOT))]=base.sha(p)
def receiver():call(75);return list(struct.unpack('<32I',raw('receiver_meta',128)))
def counts():return list(struct.unpack('<6I',raw('wave_counts',24)))
def tcp(body,method='SETUP',answer=None,status=200):
 global nonce
 q=req(method,'rtsp://headunit/session',10+nonce,body);wire=record(read,q,nonce);expected=record(write,base.expected(q,status,answer or b'','application/x-apple-binary-plist' if answer else None),nonce);nonce+=1
 at=base.word('tcp_in_bytes');base.u.mem_write(base.symbols['tcp_input']+at,wire);put('tcp_in_bytes',at+len(wire));return expected
def pump(n=8):
 for _ in range(n):
  assert call(40) in [0,1,7];assert call(70) in [0,1,7]
def ready_stream():
 start();rpc();rpc(b'','RECORD',out=b'');expected=tcp(audio_offer(framesPerPacket=320),answer=audio_reply());pump();assert receiver()[2] and not base.word('tcp_out_bytes');call(72);pump();assert raw('tcp_output',base.word('tcp_out_bytes'))==expected and audio()[5:7]==[1,1];return expected
cases=[]
start();rpc();rpc(b'','RECORD',out=b'');put('output_lease',0);expected=tcp(audio_offer(),status=500);pump();assert counts()[0]==0 and audio()[7]==0 and raw('tcp_output',base.word('tcp_out_bytes'))==expected
cases.append('pairing and RECORD alone never open waveOut; an independent absent output grant rejects audio without keys or ports')
start();rpc();rpc(b'','RECORD',out=b'');expected=tcp(audio_offer(framesPerPacket=320),answer=audio_reply());pump();assert receiver()[3:6]==[1,2,0] and counts()[:3]==[1,4,4] and audio()[5:7]==[0,0] and base.word('tcp_out_bytes')==0
before=base.word('tcp_in_at');pump(20);assert base.word('tcp_out_bytes')==0 and base.word('tcp_in_at')==before and receiver()[3:6]==[1,2,0]
call(72);assert call(40) in [0,1] and receiver()[4:6]==[0,1];put('tcp_budget',len(expected)-1);assert call(70)==1;assert raw('tcp_output',base.word('tcp_out_bytes'))==expected[:-1] and audio()[5:7]==[0,0]
put('tcp_budget',1);assert call(70)==1;assert raw('tcp_output',base.word('tcp_out_bytes'))==expected and audio()[5:7]==[1,1] and receiver()[2]==0
cases.append('four real-owner silent warm buffers gate every TCP byte without blocking; the last encrypted reply byte alone commits warmed UDP audio')
payload=struct.pack('>320h',*[i-160 for i in range(320)]);assert receive(packet(payload=payload))==0;assert receiver()[6]==1 and call(61)==1
pcm=struct.pack('<320h',*[i-160 for i in range(320)]);assert bytes(base.u.mem_read(receiver()[16],640))==pcm
assert raw('receiver',receiver()[11])[-1416:]==bytes(1416)
cases.append('production receive/decrypt/endian conversion submits copied signed PCM to the wave owner and consumes its plaintext token once')
for counter in [1,2,3]:assert receive(packet(counter=counter,payload=payload))==0
assert receiver()[12:16]==[3,3,3,3] and receiver()[6]==4
assert receive(packet(counter=4,payload=payload))==0 and receiver()[6]==4 and call(61)==0
put('now',1249);assert call(40)==0 and receiver()[6]==4;put('now',1250);assert call(40)==0 and receiver()[20]>=1 and call(61)==1
call(72);assert call(40)==0;assert receive(packet(counter=5,payload=payload))==0 and receiver()[6]==5
cases.append('full driver queues retain fresh PCM under backpressure; 250ms expiry discards stale plaintext without nonce reuse or weakening callback deadlines')
ready_stream();assert receive(packet())==0;call(73);assert call(40)==0;assert receiver()[3]==0 and audio()[3:7]==[0,0,0,0] and call(60) and receiver()[0]==1
put('output_lease',14);put('tcp_budget',32768);expected=tcp(audio_offer(73),answer=audio_reply(73));pump();assert receiver()[4]==2;call(72);pump();assert raw('tcp_output',base.word('tcp_out_bytes')).endswith(expected) and audio()[6]==1
cases.append('resource revocation retires output and stream keys while the screen session stays recorded; a new grant and fresh stream ID can reopen')
start();rpc();rpc(b'','RECORD',out=b'');tcp(audio_offer(),answer=audio_reply());pump();put('now',2500);assert call(40)==2 and not receiver()[0] and not audio()[0];assert call(70)==1 and base.word('tcp_out_bytes')==0;call(6)
cases.append('warmup timeout withdraws all media and makes the send gate refuse the pending 200; the control owner remains explicitly stoppable')
start();rpc();rpc(b'','RECORD',out=b'');tcp(audio_offer(),answer=audio_reply());pump();call(73);assert call(40)==2 and not receiver()[0] and base.word('tcp_out_bytes')==0;call(6)
cases.append('revocation during a held setup is terminal rather than sending a success for an unready device')
for fail in [1,2,3]:
 start();rpc();rpc(b'','RECORD',out=b'');put('wave_fail',fail);expected=tcp(audio_offer(),status=500);pump();assert raw('tcp_output',base.word('tcp_out_bytes'))==expected and not receiver()[3] and audio()[7]==0
cases.append('native open/prepare/write failures reject setup before key reservation and retire any acquired wave handle')
ready_stream();put('wave_fail',6);expected=tcp(bp(dict(streams=[dict(type=100)])),'TEARDOWN',status=500);pump();assert receiver()[3]==1 and receiver()[9:11]==[1,9] and audio()[3]==0
put('wave_fail',0);pump();assert receiver()[3]==0 and counts()[5]>=2
cases.append('failed native close keeps header/handle ownership for later cleanup while stopping UDP and leaving the base session alive')
ready_stream();put('wave_fail',5);call(6);assert receiver()[0:2]==[0,1] and receiver()[3]==1;put('wave_fail',0);assert call(40)==7 and receiver()[0:2]==[0,0] and receiver()[3]==0
cases.append('control stop retains failed wave reset cleanup outside the erased channel until the driver actually retires')
start();rpc();rpc(b'','RECORD',out=b'');tcp(audio_offer(),answer=audio_reply());pump();assert call(76)==2 and receiver()[0]==0 and audio()[0]==0
cases.append('accidental ungated output cannot commit an unready audio cookie; the callback fails closed and retires the session')
ready_stream();expected=tcp(bp(dict(streams=[dict(type=100)])),'TEARDOWN');pump();assert not receiver()[3] and audio()[3]==0 and call(60)
rpc(b'','TEARDOWN',out=b'');call(6);assert receiver()[0:2]==[0,0]
cases.append('normal stream and full teardown retire playback and preserve or withdraw RECORD according to the existing session contract')
put('jitter_ms',40);ready_stream()
paced_payloads=[struct.pack('>320h',*[i-160+1000*k for i in range(320)]) for k in range(3)]
assert receive(packet(counter=0,payload=paced_payloads[0]))==0 and receiver()[6]==0
put('now',1020);assert receive(packet(counter=2,payload=paced_payloads[2]))==0 and receive(packet(counter=1,payload=paced_payloads[1]))==0 and receiver()[6]==0
put('now',1039);assert call(40)==0 and receiver()[6]==0
for at,count in [(1040,1),(1060,2),(1080,3)]:
 put('now',at);assert call(40)==0 and receiver()[6]==count
 assert bytes(base.u.mem_read(receiver()[16+count-1],640))==struct.pack('<320h',*[i-160+1000*(count-1) for i in range(320)])
call(73);assert call(40)==0 and receiver()[3]==0 and audio()[3]==0;assert raw('test_jitter',base.word('jitter_bytes'))==bytes(base.word('jitter_bytes'))
call(6);put('jitter_ms',0)
cases.append('optional jitter ring is integrated with authenticated RTSP/UDP and native wave ownership: reordered RTP packets play at 40/60/80 ms, with queue erasure on resource revocation')
report=dict(passed=True,compiledARM=True,groups=len(cases),checks=cases,sourceSHA256=pins,armSHA256=base.sha(OUT/'harness.elf'),contextBytes=receiver()[11],nonblockingReplyGate=True,jitterIntegrated=True,actualPairedEncryptedRTSP=True,nativeWaveBoundaryMocked=True,TCPBoundaryMocked=True,UDPBoundaryMocked=True,nativeCETested=False,physicalPhoneTested=False,scope='Production paired audio receiver, gated TCP owner, UDP owner, optional PCM jitter ring and copied wave playback execute together on ARM with explicit TCP/UDP/driver fault boundaries. No physical factory route, microphone or CarPlay proof.')
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
