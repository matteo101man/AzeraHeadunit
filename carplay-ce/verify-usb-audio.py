"""Replay actual USB control/event crypto, video/touch and negotiated PCM."""
from pathlib import Path
parent=Path(__file__).with_name('verify-usb-audio-host.py');text=parent.read_text()
exec(compile(text[:text.rindex('exec(compile(source')],str(parent),'exec'))
source=source.replace('build/usb-audio-host-tests','build/usb-audio-live-tests')
source=source.replace('build/usb-audio-host/build-validation.json','build/usb-audio-preopen-host/build-validation.json')
source=source.replace("['nativeRTSPRequests']==37","['nativeRTSPRequests']==40").replace("['encryptedRTSPRequests']==22","['encryptedRTSPRequests']==25").replace("vm['requests']==37","vm['requests']==40").replace("vm['encryptedRequests']==22","vm['encryptedRequests']==25").replace('requests=37,options=6','requests=40,options=6').replace('encryptedRequests=22,unavailableMedia','encryptedRequests=25,unavailableMedia').replace('encryptedRTSPRequests=22,RTSPRequests=37','encryptedRTSPRequests=25,RTSPRequests=40')
start=source.index("assert proof['combinedUSBAudioHostTested'] and not proof['audioExercisedInUSBRun']")
end=source.index("assert 'cp_audio_receiver_bind",start)
source=source[:start]+"""assert proof['combinedUSBAudioHostTested'] and proof['audioExercisedInUSBRun'] and proof['simultaneousUSBVideoTouchPCM']
assert proof['productionAudioReceiverBound'] and proof['explicitLabFactoryGrant'] and proof['microphoneGrantAbsent']
from cryptography.hazmat.primitives.asymmetric import x25519
from cryptography.hazmat.primitives.kdf.hkdf import HKDF
from cryptography.hazmat.primitives import hashes
samples=0
for e in [1,2,3]:
 audio=list(struct.unpack('<32I',(share/f'usb-audio-live-{e}.bin').read_bytes()))
 assert audio==proof['audioLiveRecords'][e-1] and audio[:8]==[0x4c415a41,1,e,1,1,1,4,12] and audio[8]>=4 and audio[9:14]==[12,0,0,1,1] and not any(audio[21:])
 assert 0<audio[20]<1500
 meta=vm['epochs'][e-1];seq=meta['audioSetupSeq'];q=(share/f'channel-request-{e}-{seq}.bin').read_bytes();r=(share/f'channel-expected-{e}-{seq}.bin').read_bytes()
 offer=plistlib.loads(parse_rtsp(q));reply=plistlib.loads(parse_rtsp(r))
 assert offer==dict(streams=[dict(type=100,streamConnectionID=800+e,audioFormat=0x800,framesPerPacket=352,audioType='media')])
 assert reply==dict(streams=[dict(type=100,dataPort=45500,controlPort=45501,streamConnectionID=800+e)])
 client=x25519.X25519PrivateKey.from_private_bytes(bytes(101+i+e for i in range(32)));server=x25519.X25519PrivateKey.from_private_bytes(bytes(71+i+e*7 for i in range(32)));shared=client.exchange(server.public_key())
 key=HKDF(hashes.SHA512(),32,('DataStream-Salt'+str(800+e)).encode(),b'DataStream-Output-Encryption-Key').derive(shared)
 for packet in range(12):
  wire=(share/f'usb-audio-packet-{e}-{packet}.bin').read_bytes();assert len(wire)==1444 and struct.unpack('>BBHII',wire[:12])==(0x80,100,packet,packet*352,0)
  nonce=bytes(4)+struct.pack('<Q',packet);assert wire[-8:]==nonce[4:]
  plain=ChaCha20Poly1305(key).decrypt(nonce,wire[12:-8],wire[4:12]);expected=[((j+packet*7)%129)-64 for j in range(704)]
  assert list(struct.unpack('>704h',plain))==expected
  actual=(share/f'usb-audio-written-{e}-{packet+1}.bin').read_bytes();assert list(struct.unpack('<704h',actual))==expected;samples+=704
assert samples==25344
assert combined['hostAudioPreopenOptIn'] and not combined['hostPreopenQueuesPCM'] and not combined['hostPreopenRaisesInterrupts']
from audio_dma_capture import verify as verify_capture
capture=verify_capture(share/'audio-dma-capture.bin');assert capture['passed'] and proof['postDriverDMACapturePassed'] and sha(share/'audio-dma-capture.bin')==proof['captureSHA256']
assert capture==json.loads((BUILD/'capture-validation.json').read_text()) and sha(BUILD/'capture-validation.json')==proof['captureProofSHA256']
console=(fixture/'boot.log').read_text(errors='replace')
assert console.index('[Azera-Audio-Host] preopen only')<console.index('[Azera-Audio-Clock]')
assert 'now-c->warm_at)>=1500' in guest_source and 'now-b->at)>=500' in guest_source
assert "audio.sendto(p,(descriptor['address'],45500,0,index))" in phone_source
assert 'usb_audio_wave_write' in guest_source and 'cp_audio_ce_wave_api.write(wave,header)' in guest_source
assert 'usb_audio_factory_lease=epoch' in guest_source and 'gm_factory_owners_absent()' in guest_source and 'Voice_Handler' in guest_source
"""+source[end:]
source=source.replace('audioExercisedInUSBRun=False,productionAudioReceiverBound=True,zeroFactoryGrantPreserved=True','audioExercisedInUSBRun=True,productionAudioReceiverBound=True,explicitLabFactoryGrant=True,microphoneGrantAbsent=True,simultaneousUSBVideoTouchPCM=True,negotiatedPCMPackets=36,nativeSignedSamplesVerified=samples')
anchor="(BUILD/'checkpoint.json').write_text";assert source.count(anchor)==1
source=source.replace(anchor,"report.update(postDriverDMACapturePassed=True,postDriverDMAReads=capture['dmaReads'],nativeDriverCallbacks=sum(r[8] for r in proof['audioLiveRecords']),warmupFirstCallbacksMs=[r[20] for r in proof['audioLiveRecords']],captureSHA256=proof['captureSHA256'],captureProofSHA256=proof['captureProofSHA256'],bootLogSHA256=sha(fixture/'boot.log'),hostSinkPreopenAttempted=True,inFlightAudioAtUnplugTested=False,actualAudioOwnershipWithdrawalOverUSBTested=False,audioFullFeatureComplete=False)\n"+anchor)
exec(compile(source,str(Path(__file__)),'exec'))
