"""Verify native TCP screen ownership, phone AEAD, real video and peer cleanup."""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parent;sys.path.insert(0,str(HERE/'tests'))
from screen_native_vectors import verify_decoded,pixels
from cryptography.hazmat.primitives import hashes
from cryptography.hazmat.primitives.kdf.hkdf import HKDF
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305
from cryptography.exceptions import InvalidTag
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
arm_path=HERE/'build/screen-ip6-tests/validation.json';arm=json.loads(arm_path.read_text());assert arm['passed'] and arm['compiledARM'] and arm['groups']==9 and arm['contextBytes']==4416
for n,h in arm['sourceSHA256'].items():assert sha(ROOT/n)==h,n
assert sha(arm_path.parent/'harness.elf')==arm['armSHA256']
path=HERE/'build/screen-ip6-native-tests/native-validation.json';proof=json.loads(path.read_text());assert proof['passed'] and proof['stableBytesVerified'] and not proof['postDispatchExceptions'] and proof['originalROMImportsVerified']
for n,h in proof['sourceSHA256'].items():assert sha(ROOT/n)==h,n
share=Path(proof['run'])/'share';v=proof['vectors'];assert v==json.loads((share/'screen-vectors.json').read_text());assert sha(Path(v['ffmpeg']))==v['ffmpegSHA256']
values=list(struct.unpack('<32I',(share/'screen-tcp-info.bin').read_bytes()));assert values==proof['results'] and values[:16]==[0x4e535a41,1,1,1,1,1,6,1,4,0,1,1,1,1,1,1]
assert values[18:21]==[1048576,4416,1] and all(values[i]>0 for i in [22,23,27]) and not any(values[i] for i in [21,24,25,26,28,29,30,31])
linux=json.loads((share/'linux-screen-result.json').read_text());assert linux==proof['linux'] and linux['error'] is None and not linux['clientErrors'] and linux['threadClosed']
assert linux['connections']==linux['closed']==2 and linux['normalEOF'] and linux['badReset'] and [i['ifname'] for i in linux['interfacesAfterStop']]==['lo']
assert linux['framesToLinux']>0 and linux['framesToCE']>0
wire=(share/'screen-wire.bin').read_bytes();bad=(share/'screen-bad-wire.bin').read_bytes();assert values[16:18]==linux['sent']==[len(wire),len(bad)]
for phase in [1,2]:assert (share/f'screen-tcp-done-{phase}.bin').read_bytes()==struct.pack('<I',phase)
config=(share/'config.expected').read_bytes();assert config[0]==1 and config[1]==66 and all((share/n).read_bytes()==config for n in ['config.bin','config-bad.bin'])
key=HKDF(hashes.SHA512(),32,b'DataStream-Salt71',b'DataStream-Output-Encryption-Key').derive(bytes(range(32)));at=0;counter=0;configs=0;unknown=0
while at<len(wire):
 h=wire[at:at+128];assert len(h)==128;n=int.from_bytes(h[:4],'little');body=wire[at+128:at+128+n];assert len(body)==n;at+=128+n
 if h[4]==0:
  p=ChaCha20Poly1305(key).decrypt(bytes(4)+struct.pack('<Q',counter),body,h);counter+=1;assert p==(share/f'frame-{counter}.bin').read_bytes()==(share/f'frame-{counter}.expected').read_bytes()
 elif h[4]==1:assert body[4:8]==b'avcC' and body[8:]==config;configs+=1
 else:assert h[4]==9 and body==b'lab';unknown+=1
assert at==len(wire) and counter==6 and configs==unknown==1
at=128+int.from_bytes(bad[:4],'little');assert bad[:at]==wire[:at];h=bad[at:at+128];body=bad[at+128:];assert h[4]==0 and len(body)==int.from_bytes(h[:4],'little')
badkey=HKDF(hashes.SHA512(),32,b'DataStream-Salt72',b'DataStream-Output-Encryption-Key').derive(bytes(range(32)));assert badkey!=key
try:ChaCha20Poly1305(badkey).decrypt(bytes(12),body,h)
except InvalidTag:pass
else:raise AssertionError('Negative stream authenticates')
pixels_source=pixels(v['ffmpeg'],share/'source.h264');assert len(pixels_source)==v['decodedBytes']==3456000 and hashlib.sha256(pixels_source).hexdigest()==v['decodedSHA256'];assert verify_decoded(share,v)
boot=proof['boot'];assert boot['stoppedOnPrivateCompletion'] and not boot['fatalReported'] and boot['privateROMImage'] is None and boot['romSha256']==boot['originalROMSha256']==sha(ROOT/'analysis/firmware/original-os.nb0')
assert proof['nativeScreenTCPTested'] and proof['realLinuxTCPPeer'] and proof['tamperedFrameRejected'] and proof['decoderBackpressureVerified']
assert not any(proof[k] for k in ['RTSPIntegrated','USBMediaInThisProof','hardwareDecoderTested','nativeCarPlaySessionEstablished','physicalPhoneTested'])
subprocess.run([sys.executable,str(HERE/'verify-screen-stream.py')],check=True,stdout=subprocess.DEVNULL)
report=dict(passed=True,producerSHA256=sha(Path(__file__)),ARMProofSHA256=sha(arm_path),nativeProofSHA256=sha(path),protocolCheckpointSHA256=sha(HERE/'build/screen-native-tests/checkpoint.json'),ARMGroups=9,contextBytes=4416,nativeTCPConnections=2,nativeFrames=6,nativeScreenWireBytes=len(wire),negativeStreamBytes=len(bad),independentAEADVerified=True,hostDecodedPixelsMatched=True,decodedPixelSHA256=v['decodedSHA256'],consumerBackpressureVerified=True,freshKeyTamperResetVerified=True,listenerRearmed=True,listenerAndNetworkRetired=True,peerThreadAndInterfaceRetired=True,originalROMUnchanged=True,RTSPIntegrated=False,USBMediaInThisProof=False,hardwareDecoderTested=False,nativeCarPlaySessionEstablished=False,physicalPhoneTested=False,scope=proof['scope'])
(path.parent/'checkpoint.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
