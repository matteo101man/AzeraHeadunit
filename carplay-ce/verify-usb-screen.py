"""Retain the independent host/USB proofs and verify the added live screen path."""
from pathlib import Path
HERE=Path(__file__).resolve().parent
base=(HERE/'verify-host-usb.py').read_text()
exec(compile(base[:base.rindex('exec(compile(source')],str(Path(__file__)),'exec'))
source=source.replace("build/host-usb-native-tests","build/usb-screen-native-tests")
source=source.replace("proof['nativeRTSPRequests']==24","proof['nativeRTSPRequests']==29").replace("proof['encryptedRTSPRequests']==9","proof['encryptedRTSPRequests']==14")
source=source.replace("vm['requests']==24 and vm['requestBytes']==2369 and vm['responseBytes']==3928", "vm['requests']==29 and vm['requestBytes']==sum(e['requestBytes'] for e in vm['epochs']) and vm['responseBytes']==sum(e['responseBytes'] for e in vm['epochs'])")
source=source.replace("vm['encryptedRequests']==9","vm['encryptedRequests']==14")
source=source.replace('n=10 if epoch==1 else 7',"n=proof['vectors']['epochs'][epoch-1]['requests']")
source=source.replace('[n,n,1,1,1,1,1]','[n,n,int(epoch!=3),int(epoch!=3),1,1,int(epoch!=3)]')
source=source.replace('[1,1,1,1301 if epoch==1 else 534,1912 if epoch==1 else 1008,1,1,1,epoch]',"[1,1,1,proof['vectors']['epochs'][epoch-1]['requestBytes'],proof['vectors']['epochs'][epoch-1]['responseBytes'],1,1,int(epoch!=3),epoch]")
source=source.replace('(1912 if epoch==1 else 1008)',"proof['vectors']['epochs'][epoch-1]['responseBytes']")
source=source.replace('sent=2369,received=3928','sent=vm[\'requestBytes\'],received=vm[\'responseBytes\']').replace('requests=24,options=6','requests=29,options=6')
source=source.replace('statuses=[200,470,200,200,200,200,200,200,500,200]+[200,470,200,200,200,500,200]*2',"statuses=sum([e['statuses'] for e in vm['epochs']],[])")
source=source.replace('encryptedRequests=9,unavailableMedia=3','encryptedRequests=14,unavailableMedia=0,screenSetups=3,screenTeardowns=2,invalidMedia=3,screenConnections=3,screenClosed=3,screenFrames=18,heldFrames=1')
source=source.replace('for nonce in range(3):',"for nonce in range(proof['vectors']['epochs'][epoch-1]['requests']-info_seq+1):")
source=source.replace('encryptedRTSPRequests=9,RTSPRequests=24,RTSPRequestBytes=2369,RTSPResponseBytes=3928',"encryptedRTSPRequests=14,RTSPRequests=29,RTSPRequestBytes=vm['requestBytes'],RTSPResponseBytes=vm['responseBytes']")
anchor='report=dict(passed=True,';assert source.count(anchor)==1
checks=r'''
from screen_native_vectors import avcc_nals,pixels
assert proof['nativeUSBScreenReceiverTested'] and proof['heldFrameUnplugTested']
video=vm['video'];assets=share/'screen-fixture';assert video==json.loads((assets/'screen-vectors.json').read_text())
assert sha(Path(video['ffmpeg']))==video['ffmpegSHA256']
for epoch in [1,2,3]:
 record=raw(f'usb-screen-state-{epoch}.bin');assert record==proof['screenRecords'][epoch-1];live=int(epoch==3)
 assert record[:7]==[0x55565a41,1,epoch,1,1,6,1] and record[8]==96586
 assert record[9:16]==[1-live,live,live,live,live,live,live] and record[16:22]==[1]*6
 assert record[22:25]==[23872 if live else 0,0,1] and record[25]==(7 if live else 0) and not any(record[26:])
 pv=vm['epochs'][epoch-1]['pvStart'];m2=decode(parse_rtsp((share/f'channel-expected-{epoch}-{pv}.bin').read_bytes()))
 client=x25519.X25519PrivateKey.from_private_bytes(bytes(101+i+epoch for i in range(32)));shared=client.exchange(x25519.X25519PublicKey.from_public_bytes(m2[3]));key=hkdf(shared,('DataStream-Salt'+str(70+epoch)).encode(),b'DataStream-Output-Encryption-Key')
 wire=(share/f'usb-screen-wire-{epoch}.bin').read_bytes();at=counter=config=0;nals=[]
 assert record[7]==len(wire)
 while at<len(wire):
  h=wire[at:at+128];assert len(h)==128;size=int.from_bytes(h[:4],'little');body=wire[at+128:at+128+size];assert len(body)==size;at+=128+size
  if h[4]==1:
   assert not config and body[4:8]==b'avcC' and int.from_bytes(body[:4],'big')==len(body)
   assert body[8:]==(share/f'usb-screen-config-{epoch}.bin').read_bytes()==(assets/'config.expected').read_bytes();config+=1
  else:
   assert h[4]==0;plain=ChaCha20Poly1305(key).decrypt(bytes(4)+struct.pack('<Q',counter),body,h);counter+=1
   assert plain==(assets/f'frame-{(counter-1)%6+1}.expected').read_bytes()
   if counter<=6:
    assert plain==(share/f'usb-screen-frame-{epoch}-{counter}.bin').read_bytes();nals+=avcc_nals(plain)
   else:assert epoch==3 and counter==7 and not (share/'usb-screen-frame-3-7.bin').exists()
 assert counter==6+live and config==1 and at==len(wire)
 reconstructed=share/f'usb-screen-received-{epoch}.h264';reconstructed.write_bytes(b''.join(b'\0\0\0\1'+nal for nal in nals))
 decoded=pixels(video['ffmpeg'],reconstructed);assert len(decoded)==video['decodedBytes']==3456000 and hashlib.sha256(decoded).hexdigest()==video['decodedSHA256']
 assert plistlib.loads(parse_rtsp((share/f"channel-expected-{epoch}-{vm['epochs'][epoch-1]['screenSetupSeq']}.bin").read_bytes()))==dict(streams=[dict(type=110,dataPort=45400)])
assert (share/'usb-screen-held-3.bin').stat().st_size==4 and (share/'usb-screen-unplug-ready-3.bin').read_bytes()==b'held'
assert 'screen_before_stop();cp_channel_ip6_stop(&rtsp);screen_after_stop();' in receiver_source
assert 'cp_screen_setup_bind(&screen,&rtsp.protocol,epoch,&media_cfg)' in receiver_source
assert 'if(epoch==3&&screen_ready&&GetFileAttributesW' in receiver_source
assert 'while not (share/\'receiver-closed-3.bin\').exists()' in phone_source
'''
source=source.replace(anchor,checks+'\n'+anchor)
source=source.replace("(BUILD/'checkpoint.json').write_text", "report.update(nativeUSBScreenReceiverTested=True,screenConnections=3,screenSetups=3,explicitScreenTeardowns=2,authenticatedFramesDelivered=18,authenticatedFrameHeldAtUnplug=True,screenAndControlLiveBeforeThirdUnplug=True,screenKeysBuffersAndHandlesRetired=True,hostDecodedPixelsMatched=True,decodedPixelSHA256=video['decodedSHA256'],CEVideoDecoderTested=False,actualMFiTested=False,physicalPhoneTested=False,scope=proof['scope'])\n(BUILD/'checkpoint.json').write_text")
exec(compile(source,str(Path(__file__)),'exec'))
