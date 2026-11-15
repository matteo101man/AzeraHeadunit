"""Independent live USB decoded pixels, main-window readback and teardown."""
from yuv_reference import rgb565,bitmap
for name,groups,size in [('h264',6,1160),('frame-writer',6,76)]:
 p=HERE/'build'/f'{name}-tests/validation.json';j=json.loads(p.read_text());assert j['passed'] and j['compiledARM'] and j['groups']==groups and j['contextBytes']==size
 for n,h in j['sourceSHA256'].items():assert sha(ROOT/n)==h,n
 assert sha(p.parent/'harness.elf')==j['armSHA256']
assert proof['nativeUSBDecoderIntegrated'] and proof['normalGMarketLiveUSBVideoTested'] and proof['videoWithdrawnOnStreamClosure'] and proof['heldNativeDecodedPictureAtUnplug'] and proof['frameWriterRetiredBeforeBackendLease'] and not proof['physicalPerformanceMeasured']
expected=pixels(video['ffmpeg'],assets/'source.h264');assert len(expected)==3456000 and hashlib.sha256(expected).hexdigest()==video['decodedSHA256']
native_decode=[];native_convert=[];UI_hashes=[];page_hashes=[]
for epoch in [1,2,3]:
 r=raw(f'usb-main-video-state-{epoch}.bin');u=raw(f'usb-main-ui-state-{epoch}.bin');live=int(epoch==3)
 assert r==proof['mainVideoRecords'][epoch-1] and u==proof['mainUIVideoRecords'][epoch-1]
 assert r[:11]==[0x4d565a41,1,epoch,1,1,1,6+live,3456000+live*576000,live,live,19*live]
 assert r[11:23]==[6,6*epoch,live,live,live,1490512,6*epoch+live,1160,76,0,0,0] and r[23:28]==[1]*5 and r[28:32]==[6*epoch,1,1-live,live]
 assert u[:7]==[0x554d5a41,1,epoch,1,6,(epoch-1)*6+1,epoch*6] and epoch<=u[7]<=epoch*2 and u[8]==1 and u[9]>=epoch*6
 assert u[10:15]==[1-live,1,1,1,1] and not any(u[15:])
 hashes=[]
 for i in range(1,7):
  yuv=(share/f'usb-main-decoded-{epoch}-{i}.bin').read_bytes();assert yuv==expected[(i-1)*576000:i*576000]
  rgb=rgb565(yuv,800,480)
  scaled=b''.join(rgb[(((2*y*480+360)//720)*800+(2*x*800+600)//1200)*2:(((2*y*480+360)//720)*800+(2*x*800+600)//1200)*2+2] for y in range(360) for x in range(600))
  display=(share/f'usb-main-ui-{epoch}-{i}.bin').read_bytes();assert display==scaled and len(display)==432000
  assert (share/f'usb-main-ack-{epoch}-{i}.bin').read_bytes()==struct.pack('<I',(epoch-1)*6+i)
  hashes.append(hashlib.sha256(display).hexdigest())
 UI_hashes.append(hashes)
 page=(share/f'usb-main-page-{epoch}.bin').read_bytes();assert len(page)==768000
 assert b''.join(page[((y+60)*800+100)*2:((y+60)*800+700)*2] for y in range(360))==display
 assert len(set(struct.unpack('<44800H',page[424*1600:])))>8;page_hashes.append(hashlib.sha256(page).hexdigest())
 d=raw(f'usb-main-decode-ms-{epoch}.bin');c=raw(f'usb-main-convert-ms-{epoch}.bin');assert all(x>0 for x in d[:6+live]+c[:6]) and not any(d[6+live:]) and not any(c[6:]);native_decode.append(d[:6+live]);native_convert.append(c[:6])
 if live:assert (share/'usb-main-held-3.bin').read_bytes()==expected[:576000] and not (share/'usb-main-decoded-3-7.bin').exists()
 else:assert not (share/f'usb-main-held-{epoch}.bin').exists()
assert 'main_video_after_stop();usb_service_after_stop();' in receiver_source
assert 'main_video_record[30]=1' in receiver_source and 'session.screen.error==CP_SCREEN_CLOSED||!session.screen.prepared' in receiver_source
assert 'main_decoder.ready&&session.screen.stream.protocol.ready&&rtsp.active&&session.timing.clock.synced' in receiver_source
(BUILD/'main-page-readback.bmp').write_bytes(bitmap(page))
