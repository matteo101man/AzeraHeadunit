"""Verify actual CE frame outputs, independent AEAD, codec config and pixels."""
from pathlib import Path
import hashlib,json,struct,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parent;sys.path.insert(0,str(HERE/'tests'))
from screen_native_vectors import verify_decoded,pixels
from cryptography.hazmat.primitives import hashes
from cryptography.hazmat.primitives.kdf.hkdf import HKDF
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
arm_path=HERE/'build/screen-stream-tests/validation.json';arm=json.loads(arm_path.read_text());assert arm['passed'] and arm['compiledARM'] and arm['groups']==11 and arm['maximumBody']==8388608 and arm['largestEncryptedPlaintext']==131072
for n,h in arm['sourceSHA256'].items():assert sha(ROOT/n)==h,n
assert sha(arm_path.parent/'harness.elf')==arm['armSHA256']
path=HERE/'build/screen-native-tests/native-validation.json';proof=json.loads(path.read_text());assert proof['passed'] and proof['stableBytesVerified'] and not proof['postDispatchExceptions'] and proof['originalROMImportsVerified']
for n,h in proof['sourceSHA256'].items():assert sha(ROOT/n)==h,n
share=Path(proof['run'])/'share';values=list(struct.unpack('<32I',(share/'screen-info.bin').read_bytes()));assert values==proof['results']
assert values[:14]==[0x56535a41,1,1,1,1,1,1,6,6,1,1,1,1048576,248] and values[17]>1 and values[18:22]==[1,1,1,7] and not any(values[22:])
v=json.loads((share/'screen-vectors.json').read_text());assert v==proof['vectors'] and v['frames']==6 and v['width']==800 and v['height']==480
assert sha(Path(v['ffmpeg']))==v['ffmpegSHA256'];source_pixels=pixels(v['ffmpeg'],share/'source.h264');assert len(source_pixels)==v['decodedBytes']==3456000 and hashlib.sha256(source_pixels).hexdigest()==v['decodedSHA256']
config=(share/'config.bin').read_bytes();assert config==(share/'config.expected').read_bytes() and config[0]==1 and config[1]==66 and values[16]==len(config)
key=HKDF(hashes.SHA512(),32,b'DataStream-Salt71',b'DataStream-Output-Encryption-Key').derive(bytes(range(32)));assert key==(share/'key.expected').read_bytes()
wire=(share/'screen-wire.bin').read_bytes();assert len(wire)==values[15]==v['wireBytes'];offset=0;counter=0;configs=0;unknown=0
while offset<len(wire):
 header=wire[offset:offset+128];assert len(header)==128;n=int.from_bytes(header[:4],'little');body=wire[offset+128:offset+128+n];assert len(body)==n;offset+=128+n
 if header[4]==1:assert body[4:8]==b'avcC' and body[8:]==config;configs+=1
 elif header[4]==0:
  plain=ChaCha20Poly1305(key).decrypt(bytes(4)+struct.pack('<Q',counter),body,header);counter+=1;assert plain==(share/f'frame-{counter}.bin').read_bytes()==(share/f'frame-{counter}.expected').read_bytes()
 else:assert header[4]==9 and body==b'lab';unknown+=1
assert counter==6 and configs==unknown==1 and offset==len(wire) and values[14]==max(v['frameBytes'])
assert verify_decoded(share,v)
boot=proof['boot'];assert boot['stoppedOnPrivateCompletion'] and not boot['fatalReported'] and boot['privateROMImage'] is None
assert boot['romSha256']==boot['originalROMSha256']==sha(ROOT/'analysis/firmware/original-os.nb0')=='3e71b7a72255a7688926314886c76b232c0c39ebaf514cd7c09866d6f996497c'
assert not any(proof[k] for k in ['RTSPIntegrated','hardwareDecoderTested','nativeCarPlaySessionEstablished','physicalPhoneTested'])
report=dict(passed=True,producerSHA256=sha(Path(__file__)),ARMProofSHA256=sha(arm_path),nativeProofSHA256=sha(path),ARMGroups=11,contextBytes=248,maximumBody=8388608,largeARMFrameBytes=131072,nativeFrames=6,nativeWireBytes=len(wire),nativeDecodedFrameBytes=sum(v['frameBytes']),nativeBufferBytes=2097152,decodedPixelBytes=3456000,decodedPixelSHA256=v['decodedSHA256'],independentScreenAEADVerified=True,nativeFrameOutputsMatched=True,hostDecodedPixelsMatched=True,originalROMUnchanged=True,RTSPIntegrated=False,TCPMediaIntegrated=False,hardwareDecoderTested=False,nativeCarPlaySessionEstablished=False,physicalPhoneTested=False,scope=proof['scope'])
(path.parent/'checkpoint.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
