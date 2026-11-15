"""Independently verify actual native CE decode and GDI display readback."""
from pathlib import Path
import hashlib,json,struct,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parent;sys.path.insert(0,str(HERE/'tests'))
from screen_native_vectors import pixels
from yuv_reference import rgb565,bitmap
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
arm_path=HERE/'build/h264-tests/validation.json';arm=json.loads(arm_path.read_text());assert arm['passed'] and arm['compiledARM'] and arm['groups']==6 and arm['contextBytes']==1160
for n,h in arm['sourceSHA256'].items():assert sha(ROOT/n)==h,n
assert sha(arm_path.parent/'harness.elf')==arm['armSHA256']
path=HERE/'build/h264-video-native-tests/native-validation.json';proof=json.loads(path.read_text());assert proof['passed'] and proof['stableBytesVerified'] and not proof['postDispatchExceptions'] and proof['originalROMImportsVerified']
for n,h in proof['sourceSHA256'].items():assert sha(ROOT/n)==h,n
share=Path(proof['run'])/'share';values=list(struct.unpack('<32I',(share/'h264-video-info.bin').read_bytes()));assert values==proof['results'] and values[:8]==[0x56445a41,1,1,1,1,6,3456000,6] and values[8]==arm['peakPoolBytes']==1490512 and values[9:21]==[0,2,1160,48,1,1,1,1,1,1,1,1] and values[21]>0 and not any(values[22:])
vectors=json.loads((arm_path.parent/'vectors/screen-vectors.json').read_text());assert sha(Path(vectors['ffmpeg']))==vectors['ffmpegSHA256'];expected=pixels(vectors['ffmpeg'],arm_path.parent/'vectors/source.h264');actual=b''.join((share/f'decoded-{i}.bin').read_bytes() for i in range(1,7));assert actual==expected and len(actual)==3456000 and hashlib.sha256(actual).hexdigest()==arm['decodedSHA256']==proof['decodedSHA256']
rgb=(share/'last-rgb565.bin').read_bytes();display=(share/'display-rgb565.bin').read_bytes();assert rgb==display==rgb565(expected[-576000:],800,480) and hashlib.sha256(rgb).hexdigest()==proof['RGB565SHA256']==proof['displayReadbackSHA256']
for name,key in [('decode-ms.bin','guestDecodeMS'),('render-ms.bin','guestRenderMS')]:assert list(struct.unpack('<6I',(share/name).read_bytes()))==proof[key] and all(x>0 for x in proof[key])
boot=proof['boot'];assert boot['stoppedOnPrivateCompletion'] and not boot['fatalReported'] and boot['privateROMImage'] is None and boot['romSha256']==boot['originalROMSha256']==sha(ROOT/'analysis/firmware/original-os.nb0')=='3e71b7a72255a7688926314886c76b232c0c39ebaf514cd7c09866d6f996497c'
assert proof['nativeCEDecodingTested'] and proof['nativeGDIPresentationTested'] and not proof['physicalPerformanceMeasured'] and not proof['networkDecoderIntegrated'] and not proof['hardwareDecoderTested']
preview=path.parent/'display-readback.bmp';preview.write_bytes(bitmap(display))
report=dict(passed=True,producerSHA256=sha(Path(__file__)),nativeProofSHA256=sha(path),ARMProofSHA256=sha(arm_path),referenceRendererSHA256=sha(HERE/'tests/yuv_reference.py'),backendCommit=arm['backendCommit'],nativeCEDecodingTested=True,nativeGDIPresentationAndReadbackTested=True,decodedFrames=6,width=800,height=480,decodedPixelSHA256=arm['decodedSHA256'],displayRGB565SHA256=hashlib.sha256(display).hexdigest(),peakPoolBytes=1490512,allPoolAndGDIResourcesRetired=True,originalROMUnchanged=True,guestDecodeMS=proof['guestDecodeMS'],guestRenderMS=proof['guestRenderMS'],physicalPerformanceMeasured=False,networkDecoderIntegrated=False,hardwareDecoderTested=False,nativeCarPlaySessionEstablished=False,physicalPhoneTested=False,scope=proof['scope'])
(path.parent/'checkpoint.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
