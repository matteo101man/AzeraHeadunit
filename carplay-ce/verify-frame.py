"""Verify separate native CE processes, decoder pixels and centered GDI readback."""
from pathlib import Path
import hashlib,json,struct,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parent
sys.path.insert(0,str(HERE/'tests'))
from screen_native_vectors import pixels
from yuv_reference import rgb565,bitmap
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
path=HERE/'build/frame-native-tests/native-validation.json';proof=json.loads(path.read_text())
assert proof['passed'] and proof['stableBytesVerified'] and not proof['postDispatchExceptions'] and proof['originalROMImportsVerified']
for n,h in proof['sourceSHA256'].items():assert sha(ROOT/n)==h,n
for name,groups in [('video-frame',7),('h264',6)]:
 p=HERE/'build'/f'{name}-tests/validation.json';j=json.loads(p.read_text());assert j['passed'] and j['compiledARM'] and j['groups']==groups
 assert sha(p.parent/'harness.elf')==j['armSHA256']
 for n,h in j['sourceSHA256'].items():assert sha(ROOT/n)==h,n
share=Path(proof['run'])/'share'
pub=list(struct.unpack('<32I',(share/'frame-publisher-info.bin').read_bytes()));ui=list(struct.unpack('<32I',(share/'frame-ui-info.bin').read_bytes()))
assert pub==proof['publisherResults'] and ui==proof['UIResults']
assert pub[:5]==[0x46505a41,1,1,1,1] and pub[5]>0 and pub[6:12]==[6,6,6,1490512,1,1]
assert pub[12:21]==[0,1,1,1,1,1,1,768128,44] and not any(pub[21:24]) and pub[24:26]==[1,1] and not any(pub[26:])
assert ui[:4]==[0x46555a41,1,1,1] and ui[4]==pub[5] and ui[5:15]==[6,21,900,71,1,80,48,640,1,1]
assert ui[19:29]==[1,1,1,6,1,1,1,48,128,1] and not any(ui[29:])
assert all(((v&255)>>3,((v>>8)&255)>>2,((v>>16)&255)>>3)==(229>>3,246>>2,255>>3) for v in ui[15:19])
vectors=HERE/'build/h264-tests/vectors';v=json.loads((vectors/'screen-vectors.json').read_text());assert sha(Path(v['ffmpeg']))==v['ffmpegSHA256']
expected=pixels(v['ffmpeg'],vectors/'source.h264');assert len(expected)==3456000
rgb_hashes=[]
for i in range(1,7):
 yuv=(share/f'producer-yuv-{i}.bin').read_bytes();assert yuv==expected[(i-1)*576000:i*576000]
 rgb=(share/f'ui-frame-{i}.bin').read_bytes();assert rgb==rgb565(yuv,800,480)
 assert (share/f'ui-frame-ack-{i}.bin').read_bytes()==struct.pack('<I',i)
 rgb_hashes.append(hashlib.sha256(rgb).hexdigest())
assert (share/'producer-last-rgb.bin').read_bytes()==rgb
# CE's nearest source-center sampling: floor((dst+0.5)*src/dst).
# Check every pixel of the captured GDI viewport, not selected colors/markers.
scaled=b''.join(rgb[(((2*y+1)*480//768)*800+(2*x+1)*800//1280)*2:(((2*y+1)*480//768)*800+(2*x+1)*800//1280)*2+2] for y in range(384) for x in range(640))
display=(share/'ui-viewport.bin').read_bytes();assert display==scaled and len(display)==491520
boot=proof['boot'];assert boot['stoppedOnPrivateCompletion'] and not boot['fatalReported'] and boot['privateROMImage'] is None
assert boot['romSha256']==boot['originalROMSha256']==sha(ROOT/'analysis/firmware/original-os.nb0')=='3e71b7a72255a7688926314886c76b232c0c39ebaf514cd7c09866d6f996497c'
assert proof['nativeCrossProcessFrameTested'] and proof['nativeCenteredPresentationTested'] and not proof['normalGMarketWired'] and not proof['physicalPhoneTested']
(path.parent/'centered-viewport.bmp').write_bytes(bitmap(display,640,384))
report=dict(passed=True,producerSHA256=sha(Path(__file__)),nativeProofSHA256=sha(path),frameARMProofSHA256=sha(HERE/'build/video-frame-tests/validation.json'),referenceRendererSHA256=sha(HERE/'tests/yuv_reference.py'),nativeCrossProcessFrameTested=True,nativeCenteredGDIReadbackTested=True,decodedFrames=6,codedSize=[800,480],viewport=[80,48,640,384],RGB565FrameSHA256=rgb_hashes,viewportRGB565SHA256=hashlib.sha256(display).hexdigest(),decodedYUVSHA256=hashlib.sha256(expected).hexdigest(),sharedBytes=768128,peakDecoderPoolBytes=1490512,allOwnedResourcesRetired=True,originalROMUnchanged=True,normalGMarketWired=False,liveNetworkFrameChannelTested=False,physicalPhoneTested=False,scope=proof['scope'])
(path.parent/'checkpoint.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
