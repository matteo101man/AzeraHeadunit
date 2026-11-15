"""Current native-linked production ARM listener pool and reservation checks."""
from pathlib import Path
import contextlib,hashlib,io,json,runpy,struct
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
native_path=HERE/'build/listener-tests/native-validation.json';native=json.loads(native_path.read_text());assert native['passed']
for n,h in native['sourceSHA256'].items():assert sha(ROOT/n)==h,n
# Reuse the original independent Ethernet/UDP and outbound slot lifecycle
# checks on the freshly linked production archive before listener assertions.
base_path=HERE/'tests/validate_ip6.py'
with contextlib.redirect_stdout(io.StringIO()):g=runpy.run_path(str(base_path))
VM=g['VM'];MAC,ADDR,ERR,OUT,N=map(g.get,['MAC','ADDR','ERR','OUT','N'])
symbols=g['symbols'];assert 'cp_ip6_tcp_listen' in symbols
cases=[];x=VM();x.start()
assert x.call('cp_ip6_tcp_listen',0,7000,1)==1
x.call('cp_ip6_tick',11001);x.call('cp_ip6_tick',12001);x.drain()
for listener,port,slot in [(3,7000,1),(0,0,1),(0,7000,4)]:assert x.call('cp_ip6_tcp_listen',listener,port,slot)==2
assert x.call('cp_ip6_tcp_unlisten',3)==2
assert x.call('cp_ip6_tcp_peer',0,OUT,0)==2
cases.append('Pre-DAD listener waits without reserving; invalid listener/port/connection/peer arguments are rejected')
# Explicit owned receive-queue fixture. Retiring a connection must make an
# unread suffix inaccessible before this reserved slot accepts a new client.
with g['elf_path'].open('rb') as f:
 e=g['ELFFile'](f);slot_symbol=next(s for s in e.get_section_by_name('.symtab').iter_symbols() if s.name=='tcp_slots')
 assert slot_symbol['st_size']==4*(20+16384)
slot_address=symbols['tcp_slots']+20+16384
assert x.call('cp_ip6_tcp_listen',0,7000,1)==0
for method in ['cp_ip6_tcp_close','cp_ip6_tcp_abort']:
 x.u.mem_write(slot_address+8,struct.pack('<II',0,5));x.u.mem_write(slot_address+20,b'prior')
 x.call(method,1);x.u.mem_write(OUT,b'\xa5'*8)
 assert x.call('cp_ip6_tcp_read',1,OUT,8,N)==1 and x.word(N)==0 and bytes(x.u.mem_read(OUT,8))==b'\xa5'*8
 assert x.call('cp_ip6_tcp_state',1,ERR)==5
assert x.call('cp_ip6_tcp_unlisten',0)==0
cases.append('Close/abort invalidate an unread prior-client suffix without disturbing the listener reservation (owned queue fixture)')
for cycle in range(128):
 assert x.call('cp_ip6_tcp_listen',0,7000,1)==0
 assert x.call('cp_ip6_tcp_listen',0,7002,3)==2
 assert x.call('cp_ip6_tcp_listen',1,7001,1)==2
 assert x.call('cp_ip6_tcp_connect',1,ADDR,45333)==2
 assert x.call('cp_ip6_tcp_listen',1,7000,2)==4
 assert x.call('cp_ip6_tcp_listen',1,7001,2)==0
 assert x.call('cp_ip6_tcp_listen',2,7002,3)==0 and x.call('cp_ip6_tcp_state',3,ERR)==5
 assert x.call('cp_ip6_tcp_unlisten',2)==0 and x.call('cp_ip6_tcp_state',3,ERR)==0
 for slot in [1,2]:
  assert x.call('cp_ip6_tcp_state',slot,ERR)==5
  assert x.call('cp_ip6_tcp_close',slot)==0
  assert x.call('cp_ip6_tcp_state',slot,ERR)==5
  x.call('cp_ip6_tcp_abort',slot)
  assert x.call('cp_ip6_tcp_state',slot,ERR)==5
  assert x.call('cp_ip6_tcp_peer',slot,OUT,N)==1
 for slot in [0,3]:
  assert x.call('cp_ip6_tcp_connect',slot,ADDR,45333)==0
  x.call('cp_ip6_tcp_abort',slot)
 if cycle%2:
  x.call('cp_ip6_stop');x.start(20000+cycle*4000);x.call('cp_ip6_tick',21001+cycle*4000);x.call('cp_ip6_tick',22001+cycle*4000);x.drain()
 else:
  for listener,slot in [(0,1),(1,2)]:
   assert x.call('cp_ip6_tcp_unlisten',listener)==0
   assert x.call('cp_ip6_tcp_unlisten',listener)==0
   assert x.call('cp_ip6_tcp_state',slot,ERR)==0
 for slot in range(4):assert x.call('cp_ip6_tcp_state',slot,ERR)==0
cases.append('128 listener lifecycles reserve three ports, release the event slot, retain control/screen reservations and preserve outbound slots; 64 include complete network stop/restart')
x.call('cp_ip6_stop');assert x.call('cp_ip6_tcp_listen',0,7000,1)==2
cases.append('Stopped backend refuses new listeners')
report=dict(passed=True,compiledARM=True,cases=cases,cycles=128,networkRestarts=64,nativeListenerProofSHA256=sha(native_path),nativeOutboundProofSHA256=sha(HERE/'build/ip6-tests/native-validation.json'),baselineARMProofSHA256=sha(HERE/'build/ip6-tests/arm-validation.json'),producerSHA256=sha(Path(__file__)),baselineProducerSHA256=sha(base_path),ELFSHA256=sha(g['elf_path']),scope='Production native-linked ARM lwIP/wrapper with explicit entropy fixture; listener reservation, bind failure rollback and PCB reuse. Native kernel interoperability is proved separately.')
(HERE/'build/listener-tests/arm-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
