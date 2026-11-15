"""Compose lab consumers around the unchanged production event service."""
from session_native_peer import compose as session_peer
def native(text,production,helper):
 text=text.replace('/* @NETWORK_HELPERS@ */',production+'\n/* @NETWORK_HELPERS@ */',1)
 start=text.index('static uint32_t event_output(void)');end=text.index('static uint32_t screen_output(void)',start);text=text[:start]+helper+'\n'+text[end:]
 old='if(session.event.active&&session.event.cipher.rx_ready&&!event_output())';assert text.count(old)==1;text=text.replace(old,'if(!service_pump())')
 text=text.replace('info[15]=event_retired()','info[15]=service_erased()&&event_retired()',1)
 text=text.replace('finish:cp_channel_ip6_stop(&control);','finish:service_finish();cp_channel_ip6_stop(&control);',1)
 return text
def peer(text):
 text=session_peer(text)
 start=text.index("  er=hkdf(b'Events-Salt'");end=text.index('  # Control, event and screen listeners',start)
 replacement="""  er=hkdf(b'Events-Salt',b'Events-Read-Encryption-Key');ew=hkdf(b'Events-Salt',b'Events-Write-Encryption-Key');event_nonce=0
  def event_record(p,nonce):
   h=struct.pack('<H',len(p));return h+ChaCha20Poly1305(er).encrypt(bytes(4)+struct.pack('<Q',nonce),p,h)
  def event_read(n):
   p=bytearray()
   while len(p)<n:
    chunk=event.recv(n-len(p));assert chunk;p.extend(chunk)
   return bytes(p)
  def event_plain():
   nonlocal event_nonce
   h=event_read(2);body=event_read(int.from_bytes(h,'little')+16);p=ChaCha20Poly1305(ew).decrypt(bytes(4)+struct.pack('<Q',event_nonce),body,h);event_nonce+=1;atomic(f'service-output-{event_nonce}.wire',h+body);return p
  for i in [1,2]:assert event_plain()==(share/f'service-command-{i}.expected').read_bytes()
  r2=(share/'service-phone-response-2.bin').read_bytes();r1=(share/'service-phone-response-1.bin').read_bytes();q1=(share/'service-phone-request-1.bin').read_bytes();q2=(share/'service-phone-request-2.bin').read_bytes();unknown=(share/'service-unsolicited.bin').read_bytes()
  chunks=[r2+q1,r1[:19],r1[19:]+q2,unknown];wire=b''.join(event_record(p,i) for i,p in enumerate(chunks));atomic('service-input-wire.bin',wire)
  for at in range(0,len(wire),7):event.sendall(wire[at:at+7])
  for i in [1,2]:assert event_plain()==(share/f'service-phone-ack-{i}.expected').read_bytes();counts['eventReplies']+=1
"""
 text=text[:start]+replacement+text[end:]
 old="held=event_record((share/'event-request-3.bin').read_bytes(),2);atomic('event-held-wire.bin',held);event.sendall(held);deadline=time.monotonic()+30"
 new="""assert event_plain()==(share/'service-command-3.expected').read_bytes()
  held=event_record((share/'service-partial-request.bin').read_bytes()[:21],4);atomic('event-held-wire.bin',held);event.sendall(held);deadline=time.monotonic()+30"""
 assert text.count(old)==1;return text.replace(old,new)
