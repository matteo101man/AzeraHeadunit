"""Compose the independent verified phone with timing/event exchanges."""
def compose(text):
 text=text.replace('screen_socket=None','screen_socket=None;event_socket=None',1).replace('global active,screen_socket','global active,screen_socket,event_socket')
 text=text.replace("screenEOF=False,framesToLinux", "screenEOF=False,eventReplies=0,eventEOF=False,timingReplies=0,timing=[],framesToLinux")
 text=text.replace('screen-setup-ready.bin','session-setup-ready.bin').replace('screen-setup-client-done.bin','session-setup-client-done.bin')
 old="descriptor=plistlib.loads(rpc(3));assert descriptor==dict(streams=[dict(type=110,dataPort=45400)])"
 new="""assert rpc(3)==b'';initial=plistlib.loads(rpc(4));assert initial==dict(timingPort=45401,eventPort=45403,enabledFeatures=[])
  assert rpc(5)==b'';descriptor=plistlib.loads(rpc(6));assert descriptor==dict(streams=[dict(type=110,dataPort=45400)])
  event=socket.socket(socket.AF_INET6,socket.SOCK_STREAM);event_socket=event;event.settimeout(20);event.bind(('fe80::1',0,0,index));event.connect(('fe80::a0:b0ff:fec0:d0e0',initial['eventPort'],0,index));counts['connections']+=1
  er=hkdf(b'Events-Salt',b'Events-Read-Encryption-Key');ew=hkdf(b'Events-Salt',b'Events-Write-Encryption-Key')
  def event_record(p,nonce):
   h=struct.pack('<H',len(p));return h+ChaCha20Poly1305(er).encrypt(bytes(4)+struct.pack('<Q',nonce),p,h)
  event_wire=b''.join(event_record((share/f'event-request-{i}.bin').read_bytes(),i-1) for i in [1,2]);atomic('event-input-wire.bin',event_wire)
  for at in range(0,len(event_wire),7):event.sendall(event_wire[at:at+7])
  def event_read(n):
   p=bytearray()
   while len(p)<n:
    chunk=event.recv(n-len(p));assert chunk;p.extend(chunk)
   return bytes(p)
  for i in [1,2]:
   h=event_read(2);body=event_read(int.from_bytes(h,'little')+16);plain=ChaCha20Poly1305(ew).decrypt(bytes(4)+struct.pack('<Q',i-1),body,h);assert plain==(share/f'event-response-{i}.expected').read_bytes();atomic(f'event-response-{i}.wire',h+body);counts['eventReplies']+=1
  # Control, event and screen listeners coexist before event/video connects.
"""
 assert text.count(old)==1;text=text.replace(old,new)
 old='for seq in range(4,9):rpc(seq)'
 new="""deadline=time.monotonic()+15
  while counts['timingReplies']<3:
   if stop.wait(.01):return
   assert time.monotonic()<deadline
  assert rpc(7)==b''
  held=event_record((share/'event-request-3.bin').read_bytes(),2);atomic('event-held-wire.bin',held);event.sendall(held);deadline=time.monotonic()+30
  while not (share/'session-event-held.bin').exists():
   if stop.wait(.01):return
   assert time.monotonic()<deadline
  assert rpc(8)==b''
  try:assert event.recv(1)==b''
  except ConnectionResetError:pass
  counts['eventEOF']=True;event.close();event_socket=None;counts['closed']+=1"""
 assert text.count(old)==1;text=text.replace(old,new)
 text=text.replace('if active is not None:active.close();active=None','if event_socket is not None:event_socket.close();event_socket=None\n  if active is not None:active.close();active=None')
 anchor="thread=threading.Thread(target=client);";assert text.count(anchor)==1
 text=text.replace(anchor,"udp=socket.socket(socket.AF_INET6,socket.SOCK_DGRAM);udp.bind(('fe80::1',45402,0,index))\n"+anchor)
 text=text.replace('select.select([tap],[],[],.001)','select.select([tap,udp],[],[],.001)').replace('if readable:\n   data=os.read(tap','if tap in readable:\n   data=os.read(tap')
 anchor='except Exception as exc:error=repr(exc)';assert text.count(anchor)==1
 text=text.replace(anchor,"""  if udp in readable:
   packet,address=udp.recvfrom(2048);assert address[0].lower()=='fe80::a0:b0ff:fec0:d0e0' and address[1]==45401 and len(packet)==32 and packet[:4]==b'\\x80\\xd2\\0\\7';t1=int.from_bytes(packet[24:32],'big');t=t1+5*(1<<32)+(1<<32)//50;reply=struct.pack('>BBHIQQQ',128,211,7,0,t1,t,t);udp.sendto(reply,address);counts['timingReplies']+=1;counts['timing'].append(dict(request=packet.hex(),response=reply.hex()))
"""+anchor)
 text=text.replace('thread.join(timeout=5);os.close(tap)','thread.join(timeout=5);udp.close();os.close(tap)')
 return text
