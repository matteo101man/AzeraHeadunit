"""Verify paired-control screen key handoff, reservation barriers and real video."""
from pathlib import Path
import hashlib,json,plistlib,struct,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parent;sys.path.insert(0,str(HERE/'tests'))
from screen_native_vectors import verify_decoded,pixels
from cryptography.hazmat.primitives import hashes,serialization
from cryptography.hazmat.primitives.asymmetric import ed25519,x25519
from cryptography.hazmat.primitives.kdf.hkdf import HKDF
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest();public=lambda k:k.public_key().public_bytes(serialization.Encoding.Raw,serialization.PublicFormat.Raw)
arm_path=HERE/'build/screen-offer-tests/validation.json';arm=json.loads(arm_path.read_text());assert arm['passed'] and arm['compiledARM'] and arm['groups']==10 and arm['corruptionCases']==500
for n,h in arm['sourceSHA256'].items():assert sha(ROOT/n)==h,n
assert sha(arm_path.parent/'harness.elf')==arm['armSHA256']
path=HERE/'build/screen-offer-native-tests/native-validation.json';proof=json.loads(path.read_text());assert proof['passed'] and proof['stableBytesVerified'] and not proof['postDispatchExceptions'] and proof['originalROMImportsVerified']
for n,h in proof['sourceSHA256'].items():assert sha(ROOT/n)==h,n
share=Path(proof['run'])/'share';v=proof['vectors'];values=list(struct.unpack('<32I',(share/'offer-info.bin').read_bytes()));assert values==proof['results']
control_meta=json.loads((HERE/'build/control-channel-tests/validation.json').read_text());assert control_meta['passed']
assert values[:2]==[0x4f535a41,1] and values[2:17]==[1]*15 and values[17:20]==[42008,3280,control_meta['contextBytes']] and values[20:25]==[6,97756,2,1,39] and not any(values[25:])
def body(p):
 h,b=p.split(b'\r\n\r\n',1);fields={k.lower():v.strip() for k,v in (line.split(b':',1) for line in h.split(b'\r\n')[1:])};assert int(fields[b'content-length'])==len(b);return b
def tlv(p):
 out={};at=0
 while at<len(p):k,n=p[at:at+2];at+=2;assert n<=len(p)-at;out.setdefault(k,bytearray()).extend(p[at:at+n]);at+=n
 return {k:bytes(v) for k,v in out.items()}
m2raw=(share/'pair-M2.out').read_bytes();m4raw=(share/'pair-M4.out').read_bytes();assert m2raw==(share/'pair-M2.expected').read_bytes() and m4raw==(share/'pair-M4.expected').read_bytes() and body(m4raw)==b'\6\1\4'
client=x25519.X25519PrivateKey.from_private_bytes(bytes(range(101,133)));m2=tlv(body(m2raw));assert m2[6]==b'\2';shared=client.exchange(x25519.X25519PublicKey.from_public_bytes(m2[3]));hkdf=lambda salt,info:HKDF(hashes.SHA512(),32,salt,info).derive(shared);pairkey=hkdf(b'Pair-Verify-Encrypt-Salt',b'Pair-Verify-Encrypt-Info');sub=tlv(ChaCha20Poly1305(pairkey).decrypt(bytes(4)+b'PV-Msg02',m2[5],b''));assert sub[1]==b'AZERA-CIPHER';identity=ed25519.Ed25519PrivateKey.from_private_bytes(bytes(range(1,33)));identity.public_key().verify(sub[10],m2[3]+sub[1]+public(client))
m3=tlv(body((share/'pair-M3.request').read_bytes()));sub=tlv(ChaCha20Poly1305(pairkey).decrypt(bytes(4)+b'PV-Msg03',m3[5],b''));assert sub[1]==b'phone';ed25519.Ed25519PublicKey.from_public_bytes((share/'controller.pub').read_bytes()).verify(sub[10],public(client)+sub[1]+m2[3])
keys={i:hkdf(b'DataStream-Salt'+str(i).encode(),b'DataStream-Output-Encryption-Key') for i in [71,72]}
for i,key in keys.items():assert key==(share/f'key-{i}.out').read_bytes()==(share/f'key-{i}.expected').read_bytes();assert plistlib.loads((share/f'offer-{i}.bin').read_bytes())==dict(streams=[dict(type=110,streamConnectionID=i)])
assert keys[71]!=keys[72] and plistlib.loads((share/'offer-string-71.bin').read_bytes())['streams'][0]['streamConnectionID']=='71'
wire=(share/'screen-wire.bin').read_bytes();at=0;counter=0;config=0;unknown=0
while at<len(wire):
 h=wire[at:at+128];assert len(h)==128;n=int.from_bytes(h[:4],'little');p=wire[at+128:at+128+n];assert len(p)==n;at+=128+n
 if h[4]==0:
  frame=ChaCha20Poly1305(keys[71]).decrypt(bytes(4)+struct.pack('<Q',counter),p,h);counter+=1;assert frame==(share/f'frame-{counter}.bin').read_bytes()==(share/f'frame-{counter}.expected').read_bytes()
 elif h[4]==1:assert p[4:8]==b'avcC' and p[8:]==(share/'config.bin').read_bytes()==(share/'config.expected').read_bytes();config+=1
 else:assert h[4]==9 and p==b'lab';unknown+=1
assert at==len(wire)==97756 and counter==6 and config==unknown==1
assert v==json.loads((share/'screen-vectors.json').read_text()) and sha(Path(v['ffmpeg']))==v['ffmpegSHA256'];source=pixels(v['ffmpeg'],share/'source.h264');assert len(source)==v['decodedBytes']==3456000 and hashlib.sha256(source).hexdigest()==v['decodedSHA256'];assert verify_decoded(share,v)
boot=proof['boot'];assert boot['stoppedOnPrivateCompletion'] and not boot['fatalReported'] and boot['privateROMImage'] is None and boot['romSha256']==boot['originalROMSha256']==sha(ROOT/'analysis/firmware/original-os.nb0')
assert all(proof[k] for k in ['actualControlHandshakeTested','partialM4CannotAuthorizeTested','duplicateIDAfterRestartRejected','keyHandoffToScreenTested'])
assert not any(proof[k] for k in ['RTSPSetupDispatchIntegrated','TCPMediaInThisProof','USBMediaInThisProof','hardwareDecoderTested','physicalPhoneTested'])
report=dict(passed=True,producerSHA256=sha(Path(__file__)),ARMProofSHA256=sha(arm_path),nativeProofSHA256=sha(path),ARMGroups=10,corruptionCases=500,parserBytes=42008,ledgerBytes=3280,reservationLimit=32,actualControlHandshakeVerified=True,partialM4Denied=True,numericStringDuplicateIDRejected=True,sameSecretRestartRetainsReservations=True,derivedScreenKeysVerified=2,nativeFrames=6,pairedKeyAEADVerified=True,hostDecodedPixelsMatched=True,decodedPixelSHA256=v['decodedSHA256'],originalROMUnchanged=True,RTSPSetupDispatchIntegrated=False,TCPMediaInThisProof=False,USBMediaInThisProof=False,hardwareDecoderTested=False,physicalPhoneTested=False,scope=proof['scope'])
(path.parent/'checkpoint.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
