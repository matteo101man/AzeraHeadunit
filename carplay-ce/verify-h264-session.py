"""Retain pairing/input/timing/video-wire checks and verify native decoded pixels."""
from pathlib import Path
HERE=Path(__file__).resolve().parent
base=(HERE/'verify-projection-cross.py').read_text()
exec(compile(base[:base.rindex('exec(compile(source')],str(Path(__file__)),'exec'))
source=source.replace('build/projection-cross-native-tests','build/h264-session-native-tests').replace('[(0,0,1),(800,480,0),(401,241,1),(401,241,0)]','[(100,40,1),(700,400,0),(401,220,1),(401,220,0)]')
anchor='report=dict(passed=True,';assert source.count(anchor)==1
checks="""from yuv_reference import rgb565,bitmap
arm_path=HERE/'build/h264-tests/validation.json';h264_arm=json.loads(arm_path.read_text());assert h264_arm['passed'] and h264_arm['compiledARM'] and h264_arm['groups']==6 and h264_arm['contextBytes']==1160
for n,h in h264_arm['sourceSHA256'].items():assert sha(ROOT/n)==h,n
assert sha(arm_path.parent/'harness.elf')==h264_arm['armSHA256'];arms['h264-software']=sha(arm_path)
video=list(struct.unpack('<32I',(share/'native-video-info.bin').read_bytes()));assert video==proof['nativeVideoResults']==[0x56535a41,1,1,1,6,3456000,6,1490512,1160,48,0,2,1,1,1,1,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0]
from screen_native_vectors import pixels
expected=pixels(proof['vectors']['ffmpeg'],share/'source.h264');actual=b''.join((share/f'native-decoded-{i:08x}.bin').read_bytes() for i in range(1,7));assert actual==expected and hashlib.sha256(actual).hexdigest()==proof['vectors']['decodedSHA256']==h264_arm['decodedSHA256']
rgb=(share/'native-last-rgb565.bin').read_bytes();display=(share/'native-display-rgb565.bin').read_bytes();assert display==rgb==rgb565(expected[-576000:],800,480)
assert proof['networkDecoderIntegrated'] and proof['nativeCEDecodingTested'] and proof['nativeGDIPresentationTested'] and not proof['physicalPerformanceMeasured']
decode_ms=list(struct.unpack('<6I',(share/'native-decode-ms.bin').read_bytes()));render_ms=list(struct.unpack('<6I',(share/'native-render-ms.bin').read_bytes()));assert all(x>0 for x in decode_ms+render_ms)
assert 'video_frame(p,n)' in receiver and 'video_configure(p,n)' in receiver and 'cp_h264_submit' in receiver and 'CP_TOUCH_VIEWPORT v={0,0,800,480,800,480}' in receiver
(path.parent/'display-readback.bmp').write_bytes(bitmap(display))
"""
source=source.replace(anchor,checks+'\n'+anchor)
source=source.replace("(path.parent/'checkpoint.json').write_text","report.update(networkDecoderIntegrated=True,nativeCEDecodingTested=True,nativeGDIPresentationAndReadbackTested=True,nativeDecodedFrames=6,nativeDecodedPixelSHA256=h264_arm['decodedSHA256'],nativeDisplayRGB565SHA256=hashlib.sha256(display).hexdigest(),decoderPoolAndGDIResourcesRetired=True,peakDecoderPoolBytes=1490512,guestDecodeMS=decode_ms,guestRenderMS=render_ms,physicalPerformanceMeasured=False,referenceRendererSHA256=sha(HERE/'tests/yuv_reference.py'))\n(path.parent/'checkpoint.json').write_text")
exec(compile(source,str(Path(__file__)),'exec'))
