"""Compose the live phone peer without weakening the enrollment checks."""
def compose(text):
 text=text.replace('endpoint_errors=[];', 'endpoint_counts.update(screenSetups=0,screenTeardowns=0,invalidMedia=0,screenConnections=0,screenClosed=0,screenFrames=0,heldFrames=0);endpoint_errors=[];')
 text=text.replace("elif status==200:endpoint_counts['options']+=1", """elif number==meta['screenSetupSeq']:
     assert status==200 and plistlib.loads(body)==dict(streams=[dict(type=110,dataPort=45400)]);endpoint_counts['screenSetups']+=1
    elif number==meta['screenTeardownSeq']:
     assert status==200 and not body;endpoint_counts['screenTeardowns']+=1
    elif status==400:endpoint_counts['invalidMedia']+=1
    elif status==200:endpoint_counts['options']+=1""")
 old="send((share/f'channel-send-{epoch}-{info_seq+1}.bin').read_bytes());c.shutdown(socket.SHUT_WR);response(info_seq+1,True);response(info_seq+2,True);assert not buffer and c.recv(1)==b''"
 new="""send((share/f'channel-send-{epoch}-{info_seq+1}.bin').read_bytes());response(info_seq+1,True);response(info_seq+2,True)
   write_key=hkdf(b'Control-Salt',b'Control-Write-Encryption-Key')
   def encrypted_send(seq,nonce):
    p=requests[seq-1];header=struct.pack('<H',len(p));send(header+ChaCha20Poly1305(write_key).encrypt(b'\\0'*4+struct.pack('<Q',nonce),p,header))
   encrypted_send(meta['screenSetupSeq'],2);response(meta['screenSetupSeq'],True)
   media=socket.socket(socket.AF_INET6,socket.SOCK_STREAM);media.settimeout(15);media.bind(('fe80::1',0,0,index));media.connect((descriptor['address'],45400,0,index));endpoint_counts['screenConnections']+=1
   try:
    assets=share/'screen-fixture';key=hkdf(('DataStream-Salt'+str(70+epoch)).encode(),b'DataStream-Output-Encryption-Key');config=(assets/'config.expected').read_bytes()
    def packet(body,kind):
     h=bytearray(128);struct.pack_into('<I',h,0,len(body));h[4]=kind;return bytes(h)+body
    stream=packet(struct.pack('>I',len(config)+8)+b'avcC'+config,1)
    for frame in range(7 if epoch==3 else 6):
     body=(assets/f'frame-{frame%6+1}.expected').read_bytes();h=bytearray(128);struct.pack_into('<I',h,0,len(body)+16);stream+=bytes(h)+ChaCha20Poly1305(key).encrypt(b'\\0'*4+struct.pack('<Q',frame),body,bytes(h))
    atomic(f'usb-screen-wire-{epoch}.bin',stream);pos=0;fragment=0
    while pos<len(stream):
     n=[1,2,7,511,4093,19][fragment%6];media.sendall(stream[pos:pos+n]);pos+=n;fragment+=1
    endpoint_counts['screenFrames']+=6
    if epoch!=3:
     media.shutdown(socket.SHUT_WR);assert media.recv(1)==b'';encrypted_send(meta['screenTeardownSeq'],3);c.shutdown(socket.SHUT_WR);response(meta['screenTeardownSeq'],True);assert not buffer and c.recv(1)==b''
    else:
     deadline=time.monotonic()+60
     while not (share/'usb-screen-held-3.bin').exists():
      if endpoint_stop.wait(.01):return
      assert time.monotonic()<deadline
     endpoint_counts['heldFrames']+=1;atomic('usb-screen-unplug-ready-3.bin',b'held');atomic('projection-client-done-3.bin',struct.pack('<3I',0x53435a41,1,3))
     while not (share/'receiver-closed-3.bin').exists():
      if endpoint_stop.wait(.01):return
      assert time.monotonic()<deadline
   finally:media.close();endpoint_counts['screenClosed']+=1"""
 assert text.count(old)==1
 return text.replace(old,new)
