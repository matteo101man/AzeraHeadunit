"""Independent protocol/artifact checks inserted into the complete USB verifier."""
assert proof['nativeUSBInitialSessionTested'] and proof['heldEventAndFrameUnplugTested'] and not proof['eventApplicationDispatchImplemented']
arm_hashes={}
for name,size in [('session-setup',203744),('event-ip6',151976),('timing-ip6',1736)]:
 p=HERE/'build'/f'{name}-tests/validation.json';j=json.loads(p.read_text());assert j['passed'] and j['compiledARM'] and j['groups']==10 and j['contextBytes']==size
 for n,h in j['sourceSHA256'].items():assert sha(ROOT/n)==h,n
 assert sha(p.parent/'harness.elf')==j['armSHA256'];arm_hashes[name]=sha(p)
assert len(proof['sessionRecords'])==3 and vm['initialSetups']==3 and vm['fullTeardowns']==2
initial=(share/'initial-reply.expected').read_bytes();assert plistlib.loads(initial)==dict(timingPort=45401,eventPort=45403,enabledFeatures=[])
assert sha(share/'initial-reply.expected')==json.loads((HERE/'build/session-setup-tests/validation.json').read_text())['initialReplySHA256']
def event_decrypt(key,wire,nonce):
 n=int.from_bytes(wire[:2],'little');assert len(wire)==n+18;return ChaCha20Poly1305(key).decrypt(bytes(4)+struct.pack('<Q',nonce),wire[2:],wire[:2])
for epoch in [1,2,3]:
 r=raw(f'usb-session-state-{epoch}.bin');assert r==proof['sessionRecords'][epoch-1];live=int(epoch==3)
 assert r[:8]==[0x55575a41,1,epoch,1,1,1,2,live] and r[10]==2+live and r[11]>=2 and r[12]>=2 and r[14:19]==[live]*5 and r[19:25]==[1]*6 and r[25:28]==[0,203744,0] and r[28:30]==[3*live,live] and not any(r[30:])
 assert (share/f'usb-session-synced-{epoch}.bin').read_bytes()==struct.pack('<I',epoch)
 item=vm['epochs'][epoch-1];initial_q=(share/f"channel-request-{epoch}-{item['initialSetupSeq']}.bin").read_bytes();assert plistlib.loads(initial_q.split(b'\r\n\r\n',1)[1])==dict(timingPort=45402,timingProtocol='NTP')
 assert parse_rtsp((share/f"channel-expected-{epoch}-{item['initialSetupSeq']}.bin").read_bytes())==initial
 pv=item['pvStart'];m2=decode(parse_rtsp((share/f'channel-expected-{epoch}-{pv}.bin').read_bytes()));client=x25519.X25519PrivateKey.from_private_bytes(bytes(101+i+epoch for i in range(32)));shared=client.exchange(x25519.X25519PublicKey.from_public_bytes(m2[3]));er=hkdf(shared,b'Events-Salt',b'Events-Read-Encryption-Key');ew=hkdf(shared,b'Events-Salt',b'Events-Write-Encryption-Key')
 assert len({er,ew,hkdf(shared,b'Control-Salt',b'Control-Read-Encryption-Key')})==3
 wire=(share/f'usb-event-input-wire-{epoch}.bin').read_bytes();at=0;outbound=0
 for i in [1,2]:
  n=int.from_bytes(wire[at:at+2],'little');plain=event_decrypt(er,wire[at:at+n+18],i-1);at+=n+18
  assert plain==(share/f'usb-event-request-{i}.bin').read_bytes()==(share/f'usb-event-{epoch}-{i}.bin').read_bytes();assert plistlib.loads(plain.split(b'\r\n\r\n',1)[1])==dict(type='labEvent',value=i)
  reply_wire=(share/f'usb-event-response-wire-{epoch}-{i}.bin').read_bytes();outbound+=len(reply_wire);reply=event_decrypt(ew,reply_wire,i-1);assert reply==(share/f'usb-event-response-{i}.expected').read_bytes();assert parse_rtsp(reply)==b'' and ('CSeq: '+str(i)).encode() in reply
 assert at==len(wire) and r[9]==outbound
 if live:
  held=(share/'usb-event-held-wire-3.bin').read_bytes();p=event_decrypt(er,held,2);assert p==(share/'usb-event-request-3.bin').read_bytes();assert r[13]==len(p) and r[8]==len(wire)+len(held) and (share/'usb-event-held-3.bin').stat().st_size==4 and not (share/'usb-event-3-3.bin').exists()
 else:assert r[13]==0 and r[8]==len(wire) and item['fullTeardownSeq']>item['screenTeardownSeq']
timing=linux['timing'];assert timing['replies']==len(timing['wire'])>=6
for sample in timing['wire']:
 request=bytes.fromhex(sample['request']);response=bytes.fromhex(sample['response']);assert sample['epoch'] in [1,2,3] and len(request)==len(response)==32 and request[:8]==bytes.fromhex('80d2000700000000') and response[:8]==bytes.fromhex('80d3000700000000');origin=int.from_bytes(request[24:32],'big');a,b,c=struct.unpack('>3Q',response[8:]);assert a==origin and b==c==origin+5*(1<<32)+(1<<32)//50
assert 'cp_session_setup_step(&session,GetTickCount())' in receiver_source and 'cp_session_setup_stop(&session)' in receiver_source
assert 'cp_event_ip6_plain(&session.event' in receiver_source and 'cp_event_ip6_consume(&session.event' in receiver_source and 'usb-event-held-' in receiver_source
