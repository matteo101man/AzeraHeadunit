"""Actual pairing/cipher with fault-injected ARM event TCP ownership."""
from pathlib import Path
import contextlib,importlib.util,io,json,struct
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;OUT=HERE/'build/event-ip6-tests';OUT.mkdir(parents=True,exist_ok=True)
spec=importlib.util.spec_from_file_location('control',HERE/'tests/validate_control_channel.py');base=importlib.util.module_from_spec(spec)
with contextlib.redirect_stdout(io.StringIO()):spec.loader.exec_module(base)
sources=[p for p in base.sources if p.name!='control-channel-arm.c']+[HERE/'event-ip6.c',HERE/'tests/event-ip6-arm.c'];pins=dict(base.pins)
for p in [*sources,HERE/'event-ip6.h',HERE/'ip6.h',HERE/'tests/control-channel-arm.c',Path(__file__)]:pins[str(p.relative_to(ROOT))]=base.sha(p)
objects=[]
for p in sources:
 obj=OUT/(p.stem+'.o');base.run([base.zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O2','-ffreestanding','-fno-builtin','-I',HERE,'-c',p,'-o',obj]);objects.append(obj)
(OUT/'layout.ld').write_text((base.OUT/'layout.ld').read_text());base.run([base.zig,'build-exe',*objects,base.srp_archive,base.archive,'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',OUT/'layout.ld','-fentry=Run','-femit-bin='+str(OUT/'harness.elf')])
base.u=base.Uc(base.UC_ARCH_ARM,base.UC_MODE_ARM);base.u.mem_map(0x10000,0x500000);base.u.mem_map(0x700000,0x100000)
with (OUT/'harness.elf').open('rb') as f:
 e=base.ELFFile(f);base.symbols={s.name:s['st_value'] for s in e.get_section_by_name('.symtab').iter_symbols()}
 for s in e.iter_sections():
  if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS':base.u.mem_write(s['sh_addr'],s.data())
call,put=base.call,base.put
def meta():call(48);return list(struct.unpack('<32I',base.u.mem_read(base.symbols['event_meta'],128)))
def poll():
 for _ in range(20000):
  r=call(42)
  if r!=1:return r
 raise AssertionError(meta())
def start():
 global read,write
 call(50);phone,client=base.setup();assert call(40)==4;q=base.req('POST','/pair-verify',1,base.tlv([(6,b'\1'),(3,base.public(client))]));assert base.feed(q)[0]==0;m2=base.untlv(base.drain().split(b'\r\n\r\n',1)[1]);shared=client.exchange(base.x25519.X25519PublicKey.from_public_bytes(m2[3]));derive=lambda salt,info:base.HKDF(base.hashes.SHA512(),32,salt,info).derive(shared)
 key=derive(b'Pair-Verify-Encrypt-Salt',b'Pair-Verify-Encrypt-Info');signature=phone.sign(base.public(client)+b'phone'+m2[3]);m3=base.tlv([(6,b'\3'),(5,base.ChaCha20Poly1305(key).encrypt(bytes(4)+b'PV-Msg03',base.tlv([(1,b'phone'),(10,signature)]),b''))]);q=base.req('POST','/pair-verify',2,m3);assert base.feed(q)[0]==0;p,t=base.view();assert call(40)==4;assert base.advance(t,len(p)-1)==0 and call(40)==4;assert base.advance(t,1)==0
 read=derive(b'Events-Salt',b'Events-Read-Encryption-Key');write=derive(b'Events-Salt',b'Events-Write-Encryption-Key');assert call(40)==0
def feed(p):put('wire',p);put('wire_bytes',len(p));put('wire_offset',0);put('tcp_state',2)
def plain():assert call(43)==0;return bytes(base.u.mem_read(base.word('view'),base.word('view_bytes'))),base.word('view_token')
cases=[]
start();feed(base.record(read,b'event plaintext',0));assert call(42)==1 and meta()[7]==0 and meta()[14]==0;assert call(43)==1;assert call(41)==0;assert poll()==0 and plain()[0]==b'event plaintext';assert meta()[1]==0 and meta()[11]==1
cases.append('M4 last-byte and explicit session commit gates prevent event key use or TCP reads before authorization')
p,t=plain();before=meta()[7];assert call(42)==0 and meta()[7]==before and plain()==(p,t);put('event_token',t+1);assert call(44)==3;put('event_token',t);assert call(44)==0
base.load(b'event reply');assert call(45)==0;put('write_max',0);assert call(42)==1 and meta()[20]==0;put('write_max',7)
for _ in range(100):call(42)
assert bytes(base.u.mem_read(base.symbols['output'],meta()[20]))==base.record(write,b'event reply',0)
cases.append('paired Events keys authenticate incoming records; held plaintext backpressures reads and short/blocked writes preserve outbound AEAD bytes')
call(46);assert call(47)==1 and call(40)==3 and meta()[10]==1
# Fresh actual X25519 pairing, same retained event ledger/context.
base.handshake();assert call(40)==0
cases.append('one shared secret cannot restart event nonces after stop; a fresh verified pairing permits a new event lifetime')
start();call(41);p=base.record(read,b'a',0)+base.record(read,b'b',1);feed(p);assert poll()==0;assert plain()[0]==b'a';put('event_token',plain()[1]);assert call(44)==0;assert poll()==0 and plain()[0]==b'b';put('event_token',plain()[1]);call(44);put('tcp_state',3);assert poll()==7 and call(47)==1 and meta()[10]==1
cases.append('coalesced/fragmented records retain their unread suffix; EOF retires the one-use listener/cipher rather than rearming it')
start();call(41);feed(base.record(read,b'bad tag',0)[:-1]+b'\0');assert poll()==4 and call(47)==1 and meta()[15]==0
cases.append('tampered encrypted input never exposes plaintext and erases event ownership and keys')
start();call(41);put('bad_peer',1);put('tcp_state',2);assert call(42)==4 and call(47)==1 and meta()[7]==0
cases.append('accepted TCP peer must match the authenticated control peer before cipher startup')
start();before=meta()[9:12];put('lease',2);assert call(41)==3 and call(47)==1 and meta()[9:12]==before
start();call(41);put('lease',2);before=meta()[9:12];assert call(42)==3 and call(47)==1 and meta()[9:12]==before
cases.append('stale generation rejects commit and step without touching replacement listener or connection')
start();put('now',11000);assert call(42)==5 and call(47)==1
start();call(41);feed(base.record(read,b'held',0));assert poll()==0;put('now',11001);assert call(42)==5 and call(47)==1
cases.append('uncommitted reservation and retained plaintext have bounded lifetimes and erase on timeout')
start();put('unlisten_error',4);call(46);assert call(47)==1 and meta()[1:3]==[1,1] and meta()[5]==1 and call(42)==1;put('unlisten_error',0);assert call(42)==7 and meta()[1:3]==[0,0]
cases.append('failed unlisten keeps retryable socket ownership after immediate authority/key withdrawal')
start();call(41);put('tcp_state',2);call(42);put('tcp_state',3);put('close_error',1);assert call(42)==1;put('now',2000);assert call(42)==7 and call(47)==1
start();call(41);feed(base.record(read,b'truncated',0)[:-2]);call(42);put('tcp_state',3)
assert poll()==2 and call(47)==1
cases.append('EOF close backpressure times out into abort; truncated ciphertext is a terminal erasing error')
report=dict(passed=True,compiledARM=True,groups=len(cases),checks=cases,contextBytes=meta()[13],sourceSHA256=pins,armSHA256=base.sha(OUT/'harness.elf'),actualPairVerifyAndEventsAEAD=True,fullM4CommitRequired=True,oneUseEventsKeys=True,nativeTCPTested=False,initialSessionSetupIntegrated=False,physicalPhoneTested=False)
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
