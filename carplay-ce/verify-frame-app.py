"""Independently verify actual GMarket video pixels, navigation and cleanup."""
from pathlib import Path
import hashlib,json,struct,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parent;sys.path.insert(0,str(HERE/'tests'))
from screen_native_vectors import pixels
from yuv_reference import rgb565,bitmap
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
path=HERE/'build/frame-app-tests/native-validation.json';proof=json.loads(path.read_text())
assert proof['passed'] and proof['stableBytesVerified'] and not proof['postDispatchExceptions'] and proof['originalROMImportsVerified']
for n,h in proof['sourceSHA256'].items():assert sha(ROOT/n)==h,n
app_out=ROOT/'usb-sky-menu/GMarket-replacement-v1-candidate';app=json.loads((app_out/'build-validation.json').read_text())
assert app['originalROMImportsVerified'] and not app['takeoverEnabled'] and sha(app_out/'GMarket.exe')==app['sha256']==proof['appExecutableSHA256']
for n,h in app['sourceFilesSHA256'].items():assert sha(ROOT/'usb-sky-menu/source-replacement'/n)==h,n
for name,groups in [('video-frame',7),('h264',6)]:
 p=HERE/'build'/f'{name}-tests/validation.json';j=json.loads(p.read_text());assert j['passed'] and j['compiledARM'] and j['groups']==groups
 assert sha(p.parent/'harness.elf')==j['armSHA256']
 for n,h in j['sourceSHA256'].items():assert sha(ROOT/n)==h,n
share=Path(proof['run'])/'share'
pub=list(struct.unpack('<32I',(share/'frame-publisher-info.bin').read_bytes()));ui=list(struct.unpack('<32I',(share/'frame-app-info.bin').read_bytes()))
assert pub==proof['publisherResults'] and ui==proof['UIResults']
assert pub[:5]==[0x46505a41,1,1,1,1] and pub[5]>0 and pub[6:12]==[6,6,6,1490512,1,1]
assert pub[12:21]==[0,1,1,1,1,1,1,768128,44] and not any(pub[21:24]) and pub[24:26]==[1,1] and not any(pub[26:])
assert ui[:7]==[0x41465a41,1,1,1,1,6,21] and ui[7]==2 and ui[8]>=6 and ui[9:12]==[1,1,1] and ui[12]>=2 and ui[13]>=6
assert ui[14:22]==[1]*8 and not any(ui[22:])
vectors=HERE/'build/h264-tests/vectors';v=json.loads((vectors/'screen-vectors.json').read_text());assert sha(Path(v['ffmpeg']))==v['ffmpegSHA256']
expected=pixels(v['ffmpeg'],vectors/'source.h264');assert len(expected)==3456000
hashes=[]
for i in range(1,7):
 assert (share/f'frame-{i}.bin').read_bytes()==(vectors/f'frame-{i}.expected').read_bytes()
 yuv=(share/f'producer-yuv-{i}.bin').read_bytes();assert yuv==expected[(i-1)*576000:i*576000]
 rgb=rgb565(yuv,800,480)
 # CE GDI rounds scaled source coordinates to nearest, with half ties up.
 # Fix this formula independently, then compare every captured output pixel.
 scaled=b''.join(rgb[(((2*y*480+360)//720)*800+(2*x*800+600)//1200)*2:(((2*y*480+360)//720)*800+(2*x*800+600)//1200)*2+2] for y in range(360) for x in range(600))
 display=(share/f'app-viewport-{i}.bin').read_bytes();assert display==scaled and len(display)==432000
 assert (share/f'ui-frame-ack-{i}.bin').read_bytes()==struct.pack('<I',i)
 hashes.append(hashlib.sha256(display).hexdigest())
assert (share/'producer-last-rgb.bin').read_bytes()==rgb
page=(share/'app-page.bin').read_bytes();assert len(page)==768000
assert b''.join(page[((y+60)*800+100)*2:((y+60)*800+700)*2] for y in range(360))==display
# The footer remains outside the video and contains the real navigation UI.
assert len(set(struct.unpack('<44800H',page[424*1600:])))>8
boot=proof['boot'];assert boot['stoppedOnPrivateCompletion'] and not boot['fatalReported'] and boot['privateROMImage'] is None
assert boot['romSha256']==boot['originalROMSha256']==sha(ROOT/'analysis/firmware/original-os.nb0')=='3e71b7a72255a7688926314886c76b232c0c39ebaf514cd7c09866d6f996497c'
assert proof['normalGMarketWired'] and not proof['physicalPhoneTested'] and not proof['liveNetworkFrameChannelTested']
(path.parent/'app-page.bmp').write_bytes(bitmap(page))
report=dict(passed=True,producerSHA256=sha(Path(__file__)),nativeProofSHA256=sha(path),appExecutableSHA256=proof['appExecutableSHA256'],referenceRendererSHA256=sha(HERE/'tests/yuv_reference.py'),normalGMarketWired=True,nativeUIReadbackTested=True,distinctFrames=6,viewport=[100,60,600,360],viewportRGB565SHA256=hashes,pageRGB565SHA256=hashlib.sha256(page).hexdigest(),decodedYUVSHA256=hashlib.sha256(expected).hexdigest(),frameWorkerStartsObserved=ui[12],UIFrameCopiesObserved=ui[13],penPageLeaveReopenTested=True,withdrawalHidesProjection=True,cooperativeShutdownTested=True,originalROMUnchanged=True,liveNetworkFrameChannelTested=False,physicalPhoneTested=False,touchToHIDWired=False,audioTested=False,scope=proof['scope'])
(path.parent/'checkpoint.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
