"""Verify paired initial SETUP, timing, event AEAD and recovered video together."""
from pathlib import Path
import hashlib,json,plistlib,struct,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parent;sys.path.insert(0,str(HERE/'tests'))
from screen_native_vectors import verify_decoded
from cryptography.hazmat.primitives import hashes,serialization
from cryptography.hazmat.primitives.asymmetric import ed25519,x25519
from cryptography.hazmat.primitives.kdf.hkdf import HKDF
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest();public=lambda k:k.public_key().public_bytes(serialization.Encoding.Raw,serialization.PublicFormat.Raw)
arms={}
for name,size in [('session-setup',203744),('event-ip6',151976),('timing-ip6',1736),('screen-setup',49840)]:
 p=HERE/'build'/f'{name}-tests/validation.json';j=json.loads(p.read_text());assert j['passed'] and j['compiledARM'] and j['groups']==10 and j['contextBytes']==size
 for n,h in j['sourceSHA256'].items():assert sha(ROOT/n)==h,n
 assert sha(p.parent/'harness.elf')==j['armSHA256'];arms[name]=sha(p)
path=HERE/'build/session-setup-native-tests/native-validation.json';proof=json.loads(path.read_text());assert proof['passed'] and proof['stableBytesVerified'] and not proof['postDispatchExceptions'] and proof['originalROMImportsVerified']
for n,h in proof['sourceSHA256'].items():assert sha(ROOT/n)==h,n
share=Path(proof['run'])/'share';v=list(struct.unpack('<32I',(share/'session-setup-info.bin').read_bytes()));assert v==proof['results']
assert v[:10]==[0x49535a41,1,1,1,1,1,1,1,6,1] and v[10:19]==[2,1,1,1,1,1,1,1,1] and v[19:25]==[97756,96586,1,1,0,203744] and all(v[i]>0 for i in [25,26,27]) and not any(v[28:])
linux=json.loads((share/'linux-screen-result.json').read_text());assert linux==proof['linux'] and linux['error'] is None and not linux['clientErrors'] and linux['threadClosed']
assert linux['connections']==linux['closed']==3 and linux['RTSPRequests']==8 and linux['encryptedRequests']==6 and linux['statuses']==[200,200,400,200,500,200,200,200] and linux['screenBytes']==97756 and linux['screenEOF'] and linux['eventReplies']==2 and linux['eventEOF'] and linux['timingReplies']>=3 and [i['ifname'] for i in linux['interfacesAfterStop']]==['lo']
def rtsp(p):
 head,body=p.split(b'\r\n\r\n',1);lines=head.split(b'\r\n');fields={k.lower():v.strip() for k,v in (line.split(b':',1) for line in lines[1:])};assert int(fields.get(b'content-length',b'0'))==len(body);return lines[0],fields,body
def tlv(p):
 d={};at=0
 while at<len(p):k,n=p[at:at+2];at+=2;assert n<=len(p)-at;d.setdefault(k,bytearray()).extend(p[at:at+n]);at+=n
 return {k:bytes(v) for k,v in d.items()}
wire=(share/'setup-response-1.wire').read_bytes();assert wire==(share/'setup-response-1.expected').read_bytes();m2=tlv(rtsp(wire)[2]);client=x25519.X25519PrivateKey.from_private_bytes(bytes(range(101,133)));shared=client.exchange(x25519.X25519PublicKey.from_public_bytes(m2[3]));derive=lambda salt,info:HKDF(hashes.SHA512(),32,salt,info).derive(shared);pair=derive(b'Pair-Verify-Encrypt-Salt',b'Pair-Verify-Encrypt-Info');sub=tlv(ChaCha20Poly1305(pair).decrypt(bytes(4)+b'PV-Msg02',m2[5],b''));assert sub[1]==b'AZERA-CIPHER';ed25519.Ed25519PrivateKey.from_private_bytes(bytes(range(1,33))).public_key().verify(sub[10],m2[3]+sub[1]+public(client))
m3=tlv(rtsp((share/'setup-request-2.bin').read_bytes())[2]);sub=tlv(ChaCha20Poly1305(pair).decrypt(bytes(4)+b'PV-Msg03',m3[5],b''));assert sub[1]==b'phone';ed25519.Ed25519PublicKey.from_public_bytes((share/'controller.pub').read_bytes()).verify(sub[10],public(client)+sub[1]+m2[3])
wire=(share/'setup-response-2.wire').read_bytes();assert wire==(share/'setup-response-2.expected').read_bytes() and rtsp(wire)[2]==b'\6\1\4'
control_read=derive(b'Control-Salt',b'Control-Read-Encryption-Key');event_read=derive(b'Events-Salt',b'Events-Read-Encryption-Key');event_write=derive(b'Events-Salt',b'Events-Write-Encryption-Key');assert len({control_read,event_read,event_write})==3
def decrypt(key,wire,nonce):
 n=int.from_bytes(wire[:2],'little');assert len(wire)==n+18;return ChaCha20Poly1305(key).decrypt(bytes(4)+struct.pack('<Q',nonce),wire[2:],wire[:2])
for seq in range(3,9):
 plain=decrypt(control_read,(share/f'setup-response-{seq}.wire').read_bytes(),seq-3);assert plain==(share/f'setup-response-{seq}.expected').read_bytes();line,fields,body=rtsp(plain);assert int(line.split()[1])==linux['statuses'][seq-1] and fields[b'cseq']==str(seq).encode()
 if seq==4:assert body==(share/'initial-reply.expected').read_bytes() and plistlib.loads(body)==dict(timingPort=45401,eventPort=45403,enabledFeatures=[])
 elif seq==6:assert body==(share/'setup-reply.expected').read_bytes() and plistlib.loads(body)==dict(streams=[dict(type=110,dataPort=45400)])
 else:assert not body
assert sha(share/'initial-reply.expected')==json.loads((HERE/'build/session-setup-tests/validation.json').read_text())['initialReplySHA256']
assert plistlib.loads(rtsp((share/'setup-request-4.bin').read_bytes())[2])==dict(timingPort=45402,timingProtocol='NTP')
assert plistlib.loads(rtsp((share/'setup-request-7.bin').read_bytes())[2])==dict(streams=[dict(type=110)]) and not rtsp((share/'setup-request-8.bin').read_bytes())[2]
input_wire=(share/'event-input-wire.bin').read_bytes();at=0
for i in [1,2]:
 n=int.from_bytes(input_wire[at:at+2],'little');p=decrypt(event_read,input_wire[at:at+n+18],i-1);at+=n+18;assert p==(share/f'event-request-{i}.bin').read_bytes()==(share/f'event-{i}.bin').read_bytes();assert plistlib.loads(rtsp(p)[2])==dict(type='labEvent',value=i)
 p=decrypt(event_write,(share/f'event-response-{i}.wire').read_bytes(),i-1);assert p==(share/f'event-response-{i}.expected').read_bytes();line,fields,body=rtsp(p);assert line==b'RTSP/1.0 200 OK' and fields[b'cseq']==str(i).encode() and not body
assert at==len(input_wire);assert decrypt(event_read,(share/'event-held-wire.bin').read_bytes(),2)==(share/'event-request-3.bin').read_bytes();assert not (share/'event-3.bin').exists() and len((share/'session-event-held.bin').read_bytes())==4
for sample in linux['timing']:
 request=bytes.fromhex(sample['request']);response=bytes.fromhex(sample['response']);assert len(request)==len(response)==32 and request[:8]==bytes.fromhex('80d2000700000000') and response[:8]==bytes.fromhex('80d3000700000000');origin=int.from_bytes(request[24:32],'big');a,b,c=struct.unpack('>3Q',response[8:]);assert a==origin and b==c==origin+5*(1<<32)+(1<<32)//50
key=derive(b'DataStream-Salt71',b'DataStream-Output-Encryption-Key');wire=(share/'screen-live-wire.bin').read_bytes();at=counter=config=unknown=0
while at<len(wire):
 header=wire[at:at+128];assert len(header)==128;n=int.from_bytes(header[:4],'little');body=wire[at+128:at+128+n];assert len(body)==n;at+=128+n
 if header[4]==0:
  p=ChaCha20Poly1305(key).decrypt(bytes(4)+struct.pack('<Q',counter),body,header);counter+=1;assert p==(share/f'frame-{counter}.bin').read_bytes()==(share/f'frame-{counter}.expected').read_bytes()
 elif header[4]==1:assert body[4:8]==b'avcC' and body[8:]==(share/'config.bin').read_bytes()==(share/'config.expected').read_bytes();config+=1
 else:assert header[4]==9 and body==b'lab';unknown+=1
assert counter==6 and config==unknown==1 and at==len(wire)==97756;assert verify_decoded(share,proof['vectors'])
boot=proof['boot'];assert boot['stoppedOnPrivateCompletion'] and not boot['fatalReported'] and boot['privateROMImage'] is None and boot['romSha256']==boot['originalROMSha256']==sha(ROOT/'analysis/firmware/original-os.nb0')=='3e71b7a72255a7688926314886c76b232c0c39ebaf514cd7c09866d6f996497c'
for k in ['actualPairedInitialSessionSetup','nativeTimingEventsScreenTogether','heldEventRetiredBySessionTeardown','screenOnlyTeardownRetainsSession','hostDecodedPixelsMatched']:assert proof[k]
for k in ['USBTransportInThisProof','eventApplicationDispatchImplemented','hardwareDecoderTested','nativeCarPlaySessionEstablished','physicalPhoneTested']:assert not proof[k]
upstream_path=HERE/'tests/reference/session-source.json';upstream=json.loads(upstream_path.read_text())
for n,j in upstream['files'].items():assert sha(upstream_path.parent/n)==j['sha256'],n
report=dict(passed=True,producerSHA256=sha(Path(__file__)),nativeProofSHA256=sha(path),ARMProofSHA256=arms,upstreamManifestSHA256=sha(upstream_path),sessionContextBytes=203744,eventContextBytes=151976,actualPairingSignaturesVerified=True,initialSETUPReplyVerified=True,lastReplyByteCommitARMVerified=True,independentControlAndEventAEADVerified=True,threeTCPListenersReservedBeforeAccept=True,timingReplies=linux['timingReplies'],timingSynchronized=True,eventRequestsAcknowledged=2,borrowedEventErasedOnFullTeardown=True,streamOnlyTeardownPreservesSession=True,nativeVideoFrames=6,hostDecodedPixelsMatched=True,decodedPixelSHA256=proof['vectors']['decodedSHA256'],allSocketsAndPeerInterfaceRetired=True,originalROMUnchanged=True,USBTransportInThisProof=False,eventApplicationDispatchImplemented=False,hardwareDecoderTested=False,nativeCarPlaySessionEstablished=False,physicalPhoneTested=False,scope=proof['scope'])
(path.parent/'checkpoint.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
