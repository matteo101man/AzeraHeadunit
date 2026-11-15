"""Verify real TCP pairing, encrypted setup replies, media and teardown evidence."""
from pathlib import Path
import hashlib,json,plistlib,struct,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parent;sys.path.insert(0,str(HERE/'tests'))
from screen_native_vectors import verify_decoded,pixels
from cryptography.hazmat.primitives import hashes,serialization
from cryptography.hazmat.primitives.asymmetric import ed25519,x25519
from cryptography.hazmat.primitives.kdf.hkdf import HKDF
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest();public=lambda k:k.public_key().public_bytes(serialization.Encoding.Raw,serialization.PublicFormat.Raw)
arm_path=HERE/'build/screen-setup-tests/validation.json';arm=json.loads(arm_path.read_text());assert arm['passed'] and arm['compiledARM'] and arm['groups']==10 and arm['actualEncryptedRTSPSetupTested'] and arm['fullSetupReplyCommitVerified']
for n,h in arm['sourceSHA256'].items():assert sha(ROOT/n)==h,n
assert sha(arm_path.parent/'harness.elf')==arm['armSHA256']
path=HERE/'build/screen-setup-native-tests/native-validation.json';proof=json.loads(path.read_text());assert proof['passed'] and proof['stableBytesVerified'] and not proof['postDispatchExceptions'] and proof['originalROMImportsVerified']
for n,h in proof['sourceSHA256'].items():assert sha(ROOT/n)==h,n
share=Path(proof['run'])/'share';v=proof['vectors'];values=list(struct.unpack('<32I',(share/'screen-setup-info.bin').read_bytes()));assert values==proof['results']
assert values[:10]==[0x55535a41,1,1,1,1,1,1,1,6,1] and values[10:17]==[1]*7 and values[17:23]==[49840,485528,97756,96586,3,1048576] and values[23:25]==[0,0] and all(values[i]>0 for i in [25,26,27]) and not any(values[28:])
linux=json.loads((share/'linux-screen-result.json').read_text());assert linux==proof['linux'] and linux['error'] is None and not linux['clientErrors'] and linux['threadClosed'] and linux['connections']==linux['closed']==2 and linux['RTSPRequests']==8 and linux['encryptedRequests']==6 and linux['screenEOF'] and linux['screenBytes']==97756 and [i['ifname'] for i in linux['interfacesAfterStop']]==['lo']
assert (share/'screen-setup-client-done.bin').read_bytes()==struct.pack('<I',1)
def rtsp(p):
 h,b=p.split(b'\r\n\r\n',1);headers={k.lower():v.strip() for k,v in (line.split(b':',1) for line in h.split(b'\r\n')[1:])};assert int(headers.get(b'content-length',b'0'))==len(b);return h.split(b'\r\n')[0],headers,b
def tlv(p):
 d={};at=0
 while at<len(p):k,n=p[at:at+2];at+=2;assert n<=len(p)-at;d.setdefault(k,bytearray()).extend(p[at:at+n]);at+=n
 return {k:bytes(v) for k,v in d.items()}
wire2=(share/'setup-response-1.wire').read_bytes();assert wire2==(share/'setup-response-1.expected').read_bytes();m2=tlv(rtsp(wire2)[2]);assert m2[6]==b'\2';client=x25519.X25519PrivateKey.from_private_bytes(bytes(range(101,133)));shared=client.exchange(x25519.X25519PublicKey.from_public_bytes(m2[3]));hkdf=lambda salt,info:HKDF(hashes.SHA512(),32,salt,info).derive(shared);pairkey=hkdf(b'Pair-Verify-Encrypt-Salt',b'Pair-Verify-Encrypt-Info');sub=tlv(ChaCha20Poly1305(pairkey).decrypt(bytes(4)+b'PV-Msg02',m2[5],b''));assert sub[1]==b'AZERA-CIPHER';ed25519.Ed25519PrivateKey.from_private_bytes(bytes(range(1,33))).public_key().verify(sub[10],m2[3]+sub[1]+public(client))
m3=tlv(rtsp((share/'setup-request-2.bin').read_bytes())[2]);sub=tlv(ChaCha20Poly1305(pairkey).decrypt(bytes(4)+b'PV-Msg03',m3[5],b''));assert sub[1]==b'phone';ed25519.Ed25519PublicKey.from_public_bytes((share/'controller.pub').read_bytes()).verify(sub[10],public(client)+sub[1]+m2[3])
wire4=(share/'setup-response-2.wire').read_bytes();assert wire4==(share/'setup-response-2.expected').read_bytes() and rtsp(wire4)[2]==b'\6\1\4'
readkey=hkdf(b'Control-Salt',b'Control-Read-Encryption-Key');statuses=[200,200];reply=(share/'setup-reply.expected').read_bytes();assert hashlib.sha256(reply).hexdigest()==arm['referenceReplySHA256'] and plistlib.loads(reply)==dict(streams=[dict(type=110,dataPort=45400)])
for seq in range(3,9):
 wire=(share/f'setup-response-{seq}.wire').read_bytes();n=int.from_bytes(wire[:2],'little');assert len(wire)==n+18;plain=ChaCha20Poly1305(readkey).decrypt(bytes(4)+struct.pack('<Q',seq-3),wire[2:],wire[:2]);assert plain==(share/f'setup-response-{seq}.expected').read_bytes();line,headers,body=rtsp(plain);statuses.append(int(line.split()[1]));assert headers[b'cseq']==str(seq).encode()
 if seq in [3,5,8]:assert body==reply and headers[b'content-type']==b'application/x-apple-binary-plist'
 else:assert not body
assert statuses==linux['statuses']==[200,200,200,500,200,200,500,200]
ids=[]
for seq in [3,4,5,7,8]:ids.append(plistlib.loads(rtsp((share/f'setup-request-{seq}.bin').read_bytes())[2])['streams'][0]['streamConnectionID'])
assert ids==[71,71,72,72,73] and plistlib.loads(rtsp((share/'setup-request-6.bin').read_bytes())[2])==dict(streams=[dict(type=110)])
key=hkdf(b'DataStream-Salt71',b'DataStream-Output-Encryption-Key');wire=(share/'screen-live-wire.bin').read_bytes();at=counter=config=unknown=0;assert len(wire)==97756
while at<len(wire):
 h=wire[at:at+128];assert len(h)==128;n=int.from_bytes(h[:4],'little');p=wire[at+128:at+128+n];assert len(p)==n;at+=128+n
 if h[4]==0:
  frame=ChaCha20Poly1305(key).decrypt(bytes(4)+struct.pack('<Q',counter),p,h);counter+=1;assert frame==(share/f'frame-{counter}.bin').read_bytes()==(share/f'frame-{counter}.expected').read_bytes()
 elif h[4]==1:assert p[4:8]==b'avcC' and p[8:]==(share/'config.bin').read_bytes()==(share/'config.expected').read_bytes();config+=1
 else:assert h[4]==9 and p==b'lab';unknown+=1
assert at==len(wire) and counter==6 and config==unknown==1
assert v==json.loads((share/'screen-vectors.json').read_text()) and sha(Path(v['ffmpeg']))==v['ffmpegSHA256'];source=pixels(v['ffmpeg'],share/'source.h264');assert len(source)==v['decodedBytes']==3456000 and hashlib.sha256(source).hexdigest()==v['decodedSHA256'];assert verify_decoded(share,v)
boot=proof['boot'];assert boot['stoppedOnPrivateCompletion'] and not boot['fatalReported'] and boot['privateROMImage'] is None and boot['romSha256']==boot['originalROMSha256']==sha(ROOT/'analysis/firmware/original-os.nb0')=='3e71b7a72255a7688926314886c76b232c0c39ebaf514cd7c09866d6f996497c'
assert all(proof[k] for k in ['actualPairingAndRTSPSetupOverTCP','nativeScreenTCPTested','duplicateIDsRejected','explicitTeardownTested','controlDisconnectRetiresScreen']) and not any(proof[k] for k in ['USBMediaInThisProof','hardwareDecoderTested','nativeCarPlaySessionEstablished','physicalPhoneTested'])
report=dict(passed=True,producerSHA256=sha(Path(__file__)),ARMProofSHA256=sha(arm_path),nativeProofSHA256=sha(path),ARMGroups=10,mediaContextBytes=49840,controlContextBytes=484432,actualControlAndMediaTCP=True,RTSPRequests=8,encryptedRTSPRequests=6,successfulScreenSetups=3,duplicateIDRejections=2,explicitTeardown=True,controlEOFRetiresMedia=True,fullSetupReplyCommitVerified=True,pairedKeyAEADVerified=True,nativeFrames=6,nativeWireBytes=97756,hostDecodedPixelsMatched=True,decodedPixelSHA256=v['decodedSHA256'],peerThreadAndInterfaceRetired=True,originalROMUnchanged=True,productionUIEnabled=False,USBMediaInThisProof=False,hardwareDecoderTested=False,nativeCarPlaySessionEstablished=False,physicalPhoneTested=False,scope=proof['scope'])
(path.parent/'checkpoint.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
