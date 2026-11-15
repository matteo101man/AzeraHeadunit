"""Independent per-epoch command AEAD, callback artifacts and unplug assertions."""
assert proof['nativeUSBInitialSessionTested'] and proof['nativeUSBEventServiceTested'] and not proof['nativeUIInputRouted']
arm_hashes={}
for name,size,groups in [('session-setup',203744,10),('event-ip6',151976,10),('timing-ip6',1736,10),('event-service',259432,13)]:
 p=HERE/'build'/f'{name}-tests/validation.json';j=json.loads(p.read_text());assert j['passed'] and j['compiledARM'] and j['groups']==groups and j['contextBytes']==size
 for n,h in j['sourceSHA256'].items():assert sha(ROOT/n)==h,n
 assert sha(p.parent/'harness.elf')==j['armSHA256'];arm_hashes[name]=sha(p)
assert vm['initialSetups']==3 and vm['fullTeardowns']==2
initial=(share/'initial-reply.expected').read_bytes();assert plistlib.loads(initial)==dict(timingPort=45401,eventPort=45403,enabledFeatures=[])
assert sha(share/'initial-reply.expected')==json.loads((HERE/'build/session-setup-tests/validation.json').read_text())['initialReplySHA256']
def event_decrypt(key,wire,nonce):
 n=int.from_bytes(wire[:2],'little');assert len(wire)==n+18;return ChaCha20Poly1305(key).decrypt(bytes(4)+struct.pack('<Q',nonce),wire[2:],wire[:2])
def message(p):
 header,body=p.split(b'\r\n\r\n',1);lines=header.split(b'\r\n');fields={k.lower():v.strip() for k,v in [x.split(b':',1) for x in lines[1:]]};assert int(fields.get(b'content-length',b'0'))==len(body);return lines[0],fields,body
for epoch in [1,2,3]:
 r=raw(f'usb-session-state-{epoch}.bin');s=raw(f'usb-service-state-{epoch}.bin');assert r==proof['sessionRecords'][epoch-1] and s==proof['serviceRecords'][epoch-1];live=int(epoch==3)
 assert r[:8]==[0x55575a41,1,epoch,1,1,1,2,live] and r[10]==4+live and r[11]>=2 and r[12]>=2 and r[13]==21*live and r[14:19]==[live]*5 and r[19:25]==[1]*6 and r[25:28]==[0,203744,0] and r[28:30]==[5*live,live] and not any(r[30:])
 assert s[:4]==[0x45555a41,epoch,1,2+live] and s[4:11]==[21*live,live,2+live,2+live,2,2,1] and s[12:20]==[epoch*2,epoch*2-1,404,200,1,1,259432,70792] and s[20:25]==[live,live,21*live,0,epoch*2+live] and not any(s[25:])
 assert (share/f'usb-session-synced-{epoch}.bin').read_bytes()==struct.pack('<I',epoch)
 item=vm['epochs'][epoch-1];assert plistlib.loads(message((share/f"channel-request-{epoch}-{item['initialSetupSeq']}.bin").read_bytes())[2])==dict(timingPort=45402,timingProtocol='NTP')
 assert parse_rtsp((share/f"channel-expected-{epoch}-{item['initialSetupSeq']}.bin").read_bytes())==initial
 pv=item['pvStart'];m2=decode(parse_rtsp((share/f'channel-expected-{epoch}-{pv}.bin').read_bytes()));client=x25519.X25519PrivateKey.from_private_bytes(bytes(101+i+epoch for i in range(32)));shared=client.exchange(x25519.X25519PublicKey.from_public_bytes(m2[3]));er=hkdf(shared,b'Events-Salt',b'Events-Read-Encryption-Key');ew=hkdf(shared,b'Events-Salt',b'Events-Write-Encryption-Key');assert len({er,ew,hkdf(shared,b'Control-Salt',b'Control-Read-Encryption-Key')})==3
 values=[dict(type='hidSendReport',uuid='2a2a2a2a',hidReport=bytes(range(1,9))),dict(type='setNightMode',params=dict(nightMode=False)),dict(type='setNightMode',params=dict(nightMode=True))]
 outbound=0
 for ordinal,record in [(1,1),(2,2)]+([(3,5)] if live else []):
  wire=(share/f'usb-service-output-{epoch}-{record}.wire').read_bytes();outbound+=len(wire);plain=event_decrypt(ew,wire,record-1);assert plain==(share/f'usb-service-command-{epoch}-{ordinal}.expected').read_bytes();line,fields,body=message(plain);assert line==b'POST /command RTSP/1.0' and fields[b'cseq']==str((epoch-1)*2+ordinal).encode() and fields[b'content-type']==b'application/x-apple-binary-plist' and plistlib.loads(body)==values[ordinal-1]
 for i,record in [(1,3),(2,4)]:
  wire=(share/f'usb-service-output-{epoch}-{record}.wire').read_bytes();outbound+=len(wire);plain=event_decrypt(ew,wire,record-1);assert plain==(share/f'usb-event-response-{i}.expected').read_bytes();line,fields,body=message(plain);assert line==b'RTSP/1.0 200 OK' and fields[b'cseq']==str(i).encode() and not body
  request=(share/f'usb-event-{epoch}-{i}.bin').read_bytes();assert request==(share/f'usb-event-request-{i}.bin').read_bytes() and plistlib.loads(message(request)[2])==dict(type='labEvent',value=i)
  response=(share/f'usb-service-response-{epoch}-{i}.bin').read_bytes();assert response==(share/f'usb-service-reply-{epoch}-{i}.bin').read_bytes();line,fields,body=message(response);assert line==[b'RTSP/1.0 200 OK',b'HTTP/1.1 404 Not Found'][i-1] and fields[b'cseq']==str((epoch-1)*2+i).encode() and not body
 r1=(share/f'usb-service-reply-{epoch}-1.bin').read_bytes();r2=(share/f'usb-service-reply-{epoch}-2.bin').read_bytes();q1=(share/'usb-event-request-1.bin').read_bytes();q2=(share/'usb-event-request-2.bin').read_bytes();unknown=(share/'usb-service-unsolicited.bin').read_bytes();wire=(share/f'usb-event-input-wire-{epoch}.bin').read_bytes();at=0
 for nonce,want in enumerate([r2+q1,r1[:19],r1[19:]+q2,unknown]):
  n=int.from_bytes(wire[at:at+2],'little');assert event_decrypt(er,wire[at:at+n+18],nonce)==want;at+=n+18
 assert at==len(wire) and len(list(share.glob(f'usb-service-output-{epoch}-*.wire')))==4+live and r[9]==outbound
 if live:
  held=(share/'usb-event-held-wire-3.bin').read_bytes();assert event_decrypt(er,held,4)==(share/'usb-event-request-3.bin').read_bytes()[:21];assert r[8]==len(wire)+len(held) and not (share/'usb-event-3-3.bin').exists() and (share/'usb-event-held-3.bin').read_bytes()==struct.pack('<I',3)
 else:assert r[8]==len(wire) and item['fullTeardownSeq']>item['screenTeardownSeq']
timing=linux['timing'];assert timing['replies']==len(timing['wire'])>=6
for sample in timing['wire']:
 request=bytes.fromhex(sample['request']);response=bytes.fromhex(sample['response']);assert sample['epoch'] in [1,2,3] and len(request)==len(response)==32 and request[:8]==bytes.fromhex('80d2000700000000') and response[:8]==bytes.fromhex('80d3000700000000');origin=int.from_bytes(request[24:32],'big');a,b,c=struct.unpack('>3Q',response[8:]);assert a==origin and b==c==origin+5*(1<<32)+(1<<32)//50
assert 'cp_session_setup_step(&session,GetTickCount())' in receiver_source and 'cp_session_setup_stop(&session)' in receiver_source
assert 'cp_event_service_step(&event_service' in receiver_source and 'cp_event_service_stop(&event_service)' in receiver_source
