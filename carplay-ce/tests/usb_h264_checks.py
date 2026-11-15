"""Independent CE pixels, held-picture and teardown checks for real USB epochs."""
from yuv_reference import rgb565,bitmap
arm_path=HERE/'build/h264-tests/validation.json';h264_arm=json.loads(arm_path.read_text());assert h264_arm['passed'] and h264_arm['compiledARM'] and h264_arm['groups']==6 and h264_arm['contextBytes']==1160
for n,h in h264_arm['sourceSHA256'].items():assert sha(ROOT/n)==h,n
assert sha(arm_path.parent/'harness.elf')==h264_arm['armSHA256']
assert proof['nativeUSBDecoderIntegrated'] and proof['nativeGDIPresentationTested'] and proof['nativeDecodedFrameHeldAtUnplug'] and proof['decoderAndGDIRetiredBeforeBackendLease'] and not proof['physicalPerformanceMeasured']
expected=pixels(video['ffmpeg'],assets/'source.h264');assert len(expected)==3456000 and hashlib.sha256(expected).hexdigest()==h264_arm['decodedSHA256']==video['decodedSHA256'];rgb_expected=rgb565(expected[-576000:],800,480)
decode_timings=[];render_timings=[]
for epoch in [1,2,3]:
 v=raw(f'usb-video-state-{epoch}.bin');live=int(epoch==3);assert v==proof['nativeUSBVideoRecords'][epoch-1]
 assert v[:9]==[0x56555a41,1,epoch,1,1,1,6+live,3456000+576000*live,live] and v[9:17]==[live,19*live,1,1,live,live,6,1490512] and v[17:23]==[6*epoch+live,1160,48,0,0,0] and v[23:30]==[1]*7 and v[30:32]==[1-live,live]
 actual=b''.join((share/f'usb-native-decoded-{epoch}-{i}.bin').read_bytes() for i in range(1,7));assert actual==expected
 rgb=(share/f'usb-native-rgb565-{epoch}.bin').read_bytes();display=(share/f'usb-native-display-{epoch}.bin').read_bytes();assert rgb==display==rgb_expected
 d=raw(f'usb-video-decode-ms-{epoch}.bin');r=raw(f'usb-video-render-ms-{epoch}.bin');assert all(x>0 for x in d[:6+live]+r[:6]) and not any(d[6+live:]) and not any(r[6:]);decode_timings.append(d[:6+live]);render_timings.append(r[:6])
 if live:assert (share/'usb-native-held-3.bin').read_bytes()==expected[:576000] and not (share/'usb-native-decoded-3-7.bin').exists()
 else:assert not (share/f'usb-native-held-{epoch}.bin').exists()
assert 'usb_video_after_stop();usb_service_after_stop();' in receiver_source
assert 'usb_video_record[30]=1' in receiver_source and 'session.screen.error==CP_SCREEN_CLOSED||!session.screen.prepared' in receiver_source
assert 'usb_video_decoder.ready&&session.screen.stream.protocol.ready&&rtsp.active&&session.timing.clock.synced' in receiver_source
(BUILD/'display-readback.bmp').write_bytes(bitmap(rgb_expected))
