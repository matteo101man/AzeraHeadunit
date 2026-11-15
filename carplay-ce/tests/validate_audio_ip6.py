"""Fault-injected ARM UDP owner with independently encrypted PCM packets."""
from pathlib import Path
import random
parent=Path(__file__).with_name('validate_audio_stream.py');source=parent.read_text().split('def meta():',1)[0]
source=source.replace("OUT=HERE/'build/audio-stream-tests'","OUT=HERE/'build/audio-ip6-tests'")
source=source.replace("sources=[HERE/'audio-stream.c',HERE/'tests/audio-stream-arm.c']","sources=[HERE/'audio-stream.c',HERE/'audio-ip6.c',HERE/'tests/audio-ip6-arm.c']")
exec(compile(source,str(parent),'exec'))
for p in [parent,HERE/'audio-ip6.h',HERE/'ip6.h']:pins[str(p.relative_to(ROOT))]=sha(p)
def meta():call(8);return list(struct.unpack('<32I',raw('meta',128)))
def start(commit=True,record=True):
 call(9);assert call(0)==0
 if commit:assert call(2)==0
 if record and commit:assert call(3)==0
def packet(p=None,nonce=0,key=bytes(range(32)),payload_type=100):
 if p is None:p=struct.pack('>320h',*[i-160 for i in range(320)])
 h=struct.pack('>BBHII',0x80,payload_type,nonce&65535,nonce*320,0)
 return h+ChaCha20Poly1305(key).encrypt(bytes(4)+struct.pack('<Q',nonce),p,h[4:])+struct.pack('<Q',nonce)
def receive(p,slot=2,port=7001,bad=False):
 u.mem_write(sym['input']+slot*1452,p);u.mem_write(sym['input_bytes']+slot*4,struct.pack('<I',len(p)));u.mem_write(sym['source_port']+slot*4,struct.pack('<I',port));u.mem_write(sym['bad_peer']+slot*4,struct.pack('<I',int(bad)));u.mem_write(sym['queued']+slot*4,struct.pack('<I',1));return call(1)
def view():
 assert call(4)==0;return bytes(u.mem_read(word('view'),word('view_bytes'))),word('token')
def erased():assert meta()[20]==1
cases=[];start(False,False);assert call(3)==3;assert receive(packet())==1 and meta()[16:18]==[0,0] and not meta()[18]
assert call(2)==0 and call(2)==3 and call(1)==1 and meta()[16]==0
assert call(3)==0 and call(3)==3 and meta()[16]==2 and call(4)==1
assert receive(packet())==0 and view()[0]==struct.pack('>320h',*[i-160 for i in range(320)])
cases.append('two UDP reservations perform no traffic before commit/RECORD; record flushes pre-session packets without consuming their nonce')
for commit in [False,True]:
 start(commit,False);put('now',11000);assert call(1)==5 and meta()[0:3]==[0,0,0];erased()
start(False,False);put('now',11000);assert call(2)==5;erased()
start(True,False);put('now',11000);assert call(3)==5;erased()
cases.append('uncommitted SETUP and missing/late RECORD expire at ten seconds and erase keys, PCM and both sockets')
start();assert receive(packet(),bad=True)==1;assert receive(packet(),port=0)==1
for payload in [b'',b'x',bytes(638),bytes(642)]:assert receive(packet(payload))==1
# Fresh stream: authenticated malformed PCM burns its nonce, never emits it.
assert meta()[18]==0;assert receive(packet())==1 and meta()[24]==1
assert receive(packet(nonce=1))==0;expected,token=view();assert meta()[6]==7
assert receive(packet(nonce=2))==0 and view()==(expected,token) and meta()[6]==8
assert call(5)==0;assert receive(packet(nonce=2))==0 and view()[0]==expected
cases.append('wrong peer/zero source, non-PCM alignment or negotiated frame mismatch drop; backpressure preserves views while draining excess datagrams')
start();assert receive(packet(key=bytes(32)))==1 and not meta()[24];assert receive(packet())==0;view();assert call(5)==0
assert receive(packet())==1;assert receive(packet(nonce=2))==0;view();assert call(5)==0;assert receive(packet(nonce=1))==0
cases.append('forged ciphertext cannot advance the replay window; duplicate authenticated packets drop and bounded reordering remains accepted')
start();assert receive(b'not PCM or authority',slot=3)==1 and meta()[7]==1 and not meta()[18]
assert receive(b'foreign control',slot=3,bad=True)==1 and meta()[7]==1 and meta()[6]==1
call(9);call(14);assert call(0)==call(2)==call(3)==0;assert receive(packet(),port=7002)==1;assert receive(packet())==0
cases.append('control datagrams drain without media/grants; configured data source ports are enforced separately from microphone destinations')
start();assert receive(packet())==0;old=view()[1];put('now',1249);assert view()[1]==old;put('now',1250);assert call(4)==5 and raw('plain',1416)==bytes(1416)
assert receive(packet())==1;assert receive(packet(nonce=1))==0 and view()[1]>old
put('epoch',72);before=raw('owner',meta()[21]);assert call(4)==3 and call(5)==3 and call(6)==3 and raw('owner',len(before))==before
put('epoch',71);assert call(16)==2 and view()[0]
assert call(7)==7;erased();assert call(7)==7
cases.append('250ms view expiry wipes PCM but retains replay/token history; epoch/alias errors cannot mutate a live owner; stop is idempotent')
start();pcm=struct.pack('>320h',*[160-i for i in range(320)]);put('payload',pcm);put('send_error',1);assert call(6)==1
held=raw('owner',meta()[21]);assert meta()[10:14]==[1,676,1,0]
assert call(6)==1 and raw('owner',len(held))==held;assert call(1)==1 and meta()[12]==1
put('send_error',0);assert call(1)==1;wire=raw('sent',word('sent_bytes'));assert wire==raw('sent',676)
assert struct.unpack('>BBHII',wire[:12])==(0x80,100,0,0,0) and int.from_bytes(wire[-8:],'little')==0
assert ChaCha20Poly1305(bytes(range(32,64))).decrypt(bytes(4)+wire[-8:],wire[12:-8],wire[4:12])==pcm
assert meta()[8:13]==[1,0,0,0,1] and word('sent_slot')==2 and word('sent_port')==7001
cases.append('uplink WAIT retains one sealed packet and nonce; retry decrypts with the independent input key and exact PCM/counters/UDP destination')
start();put('send_error',1);assert call(6)==1;put('now',1250);assert call(1)==1 and meta()[9:13]==[1,0,0,1] and raw('owner',meta()[21])[-1452:]==bytes(1452)
put('send_error',0);assert call(6)==0 and int.from_bytes(raw('sent',word('sent_bytes'))[-8:],'little')==1
start();put('send_error',1);assert call(6)==1;call(11);assert call(1)==1 and meta()[10]==0 and meta()[0]==1;assert call(6)==3;assert receive(packet())==0
call(9);call(13);assert call(0)==call(2)==call(3)==0;assert call(6)==3
cases.append('stale uplink expires without nonce reuse; microphone lease revocation wipes retries and blocks sending while downlink stays usable')
for slot in [2,3]:
 call(9);put('open_error_slot',slot);put('open_error',1);assert call(0)==1;erased();assert meta()[1:3]==[0,0];assert meta()[15]==(1 if slot==3 else 0)
start();assert receive(packet())==0;put('close_error_slot',3);put('close_error',1);assert call(7)==1;assert meta()[0:3]==[0,2,1];erased();assert call(0)==2
put('close_error',0);assert call(1)==7 and meta()[1:3]==[0,0]
start();call(10);before=meta()[15];assert call(1)==3 and meta()[15]==before;erased()
for error in ['read_error','send_error']:
 start();put(error,4);assert call(1 if error=='read_error' else 6)==2;erased();assert meta()[0:3]==[0,0,0]
cases.append('partial-open rollback, failed-close retry, generation-fenced slot cleanup and terminal IO errors retain no secret or orphaned ownership')
for op in [15,17,18,19]:
 call(9);call(op);assert call(0)==2 and meta()[14]==0
start();put('payload_bytes',642);assert call(6)==2;put('payload_bytes',640);put('samples',0xffffffff);assert call(6)==2
cases.append('invalid slot/config/buffer/lease combinations and impossible packet sizes reject before IO or nonce advancement')
start();put('now',0xffffff80);assert receive(packet())==0;put('now',0x79);assert call(4)==0;put('now',0x7a);assert call(4)==5
cases.append('plaintext freshness uses unsigned elapsed time across the 32-bit clock wrap')
report=dict(passed=True,compiledARM=True,groups=len(cases),checks=cases,contextBytes=meta()[21],sourceSHA256=pins,ARM_SHA256=sha(OUT/'harness.elf'),maxUDPBytes=1452,maxPCMBytes=1416,plaintextFreshnessMS=250,RTSPIntegrated=False,UDPBoundaryMocked=True,nativeCETested=False,physicalPhoneTested=False,scope='Production ARM audio UDP owner and packet crypto with fault-injected UDP calls; independent Python authenticated PCM. No RTSP router, playout scheduler, RTCP recovery, microphone hardware or factory ownership.')
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
