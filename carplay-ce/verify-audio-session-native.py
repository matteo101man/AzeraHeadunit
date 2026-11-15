"""Independent audit of negotiated original-ROM PCM delivery and cleanup."""
from pathlib import Path
import ipaddress
HERE=Path(__file__).resolve().parent;clock=HERE/'verify-audio-clock.py';source=clock.read_text();source=source[:source.index("keys=(share/'audio-keys.bin')")]
source=source.replace('build/audio-clock-native-tests','build/audio-session-native-tests').replace('build/audio-clock-host','build/audio-dma-host');exec(compile(source,str(clock),'exec'))
helper=HERE/'verify-audio-session.py';exec(compile(helper.read_text().split('results=[]',1)[0],str(helper),'exec'))
assert proof['passed'] and proof['nativeSessionPlaybackTested'] and proof['nativeDriverProbePassed'] and proof['postDriverDMACapturePassed']
assert proof['RTSPAudioNegotiated'] and proof['syntheticPhone'] and proof['TCPBoundaryMocked'] and not proof['fixtureAudioKeysConsumedByGuest']
session_state=list(struct.unpack('<32I',(share/'audio-session-state.bin').read_bytes()));assert session_state==proof['nativeSessionState']
assert session_state[:17]==[0x53415a41,1,1,10,1,1,1,3,2,1,6,0,1,3,1,22,16] and not any(session_state[17:])
metadata=json.loads((share/'audio-session-vectors.json').read_text());assert metadata==proof['sessionVectors'] and metadata['streamIDs']==[800,801,802]
fixture_bytes=(share/'audio-session-control.bin').read_bytes();at=0;records=[]
while at<len(fixture_bytes):
 assert len(fixture_bytes)-at>=12;kind,qn,rn=struct.unpack_from('<3I',fixture_bytes,at);at+=12;assert 0<qn<=4096 and 0<rn<=4096 and qn+rn<=len(fixture_bytes)-at
 records.append((kind,fixture_bytes[at:at+qn],fixture_bytes[at+qn:at+qn+rn]));at+=qn+rn
assert [r[0] for r in records]==metadata['kinds']==[1,2,3,4,10,20,11,21,12,22]
actual=(share/'audio-session-replies.bin').read_bytes();assert actual==b''.join(r for _,_,r in records) and sha(share/'audio-session-replies.bin')==proof['sessionRepliesSHA256']
m1=tlv(rtsp(records[0][1])[1]);m2=tlv(rtsp(records[0][2])[1]);m3=tlv(rtsp(records[1][1])[1]);m4=tlv(rtsp(records[1][2])[1]);assert [m[6] for m in [m1,m2,m3,m4]]==[b'\1',b'\2',b'\3',b'\4']
client=x25519.X25519PrivateKey.from_private_bytes(bytes.fromhex(metadata['clientPrivate']));assert public(client)==m1[3] and m2[3].hex()==metadata['accessoryPublic']
shared=client.exchange(x25519.X25519PublicKey.from_public_bytes(m2[3]));key=hkdf(shared,b'Pair-Verify-Encrypt-Salt',b'Pair-Verify-Encrypt-Info');sub2=tlv(ChaCha20Poly1305(key).decrypt(bytes(4)+b'PV-Msg02',m2[5],b''));assert sub2[1]==b'AZERA-CIPHER'
ed25519.Ed25519PrivateKey.from_private_bytes(bytes(range(1,33))).public_key().verify(sub2[10],m2[3]+sub2[1]+m1[3])
sub3=tlv(ChaCha20Poly1305(key).decrypt(bytes(4)+b'PV-Msg03',m3[5],b''));assert sub3[1]==b'phone';phone=(share/'audio-session-phone.bin').read_bytes();assert phone.hex()==metadata['phonePublic'];ed25519.Ed25519PublicKey.from_public_bytes(phone).verify(sub3[10],m1[3]+sub3[1]+m2[3])
read=hkdf(shared,b'Control-Salt',b'Control-Write-Encryption-Key');write=hkdf(shared,b'Control-Salt',b'Control-Read-Encryption-Key');audio_ids=[]
for counter,(kind,q,r) in enumerate(records[2:]):
 method,body=rtsp(opened(read,q,counter));status,response=rtsp(opened(write,r,counter));assert status==b'RTSP/1.0 200 OK'
 if kind==3:
  assert method.startswith(b'SETUP ') and plistlib.loads(body)==dict(timingPort=0,timingProtocol='NTP') and plistlib.loads(response)==dict(timingPort=45401,eventPort=45405,enabledFeatures=[])
 elif kind==4:assert method.startswith(b'RECORD ') and not body and not response
 elif kind in [10,11,12]:
  i=kind-10;offer=plistlib.loads(body);identifier=800+i;assert offer==dict(streams=[dict(type=100,audioFormat=[0x10,0x800,0x8000][i],streamConnectionID=identifier,framesPerPacket=[320,352,352][i],audioType='media')])
  assert method.startswith(b'SETUP ') and plistlib.loads(response)==dict(streams=[dict(type=100,dataPort=45403,controlPort=45404,streamConnectionID=identifier)]);audio_ids.append(identifier)
 else:
  assert method.startswith(b'TEARDOWN ') and not response
  if kind==22:assert not body
  else:assert plistlib.loads(body)==dict(streams=[dict(type=100,streamConnectionID=800+kind-20)])
assert audio_ids==[800,801,802]
keys=b''.join(hkdf(shared,b'DataStream-Salt'+str(i).encode(),label) for i in audio_ids for label in [b'DataStream-Output-Encryption-Key',b'DataStream-Input-Encryption-Key'])
assert keys.hex()==metadata['audioKeys'] and keys==(share/'audio-keys.bin').read_bytes() and len({keys[i*64:i*64+32] for i in range(3)})==3
def checksum(data):
 if len(data)&1:data+=b'\0'
 v=sum(struct.unpack('!'+str(len(data)//2)+'H',data))
 while v>>16:v=(v&65535)+(v>>16)
 return (~v)&65535
sample_count=0;packet_hashes=[]
for index,size in enumerate([640,1408,1408]):
 data=(share/f'audio-packets-{index}.bin').read_bytes();length=size+98;assert len(data)==12*length
 for ordinal in range(12):
  frame=data[ordinal*length:(ordinal+1)*length];assert frame[:14]==bytes.fromhex('02a0b0c0d0e002123456789a86dd') and struct.unpack('!IHBB',frame[14:22])==(6<<28,size+44,17,64)
  assert frame[22:38]==ipaddress.IPv6Address('fe80::1').packed and frame[38:54]==ipaddress.IPv6Address('fe80::a0:b0ff:fec0:d0e0').packed
  udp=frame[54:];assert struct.unpack('!HHH',udp[:6])==(7001,45403,len(udp)) and checksum(frame[22:54]+struct.pack('!I3xB',len(udp),17)+udp)==0
  p=udp[8:];assert struct.unpack('>BBHII',p[:12])==(0x80,100,ordinal,ordinal*(320 if index==0 else 352),0) and int.from_bytes(p[-8:],'little')==ordinal
  pcm=ChaCha20Poly1305(keys[index*64:index*64+32]).decrypt(bytes(4)+p[-8:],p[12:-8],p[4:12]);assert list(struct.unpack('>'+'h'*(size//2),pcm))==[((j+ordinal*7)%129)-64 for j in range(size//2)];sample_count+=size//2
 packet_hashes.append(sha(share/f'audio-packets-{index}.bin'))
sys.path.insert(0,str(HERE/'tests'));from audio_dma_capture import verify
capture=verify(share/'audio-dma-capture.bin');capture_path=BUILD/'capture-validation.json';assert capture['passed'] and capture==json.loads(capture_path.read_text()) and sha(capture_path)==proof['captureProofSHA256'] and capture['captureSHA256']==proof['captureSHA256']
support=checked(HERE/'build/audio-session-native-support/build.json');assert support['TCPBoundaryMocked'] and not support['originalIPv6SourceModified'] and len(support['TCPExportDefines'])==8
assert sha(Path(support['archive']))==support['archiveSHA256'] and sha(Path(support['networkWrapper']))==support['networkWrapperSHA256']
collector=(fixture/'exe/collector.c').read_text();entry=collector[collector.index('void CollectorEntry(void)'):]
assert 'audio-keys.bin' not in entry and 'session_start()' in entry and 'session_exchange(20+round)' in entry
assert 'cp_ip6_input(wire,n+98)||cp_audio_session_step(&audio_session,GetTickCount())||cp_audio_ip6_output(&network_audio,71,' in entry
assert 'cp_audio_receive(' not in entry and 'network_begin(round+1,rates[round],channels[round])' in entry
assert 'rates[3]={16000,44100,48000}' in entry and 'GetTickCount()-at>=250' in entry and 'now-b->at)>=500' in collector and 'now-c->warm_at)>=1500' in collector
assert 'cp_channel_advance(&channel,71,token,n-1,GetTickCount())||!session_gate(kind)' in collector and 'cp_channel_advance(&channel,71,token,1,GetTickCount())' in collector
report=dict(passed=True,producerSHA256=sha(Path(__file__)),nativeProofSHA256=sha(BUILD/'native-validation.json'),originalROMUnchanged=True,otherHostsUnchanged=True,realLwIP=True,actualPairVerify=True,nativeSessionExchanges=10,encryptedSessionExchanges=8,plaintextPairExchanges=2,partialReplyGatesVerified=6,negotiatedAudioStreamIDs=audio_ids,guestReadsFixtureAudioKeys=False,encryptedEthernetPacketsVerified=36,signedSamplesVerified=sample_count,nativeDriverCompletions=state[6],dmaReads=capture['dmaReads'],nativeRenders=capture['nativeRenders'],postDriverMemoryHandoffVerified=True,normalDrainRounds=state[7],inFlightBuffersRevoked=state[8],nativeHandlesRetired=True,UDPPortsReleased=True,productionDeadlinesChanged=False,TCPBoundaryMocked=True,physicalPhoneTested=False,physicalCarTested=False,audioFullFeatureComplete=False,packetSHA256=packet_hashes,scope='One original-ROM run composes actual production pairing/encrypted RTSP session/key reservation, real UDP, native CE playback and original-renderer/DMA comparison. Independent synthetic phone and file/TCP control delivery plus explicit output grant are fixture boundaries. No physical CarPlay, MFi, microphone capture, jitter/RTCP, factory routing or installed application acceptance.')
(BUILD/'checkpoint.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
