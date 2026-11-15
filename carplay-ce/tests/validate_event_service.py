"""Actual pairing/events/message service on ARM versus independent phone AEAD."""
from pathlib import Path
import contextlib,importlib.util,io,json,plistlib,struct
from event_service_vectors import plist as reference_plist
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;OUT=HERE/'build/event-service-tests';OUT.mkdir(parents=True,exist_ok=True)
spec=importlib.util.spec_from_file_location('event_owner',HERE/'tests/validate_event_ip6.py');owner=importlib.util.module_from_spec(spec)
with contextlib.redirect_stdout(io.StringIO()):spec.loader.exec_module(owner)
base=owner.base
sources=[p for p in owner.sources if p.name!='event-ip6-arm.c']+[HERE/'event-message.c',HERE/'event-service.c'];pins=dict(owner.pins)
fixture=(HERE/'tests/event-ip6-arm.c').read_text().replace('uint32_t Run(uint32_t op)','uint32_t EventCoreRun(uint32_t op)');assert 'uint32_t EventCoreRun(' in fixture
(OUT/'fixture.c').write_text((HERE/'tests/event-service-arm.c').read_text().replace('/* @EVENT_OWNER_FIXTURE@ */',fixture));sources+=[OUT/'fixture.c']
for p in [*sources,HERE/'event-message.h',HERE/'event-service.h',HERE/'tests/event-service-arm.c',HERE/'tests/event_service_vectors.py',Path(__file__)]:pins[str(p.relative_to(ROOT))]=base.sha(p)
objects=[]
for p in sources:
 obj=OUT/(p.stem+'.o');base.run([base.zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O2','-ffreestanding','-fno-builtin','-I',HERE,'-I',HERE/'tests','-c',p,'-o',obj]);objects.append(obj)
(OUT/'layout.ld').write_text((base.OUT/'layout.ld').read_text());base.run([base.zig,'build-exe',*objects,base.srp_archive,base.archive,'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',OUT/'layout.ld','-fentry=Run','-femit-bin='+str(OUT/'harness.elf')])
base.u=base.Uc(base.UC_ARCH_ARM,base.UC_MODE_ARM);base.u.mem_map(0x10000,0x500000);base.u.mem_map(0x700000,0x100000)
with (OUT/'harness.elf').open('rb') as f:
 e=base.ELFFile(f);base.symbols={s.name:s['st_value'] for s in e.get_section_by_name('.symtab').iter_symbols()}
 for s in e.iter_sections():
  if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS':base.u.mem_write(s['sh_addr'],s.data())
call,put=base.call,base.put
def meta():call(65);return list(struct.unpack('<32I',base.u.mem_read(base.symbols['service_meta'],128)))
def start(handler=True):
 global read,write
 call(70);owner.start();read,write=owner.read,owner.write;assert call(41)==0;put('tcp_state',2);assert call(42)==1;put('request_enabled',int(handler));assert call(60)==0
def poll(check):
 for _ in range(20000):
  r=call(61);assert r in [0,1],(r,meta())
  if check(meta()):return
 raise AssertionError(('Service stalled',meta()))
def incoming(parts):owner.feed(b''.join(base.record(read,p,i) for i,p in enumerate(parts)))
def reply(seq,status=200,protocol='RTSP/1.0'):
 return f'{protocol} {status} '+('Not Found' if status==404 else 'OK')+f'\r\nCSeq: {seq}\r\nContent-Length: 0\r\n\r\n'
def packet(seq,status=200,protocol='RTSP/1.0'):return reply(seq,status,protocol).encode()
def output():
 wire=bytes(base.u.mem_read(base.symbols['output'],base.word('output_bytes')));at=counter=0;out=[]
 while at<len(wire):
  n=int.from_bytes(wire[at:at+2],'little');assert at+n+18<=len(wire);raw=wire[at:at+n+18];out.append(base.ChaCha20Poly1305(write).decrypt(bytes(4)+struct.pack('<Q',counter),raw[2:],raw[:2]));at+=n+18;counter+=1
 return out
def sends_night(n):put('night',n);return call(63)
cases=[]
start();base.load(bytes(range(1,9)));assert call(62)==0 and base.word('command_sequence')==1;poll(lambda m:m[4]==1);assert sends_night(0)==0;poll(lambda m:m[4]==2)
out=output();assert len(out)==2
for seq,(p,value) in enumerate(zip(out,[dict(type='hidSendReport',uuid='2a2a2a2a',hidReport=bytes(range(1,9))),dict(type='setNightMode',params=dict(nightMode=False))]),1):
 h,body=p.split(b'\r\n\r\n',1);assert plistlib.loads(body)==value;assert h.startswith(b'POST /command RTSP/1.0\r\n') and ('CSeq: '+str(seq)).encode() in h
 assert body==reference_plist(base.oracles['bplist'],value)
cases.append('typed HID/night-mode commands match unchanged Rust plist bytes and commit into independent event AEAD records')
q1=base.req('POST','/command',101,b'one');q2=base.req('POST','/command',102,bytes(range(128)));r2=packet(2,404,'HTTP/1.1');r1=packet(1);incoming([r2+q1,r1[:19],r1[19:]+q2,packet(999)])
poll(lambda m:m[5:8]==[2,2,1] and not m[1] and not m[12] and not owner.meta()[21])
seqs=struct.unpack('<2I',base.u.mem_read(base.symbols['response_sequences'],8));statuses=struct.unpack('<2I',base.u.mem_read(base.symbols['response_statuses'],8));assert seqs==(2,1) and statuses==(404,200) and meta()[14:16]==[2,2]
assert bytes(base.u.mem_read(base.symbols['response_copy'],len(r2)))==r2
out=output();assert len(out)==4 and out[2:]==[base.expected(q1,200),base.expected(q2,200)]
cases.append('HTTP/RTSP replies correlate out of order without reply loops; pipelined and cross-record requests are dispatched once and acknowledged')
start(False);q=base.req('POST','/unsupported',11,b'');incoming([q+packet(555)]);poll(lambda m:m[5]==1 and m[7]==1 and not m[12] and not owner.meta()[21]);assert meta()[14]==0 and output()==[base.expected(q,404)]
cases.append('missing application handler returns 404 and unsolicited responses are consumed without generating acknowledgments')
start()
for i in range(8):assert sends_night(i%2)==0;poll(lambda m:m[4]==i+1)
assert meta()[1:5]==[8,8,8,8] and sends_night(1)==1 and base.word('command_sequence')==0
incoming([b''.join(packet(i) for i in range(8,0,-1))]);poll(lambda m:m[6]==8 and not m[1]);assert struct.unpack('<8I',base.u.mem_read(base.symbols['response_sequences'],32))==tuple(range(8,0,-1))
cases.append('eight in-flight commands permit reverse-order replies and bounded backpressure without consuming a ninth sequence')
start();owner.feed(base.record(read,packet(1),0));assert owner.poll()==0;assert sends_night(0)==0;put('write_max',0);poll(lambda m:m[7]==1);assert meta()[1]==1 and meta()[6]==0;put('write_max',7);poll(lambda m:m[4]==1);owner.feed(base.record(read,packet(1),1));poll(lambda m:m[6]==1)
cases.append('a response arriving before full outbound ciphertext commitment cannot complete the command')
start();put('write_max',0);assert sends_night(0)==0;call(61);put('now',11000);assert call(61)==5 and call(68)==1 and call(47)==1
start();assert sends_night(1)==0;poll(lambda m:m[4]==1);put('now',9000);assert call(61)==5 and call(68)==1 and meta()[15]==0
cases.append('blocked transport and missing final replies time out, erase all owned state and never report a false completion')
start();incoming([b'POST /command RTSP/1.0\r\n']);poll(lambda m:m[10]>0);put('now',9000);assert call(61)==5 and call(68)==1 and call(47)==1
start();incoming([b'HTTP/1.1 200 OK\r\nCSeq: 1\r\nContent-Length: 0\r\nContent-Length: 0\r\n\r\n'])
for _ in range(1000):
 r=call(61)
 if r>1:break
assert r==2 and call(68)==1 and call(47)==1
cases.append('partial authenticated messages expire and duplicate response headers are terminal erasing errors')
start();incoming([base.req('POST','/command',1,b'x')]);poll(lambda m:m[5]==1);before=owner.meta()[9:12];put('lease',2);assert call(61)==3 and call(68)==1 and owner.meta()[9:12]==before
start();call(73);snapshot=bytes(base.u.mem_read(base.symbols['event'],151976));call(64);assert call(68)==1 and bytes(base.u.mem_read(base.symbols['event'],151976))==snapshot
cases.append('stale generation withdraws service state without closing replacement IO or erasing a replacement event context')
start();base.load(b'x'*9000);assert call(69)==6 and meta()[2]==0;base.load(b'');assert call(62)==2;base.load(b'x'*513);assert call(62)==2;assert sends_night(2)==2 and meta()[2]==0;call(74);assert sends_night(0)==6 and meta()[2]==0xffffffff
cases.append('oversized command/HID payloads, invalid night state and sequence exhaustion allocate no pending transaction or wrapped sequence')
start();put('handler_status',999);q=base.req('POST','/command',3,b'');incoming([q]);poll(lambda m:m[5]==1 and not m[12] and not owner.meta()[21]);assert meta()[9]==1 and output()==[base.expected(q,500)];call(64);assert call(68)==1 and meta()[14]==1
cases.append('handler errors map to an explicit error response; stop clears parser, callbacks, command bodies and transaction slots')
def codec_start():call(88);assert call(80)==0
def codec_feed(p):base.load(p);r=call(81);return r,base.word('codec_used')
def codec_view():assert call(82)==0;return bytes(base.u.mem_read(base.word('view'),base.word('view_bytes'))),base.word('view_token')
def cm():call(87);return list(struct.unpack('<16I',base.u.mem_read(base.symbols['codec_meta'],64)))
codec_start();p=b'HTTP/1.0 204\r\nCSeq: 77\r\nContent-Length: 3\r\n\r\na\0b';q=base.req('POST','/command',11,b'x');assert codec_feed(p+q)==(0,len(p));assert codec_view()[0]==p and cm()[3:5]==[2,204];old=codec_view()[1];assert codec_feed(q)==(1,0) and codec_view()==(p,old);put('token',old+1);assert call(83)==3;put('token',old);assert call(83)==0;assert codec_feed(q)==(0,len(q));new=codec_view()[1];assert new>old and cm()[3:5]==[1,0];assert call(84)==1;put('token',new);assert call(83)==0 and call(84)==6
cases.append('direct mixed request/response codec preserves optional reason text and binary bodies, exact pipeline prefix and monotonic held-message tokens')
for p,want in [(b'HTTP/1.1 599 '+b'x'*243+b'\r\nContent-Length: 0\r\n\r\n',0),(b'HTTP/1.1 599 '+b'x'*244+b'\r\n\r\n',4),(b'RTSP/1.0 600 Bad\r\n\r\n',2),(b'HTTP/1.1 099 Bad\r\n\r\n',2),(b'R'*4096,4),(b'HTTP/1.1 200 OK\r\nContent-Length: 65537\r\n\r\n',4)]:
 codec_start();assert codec_feed(p)[0]==want
codec_start();p=b'RTSP/1.0 200 OK\r\nContent-Length: 65536\r\n\r\n'+bytes(range(256))*256;assert codec_feed(p)==(0,len(p)) and codec_view()[0]==p and cm()[8]==65536
cases.append('response line/status/header/body bounds reject oversized or malformed input and retain the maximum 64KiB binary body exactly')
codec_start();assert codec_feed(b'HTTP/1.1 200 OK')[0]==1;put('now',9000);assert call(85)==5 and cm()[0:3]==[0,0,0]
codec_start();assert codec_feed(packet(1))[0]==0;put('now',11000);assert call(85)==5;codec_start();assert codec_feed(packet(1))[0]==0;old=codec_view()[1];put('epoch',72);assert call(82)==3 and not base.word('view');put('epoch',71);call(86);assert call(80)==0 and codec_feed(packet(2))[0]==0;put('token',old);assert call(83)==3
codec_start();call(89);assert codec_feed(packet(1))[0]==4 and cm()[5]==0xffffffff and call(80)==4
cases.append('partial and held-message timeouts erase input; epoch changes and token exhaustion cannot consume or wrap a stale message view')
report=dict(passed=True,compiledARM=True,groups=len(cases),checks=cases,contextBytes=meta()[16],messageContextBytes=meta()[17],sourceSHA256=pins,armSHA256=base.sha(OUT/'harness.elf'),actualPairVerifyEventAEAD=True,typedCommandReferencePlistsMatched=True,crossRecordAndPipelinedMessages=True,outOfOrderResponses=True,maxPendingCommands=8,nativeTCPTested=False,nativeUIInputRouted=False,physicalPhoneTested=False)
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
