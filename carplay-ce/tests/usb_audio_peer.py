"""Negotiate and send PCM on the same real IPv6 link as video and touch."""
def peer(s):
 def change(a,b):
  nonlocal s
  assert s.count(a)==1,(a,s.count(a));s=s.replace(a,b)
 change("elif number==meta['screenSetupSeq']:","elif number==meta['audioSetupSeq']:\n     assert status==200 and plistlib.loads(body)==dict(streams=[dict(type=100,dataPort=45500,controlPort=45501,streamConnectionID=meta['audioStreamID'])])\n    elif number==meta['screenSetupSeq']:")
 anchor='   media=socket.socket'
 change(anchor,"""   deadline=time.monotonic()+30
   atomic(f'usb-audio-grant-request-{epoch}.bin',b'lab-only')
   while not (share/f'usb-audio-authority-{epoch}.bin').exists():
    if endpoint_stop.wait(.01):return
    assert time.monotonic()<deadline
   encrypted_send(meta['audioSetupSeq'],5);response(meta['audioSetupSeq'],True)
   audio=socket.socket(socket.AF_INET6,socket.SOCK_DGRAM);audio.bind(('fe80::1',0,0,index));audio_key=hkdf(('DataStream-Salt'+str(meta['audioStreamID'])).encode(),b'DataStream-Output-Encryption-Key')
   audio_count=0
   def audio_send():
    nonlocal audio_count
    pcm=struct.pack('>'+'h'*704,*[((j+audio_count*7)%129)-64 for j in range(704)])
    h=struct.pack('>BBHII',0x80,100,audio_count,audio_count*352,0)
    p=h+ChaCha20Poly1305(audio_key).encrypt(bytes(4)+struct.pack('<Q',audio_count),pcm,h[4:])+struct.pack('<Q',audio_count)
    atomic(f'usb-audio-packet-{epoch}-{audio_count}.bin',p);audio.sendto(p,(descriptor['address'],45500,0,index));audio_count+=1
    deadline=time.monotonic()+20
    while not (share/f'usb-audio-written-{epoch}-{audio_count}.bin').exists():
     if endpoint_stop.wait(.01):return
     assert time.monotonic()<deadline
    assert (share/f'usb-audio-written-{epoch}-{audio_count}.bin').read_bytes()==struct.pack('<'+'h'*704,*[((j+(audio_count-1)*7)%129)-64 for j in range(704)])
"""+anchor)
 change('    for number,part in enumerate(parts):\n', '    for number,part in enumerate(parts):\n     if 1<=number<=6:audio_send();audio_send()\n')
 change("encrypted_send(meta['screenTeardownSeq'],5)","encrypted_send(meta['screenTeardownSeq'],6)")
 change("encrypted_send(meta['fullTeardownSeq'],6)","encrypted_send(meta['fullTeardownSeq'],7)")
 change("finally:media.close();", "finally:audio.close();media.close();")
 return s
