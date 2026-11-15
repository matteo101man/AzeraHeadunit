"""Extend the independent live USB phone with initial SETUP/timing/events."""
from build_usb_screen_peer import compose as screen_peer
def compose(text):
 text=screen_peer(text)
 text=text.replace('endpoint_errors=[];', 'endpoint_counts.update(initialSetups=0,fullTeardowns=0,eventConnections=0,eventClosed=0,eventReplies=0,heldEvents=0);endpoint_errors=[];')
 text=text.replace('global endpoint_socket','global endpoint_socket,current_epoch')
 text=text.replace("meta=vector_meta['epochs'][epoch-1];", "current_epoch=epoch;meta=vector_meta['epochs'][epoch-1];")
 text=text.replace("elif number==meta['screenSetupSeq']:","""elif number==meta['initialSetupSeq']:
     assert status==200 and plistlib.loads(body)==dict(timingPort=45401,eventPort=45403,enabledFeatures=[]);endpoint_counts['initialSetups']+=1
    elif number==meta['fullTeardownSeq']:
     assert status==200 and not body;endpoint_counts['fullTeardowns']+=1
    elif number==meta['screenSetupSeq']:""")
 old="encrypted_send(meta['screenSetupSeq'],2);response(meta['screenSetupSeq'],True)"
 new="""encrypted_send(meta['initialSetupSeq'],2);initial=plistlib.loads(response(meta['initialSetupSeq'],True));encrypted_send(meta['screenSetupSeq'],3);response(meta['screenSetupSeq'],True)
   event=socket.socket(socket.AF_INET6,socket.SOCK_STREAM);event.settimeout(15);event.bind(('fe80::1',0,0,index));event.connect((descriptor['address'],initial['eventPort'],0,index));endpoint_counts['eventConnections']+=1
   event_read_key=hkdf(b'Events-Salt',b'Events-Read-Encryption-Key');event_write_key=hkdf(b'Events-Salt',b'Events-Write-Encryption-Key')
   def event_record(p,nonce):
    h=struct.pack('<H',len(p));return h+ChaCha20Poly1305(event_read_key).encrypt(bytes(4)+struct.pack('<Q',nonce),p,h)
   event_wire=b''.join(event_record((share/f'usb-event-request-{i}.bin').read_bytes(),i-1) for i in [1,2]);atomic(f'usb-event-input-wire-{epoch}.bin',event_wire)
   for at in range(0,len(event_wire),7):event.sendall(event_wire[at:at+7])
   def event_recv(n):
    p=bytearray()
    while len(p)<n:
     part=event.recv(n-len(p));assert part;p.extend(part)
    return bytes(p)
   for i in [1,2]:
    h=event_recv(2);body=event_recv(int.from_bytes(h,'little')+16);plain=ChaCha20Poly1305(event_write_key).decrypt(bytes(4)+struct.pack('<Q',i-1),body,h);assert plain==(share/f'usb-event-response-{i}.expected').read_bytes();atomic(f'usb-event-response-wire-{epoch}-{i}.bin',h+body);endpoint_counts['eventReplies']+=1
   deadline=time.monotonic()+30
   while not (share/f'usb-session-synced-{epoch}.bin').exists():
    if endpoint_stop.wait(.01):return
    assert time.monotonic()<deadline"""
 assert text.count(old)==1;text=text.replace(old,new)
 old="media.shutdown(socket.SHUT_WR);assert media.recv(1)==b'';encrypted_send(meta['screenTeardownSeq'],3);c.shutdown(socket.SHUT_WR);response(meta['screenTeardownSeq'],True);assert not buffer and c.recv(1)==b''"
 new="""media.shutdown(socket.SHUT_WR);assert media.recv(1)==b'';encrypted_send(meta['screenTeardownSeq'],4);response(meta['screenTeardownSeq'],True);encrypted_send(meta['fullTeardownSeq'],5);response(meta['fullTeardownSeq'],True)
     try:assert event.recv(1)==b''
     except ConnectionResetError:pass
     c.shutdown(socket.SHUT_WR);assert not buffer and c.recv(1)==b''"""
 assert text.count(old)==1;text=text.replace(old,new)
 anchor="endpoint_counts['heldFrames']+=1;";assert text.count(anchor)==1
 text=text.replace(anchor,"""held=event_record((share/'usb-event-request-3.bin').read_bytes(),2);atomic('usb-event-held-wire-3.bin',held);event.sendall(held)
     while not (share/'usb-event-held-3.bin').exists():
      if endpoint_stop.wait(.01):return
      assert time.monotonic()<deadline
     endpoint_counts['heldEvents']+=1;"""+anchor)
 text=text.replace("finally:media.close();endpoint_counts['screenClosed']+=1", "finally:media.close();endpoint_counts['screenClosed']+=1;event.close();endpoint_counts['eventClosed']+=1")
 anchor='connections={};tx=rx=request=0;';assert text.count(anchor)==1
 text=text.replace(anchor,"timing_socket=socket.socket(socket.AF_INET6,socket.SOCK_DGRAM);timing_socket.bind(('fe80::1',45402,0,index));current_epoch=0;timing_stats=dict(replies=0,wire=[])\n"+anchor)
 text=text.replace('[tap,listener,*connections]','[tap,listener,timing_socket,*connections]')
 anchor='  if listener in readable:';assert text.count(anchor)==1
 text=text.replace(anchor,"""  if timing_socket in readable:
   p,address=timing_socket.recvfrom(2048);assert address[0].lower()=='fe80::a0:b0ff:fec0:d0e0' and address[1]==45401 and len(p)==32 and p[:4]==bytes.fromhex('80d20007');origin=int.from_bytes(p[24:32],'big');stamp=origin+5*(1<<32)+(1<<32)//50;reply=struct.pack('>BBHIQQQ',128,211,7,0,origin,stamp,stamp);timing_socket.sendto(reply,address);timing_stats['replies']+=1;timing_stats['wire'].append(dict(epoch=current_epoch,request=p.hex(),response=reply.hex()))
"""+anchor)
 text=text.replace('listener.close();os.close(tap)','timing_socket.close();listener.close();os.close(tap)').replace('endpointClients=endpoint_counts,endpointErrors=', 'timing=timing_stats,endpointClients=endpoint_counts,endpointErrors=')
 return text
