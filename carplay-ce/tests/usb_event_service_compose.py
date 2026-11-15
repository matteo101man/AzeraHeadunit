"""Compose the production event dispatcher into the resident USB fixture."""
from build_usb_session_peer import compose as session_peer

def driver(s,here,expand,pin):
 production='\n'.join(expand(here/n) for n in ['event-message.c','event-service.c']);s=s.replace('typedef uint32_t U32;',production+'\ntypedef uint32_t U32;',1)
 helper=here/'tests/ce-usb-event-service-helper.c';pin(helper)
 start=s.index('  if(session.event.active&&session.event.cipher.rx_ready)');end=s.index('  if(session.screen.error==CP_SCREEN_CLOSED)',start);s=s[:start]+s[end:]
 anchor='static int screen_pump(void)';s=s.replace(anchor,helper.read_text()+'\n'+anchor,1)
 s=s.replace('if(session.bound||session.closing){','if(!usb_service_pump())return 0;\n if(session.bound||session.closing){',1)
 s=s.replace('static void screen_before_stop(void){','static void screen_before_stop(void){usb_service_before_stop();',1)
 s=s.replace('static void screen_after_stop(void){','static void screen_after_stop(void){usb_service_after_stop();',1)
 s=s.replace('session_record[15]=session.event.cipher.rx_ready;','session_record[15]=event_service.active&&event_service.message.bytes==21;',1)
 s=s.replace('fixture_zero(session_record,sizeof session_record);','fixture_zero(service_record,sizeof service_record);service_started=service_queued=request_count=response_count=0;service_record[0]=0x45555a41;service_record[1]=epoch;fixture_zero(session_record,sizeof session_record);',1)
 anchor='save_cycle(L("\\\\DiskB\\\\usb-session-state-"),session_record);';assert s.count(anchor)==1;s=s.replace(anchor,anchor+'save_cycle(L("\\\\DiskB\\\\usb-service-state-"),service_record);')
 return s

def peer(text):
 text=session_peer(text)
 start=text.index("   event_wire=b''.join(event_record(");end=text.index('   deadline=time.monotonic()+30',start)
 text=text[:start]+'''   output_nonce=0
   def event_recv(n):
    p=bytearray()
    while len(p)<n:
     part=event.recv(n-len(p));assert part;p.extend(part)
    return bytes(p)
   def event_plain():
    nonlocal output_nonce
    h=event_recv(2);body=event_recv(int.from_bytes(h,'little')+16);plain=ChaCha20Poly1305(event_write_key).decrypt(bytes(4)+struct.pack('<Q',output_nonce),body,h);output_nonce+=1;atomic(f'usb-service-output-{epoch}-{output_nonce}.wire',h+body);return plain
   for i in [1,2]:assert event_plain()==(share/f'usb-service-command-{epoch}-{i}.expected').read_bytes()
   r1=(share/f'usb-service-reply-{epoch}-1.bin').read_bytes();r2=(share/f'usb-service-reply-{epoch}-2.bin').read_bytes();q1=(share/'usb-event-request-1.bin').read_bytes();q2=(share/'usb-event-request-2.bin').read_bytes();unknown=(share/'usb-service-unsolicited.bin').read_bytes()
   event_wire=b''.join(event_record(p,i) for i,p in enumerate([r2+q1,r1[:19],r1[19:]+q2,unknown]));atomic(f'usb-event-input-wire-{epoch}.bin',event_wire)
   for at in range(0,len(event_wire),7):event.sendall(event_wire[at:at+7])
   for i in [1,2]:assert event_plain()==(share/f'usb-event-response-{i}.expected').read_bytes();endpoint_counts['eventReplies']+=1
''' +text[end:]
 old="held=event_record((share/'usb-event-request-3.bin').read_bytes(),2);";assert text.count(old)==1
 return text.replace(old,"assert event_plain()==(share/'usb-service-command-3-3.expected').read_bytes()\n     held=event_record((share/'usb-event-request-3.bin').read_bytes()[:21],4);")
