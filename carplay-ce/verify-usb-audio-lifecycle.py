"""Independently audit native queued audio loss and detach over the real USB link."""
from pathlib import Path
parent=Path(__file__).with_name('verify-usb-phone-preview.py');text=parent.read_text()
exec(compile(text[:text.rindex('exec(compile(source')],str(parent),'exec'))
source=source.replace('build/usb-phone-preview-tests','build/usb-audio-lifecycle-tests').replace('r[10]==13+2*live','r[10]==14+live')
anchor=" assert at==len(wire) and len(list(share.glob(f'usb-service-output-{epoch}-*.wire')))==16+2*live and r[9]==outbound"
assert source.count(anchor)==1
extra=""" inbound_audio=0
 if not live:
  incoming=(share/f'usb-audio-loss-incoming-{epoch}.wire').read_bytes();inbound_audio=len(incoming);plain=event_decrypt(er,incoming,13)
  assert plain==(share/f'usb-audio-loss-{epoch}.request').read_bytes()==(share/f'usb-audio-loss-observed-{epoch}.bin').read_bytes()
  line,fields,body=message(plain);assert line==b'POST /command RTSP/1.0' and int(fields[b'cseq'])==9100+epoch
  assert fields[b'content-type']==b'application/x-apple-binary-plist' and plistlib.loads(body)==dict(type='modesChanged',params=dict(resources=[dict(resourceID=2,entity=2,permanentEntity=1)]))
  answer=(share/f'usb-service-output-{epoch}-17.wire').read_bytes();outbound+=len(answer);assert event_decrypt(ew,answer,16)==(share/f'usb-audio-loss-{epoch}.reply').read_bytes()
  loss=raw(f'usb-audio-loss-retired-{epoch}.bin');assert loss[21]>=1 and loss[22:25]==[1,1,1] and loss[26]==1
"""
source=source.replace(anchor,extra+anchor.replace('==16+2*live','==17+live'))
anchor="else:assert r[8]==len(wire)+inbound_touch+inbound_transfer+inbound_admission and"
assert source.count(anchor)==1
source=source.replace(anchor,"else:assert r[8]==len(wire)+inbound_touch+inbound_transfer+inbound_admission+inbound_audio and")
source=source.replace("raw(f'usb-audio-live-{e}.bin')","raw(f'usb-audio-lifecycle-{e}.bin')").replace("(share/f'usb-audio-live-{e}.bin')","(share/f'usb-audio-lifecycle-{e}.bin')")
start=source.index('samples=0\nfor e in [1,2,3]:');end=source.index("assert combined['hostAudioPreopenOptIn']",start)
source=source[:start]+"""samples=0;native_samples=0;submitted_packets=0
for e in [1,2,3]:
 audio=list(struct.unpack('<32I',(share/f'usb-audio-lifecycle-{e}.bin').read_bytes()));count=audio[7];submitted_packets+=count
 assert audio==proof['audioLiveRecords'][e-1] and audio[:7]==[0x4c415a41,1,e,1,1,1,4] and 14<=count<=16 and audio[8]==4+count and audio[9]==count
 assert audio[10]==(3 if e<3 else 0) and audio[11:14]==[0,1,1] and 1<=audio[21]<=4 and audio[22:25]==[1,1,1] and audio[26]==1 and audio[29]==int(e==3) and not any(audio[30:])
 assert 0<audio[20]<1500 and count<=audio[27]<=16
 if e<3:assert audio[25]==0
 else:assert count==16 and 1<=audio[25]<=4 and audio[27]==16
 meta=vm['epochs'][e-1];seq=meta['audioSetupSeq'];q=(share/f'channel-request-{e}-{seq}.bin').read_bytes();r=(share/f'channel-expected-{e}-{seq}.bin').read_bytes()
 assert plistlib.loads(parse_rtsp(q))==dict(streams=[dict(type=100,streamConnectionID=800+e,audioFormat=0x10,framesPerPacket=704,audioType='media')])
 assert plistlib.loads(parse_rtsp(r))==dict(streams=[dict(type=100,dataPort=45500,controlPort=45501,streamConnectionID=800+e)])
 client=x25519.X25519PrivateKey.from_private_bytes(bytes(101+i+e for i in range(32)));server=x25519.X25519PrivateKey.from_private_bytes(bytes(71+i+e*7 for i in range(32)));shared=client.exchange(server.public_key())
 key=HKDF(hashes.SHA512(),32,('DataStream-Salt'+str(800+e)).encode(),b'DataStream-Output-Encryption-Key').derive(shared)
 for packet in range(16):
  wire=(share/f'usb-audio-packet-{e}-{packet}.bin').read_bytes();assert len(wire)==1444 and struct.unpack('>BBHII',wire[:12])==(0x80,100,packet,packet*704,0)
  nonce=bytes(4)+struct.pack('<Q',packet);assert wire[-8:]==nonce[4:];plain=ChaCha20Poly1305(key).decrypt(nonce,wire[12:-8],wire[4:12]);expected=[((j+packet*7)%129)-64 for j in range(704)]
  assert list(struct.unpack('>704h',plain))==expected;samples+=704
  pcm_path=share/f'usb-audio-written-{e}-{packet+1}.bin'
  if packet<count:assert list(struct.unpack('<704h',pcm_path.read_bytes()))==expected;native_samples+=704
  else:assert not pcm_path.exists()
assert samples==33792 and 44<=submitted_packets<=48 and native_samples==submitted_packets*704
assert 'b->phase==3&&!b->done&&!(b->header.flags&1)' in guest_source and 'usb_audio_lifecycle_request(&usb_event_parser,p,v)' in guest_source
assert 'usb_audio_lifecycle_before_stop();screen_before_stop();' in guest_source
assert proof['pairedAudioWithdrawalOverUSB'] and proof['inFlightAudioAtUnplugTested']
"""+source[end:]
source=source.replace('negotiatedPCMPackets=36,nativeSignedSamplesVerified=samples','negotiatedPCMPackets=48,nativePCMPacketsSubmitted=submitted_packets,nativeSignedSamplesVerified=native_samples,wireSignedSamplesVerified=samples')
source=source.replace('inFlightAudioAtUnplugTested=False,actualAudioOwnershipWithdrawalOverUSBTested=False','inFlightAudioAtUnplugTested=True,actualAudioOwnershipWithdrawalOverUSBTested=True,screenAndRecordPreservedOnAudioLoss=True,localFactoryGrantPreservedOnPhoneWithdrawal=True,pendingNativeBuffersAtPhoneLoss=[r[21] for r in proof[\'audioLiveRecords\'][:2]],pendingNativeBuffersAtUnplug=proof[\'audioLiveRecords\'][2][25]')
source=source.replace("'cp_media_resources_request(&usb_media_resources,&usb_event_parser,p,v)'", "'cp_media_resources_request(&usb_media_resources,parser,p,v)'")
exec(compile(source,str(Path(__file__)),'exec'))
