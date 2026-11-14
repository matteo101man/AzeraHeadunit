"""Execute the bounded CE iAP2 link as ARM; compare valid traces with pinned Rust."""
from pathlib import Path
import hashlib,json,random,struct,subprocess,sys
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;BUILD=HERE/'build/iap-tests';BUILD.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
peer=json.loads((BUILD/'peer-build.json').read_text());assert peer['passed']
for name,digest in peer['sourceSHA256'].items():assert sha(ROOT/name)==digest,name
assert sha(BUILD/'iap-peer.exe')==peer['executableSHA256']
files=[HERE/'iap-link.c',HERE/'iap-link.h',Path(__file__),BUILD/'peer-build.json',BUILD/'iap-peer.exe']
pins={str(p.relative_to(ROOT)):sha(p) for p in files};pins.update(peer['sourceSHA256'])
(BUILD/'harness.c').write_text('#include "'+(HERE/'iap-link.c').as_posix()+'"\nCP_IAP_LINK link;CP_IAP_CONFIG cfg;void Entry(void){}\nuint32_t Init(void){cp_iap_defaults(&cfg);return cp_iap_init(&link,&cfg,23);}\nuint32_t Size(void){return sizeof link;}\nuint32_t Sent(void){return link.sent;}\nuint32_t Pending(void){return link.tx_count;}\nuint32_t Reason(void){return link.reason;}\nuint32_t Bad(void){return link.bad_frames;}\nuint32_t Duplicates(void){return link.duplicates;}\nuint32_t Rejected(void){return link.rejected_acks;}\nuint32_t Events(void){return link.event_write-link.event_read;}\nuint32_t Outputs(void){return link.out_write-link.out_read;}\nuint32_t Held(void){uint32_t i,n=0;for(i=0;i<CP_IAP_WINDOW;i++)n+=link.reorder[i].used;return n;}\n')
(BUILD/'layout.ld').write_text('ENTRY(Entry)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
for cmd in [[zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O1','-ffreestanding','-fno-builtin','-c',BUILD/'harness.c','-o',BUILD/'harness.o'],[zig,'build-exe',BUILD/'harness.o','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',BUILD/'layout.ld','-fentry=Entry','-femit-bin='+str(BUILD/'harness.elf')]]:
 r=subprocess.run([str(x) for x in cmd],capture_output=True);assert not r.returncode,r.stderr.decode(errors='replace')
with (BUILD/'harness.elf').open('rb') as f:
 e=ELFFile(f);symbols={s.name:s['st_value'] for s in e.get_section_by_name('.symtab').iter_symbols()};sections=[(s['sh_addr'],s.data()) for s in e.iter_sections() if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS']
DATA,OUT,N,SESSION,CONSUMED=0x710000,0x720000,0x730000,0x730004,0x730008
REGS=[UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3]
def frame(flags=0x40,seq=199,ack=99,session=0,data=None):
 h=struct.pack('!HHBBBB',0xff5a,9 if data is None else len(data)+10,flags,seq,ack,session);h+=bytes([(-sum(h))&255]);return h if data is None else h+data+bytes([(-sum(data))&255])
def lsp(window=8,wire=4096,rto=4000,ack=500,retries=4,max_ack=3):return struct.pack('!BBHHHBB',1,window,wire,rto,ack,retries,max_ack)+bytes([10,0,1,11,2,1,12,1,2])
def hx(p):return p.hex() if p else '-'
class VM:
 def __init__(self):
  self.u=Uc(UC_ARCH_ARM,UC_MODE_ARM);self.u.mem_map(0x10000,0x500000);self.u.mem_map(0x700000,0x100000)
  for p,data in sections:self.u.mem_write(p,data)
  self.ctx=symbols['link'];assert self.call('Init')==0
 def put(self,p,n):self.u.mem_write(p,struct.pack('<I',n))
 def word(self,p):return struct.unpack('<I',self.u.mem_read(p,4))[0]
 def call(self,name,*args):
  for reg in REGS:self.u.reg_write(reg,0)
  for reg,n in zip(REGS,args):self.u.reg_write(reg,n)
  for i,n in enumerate(args[4:]):self.put(0x7ff000+4*i,n)
  self.u.reg_write(UC_ARM_REG_SP,0x7ff000);self.u.reg_write(UC_ARM_REG_LR,0x500000);self.u.emu_start(symbols[name],0x500000,count=4000000)
  assert self.u.reg_read(UC_ARM_REG_PC)==0x500000,name
  return self.u.reg_read(UC_ARM_REG_R0)
 def feed(self,p,now=1,epoch=23):
  if p:self.u.mem_write(DATA,p)
  r=self.call('cp_iap_feed',self.ctx,epoch,DATA,len(p),now,CONSUMED);assert self.word(CONSUMED)<=len(p)
  return r
 def send(self,session,p,now=1):
  if p:self.u.mem_write(DATA,p)
  return self.call('cp_iap_send',self.ctx,23,session,DATA,len(p),now)
 def snapshot(self):
  out=bytearray();events=[]
  while True:
   r=self.call('cp_iap_output',self.ctx,OUT,4096,N)
   if r==1:break
   assert r==0;out.extend(self.u.mem_read(OUT,self.word(N)))
  while True:
   r=self.call('cp_iap_event',self.ctx,SESSION,OUT,4096,N)
   if r==1:break
   assert r==0;events.append(str(self.u.mem_read(SESSION,1)[0])+':'+hx(bytes(self.u.mem_read(OUT,self.word(N)))))
  return f'{self.word(self.ctx+8)}|{hx(out)}|'+','.join(events)
 def normal(self,seq=199,now=0,profile=None):
  assert self.call('cp_iap_start',self.ctx,23,0,now)==0;self.snapshot();assert self.feed(bytes.fromhex('ff550200ee10'),now)==0;self.snapshot()
  assert self.feed(frame(0x80,seq,99,0,lsp() if profile is None else profile),now)==0;self.snapshot();assert self.feed(frame(seq=seq),now)==0
  assert self.word(self.ctx+8)==3;self.snapshot()
commands=[];expected=[]
def action(x,text,fn):
 commands.append(text);fn();expected.append(x.snapshot())
def fresh():
 x=VM();commands.append('init');expected.append(x.snapshot())
 action(x,'start 0 0',lambda:x.call('cp_iap_start',x.ctx,23,0,0))
 action(x,'feed 1 ff550200ee10',lambda:x.feed(bytes.fromhex('ff550200ee10')))
 for p in [frame(0x80,199,99,0,lsp()),frame(seq=199)]:action(x,'feed 2 '+hx(p),lambda p=p:x.feed(p,2))
 return x
x=fresh();rng=random.Random(0x1a92);peer_seq=199;sent=99
for i in range(768):
 size=[0,1,2,17,255,511,512,1024,4086][i%9];session=[10,11,12][i%3]
 if session==11 and size<2:size=2
 data=bytes(rng.randrange(256) for _ in range(size));now=10+i*20
 action(x,f'send {now} {session} {hx(data)}',lambda:x.send(session,data,now));sent=(sent+1)&255;peer_seq=(peer_seq+1)&255;p=frame(seq=peer_seq,ack=sent,session=session,data=data)
 action(x,f'feed {now+1} {hx(p)}',lambda:x.feed(p,now+1))
x=fresh()
for seq in [201,200,202]:
 p=frame(seq=seq,session=10,data=bytes([seq]));action(x,'feed 10 '+hx(p),lambda p=p:x.feed(p,10))
action(x,'tick 510',lambda:x.call('cp_iap_tick',x.ctx,23,510))
x=fresh();action(x,'send 1000 10 010203',lambda:x.send(10,b'\1\2\3',1000))
for now in [5000,9000,13000,17000]:action(x,f'tick {now}',lambda now=now:x.call('cp_iap_tick',x.ctx,23,now))
x=fresh()
for now in [10,11,12]:action(x,f'send {now} 10 0405',lambda now=now:x.send(10,b'\4\5',now))
p=frame(0x20,199,99,0,bytes([100,102]));action(x,'feed 100 '+hx(p),lambda:x.feed(p,100))
p=frame(seq=199,ack=102);action(x,'feed 101 '+hx(p),lambda:x.feed(p,101))
oracle=subprocess.run([str(BUILD/'iap-peer.exe'),'--oracle'],input='\n'.join(commands)+'\n',capture_output=True,text=True);assert not oracle.returncode,oracle.stderr
actual=oracle.stdout.splitlines();assert len(actual)==len(expected)
for i,(a,b) in enumerate(zip(actual,expected)):
 assert a==b,(i,commands[i],a[:180],b[:180])
cases=['Valid negotiation, three session payloads, 768 packet/sequence-wrap exchanges, reordered delivery, delayed/cumulative ACK, retransmission exhaustion and EAK match the pinned Rust wire/event oracle']
x=VM();x.call('cp_iap_start',x.ctx,23,1,0);x.snapshot();x.feed(frame(seq=199),1);assert x.word(x.ctx+8)==2 and x.call('Rejected')==1
bad=[b'',lsp()[:-1],bytes([2])+lsp()[1:],lsp(window=0),lsp(wire=9),lsp(rto=0),lsp()+b'\1\2\3'*7,lsp()[:10]+b'\0\0\1',lsp()[:10]+b'\x0a\0\1\x0a\2\1']
for p in bad:x.feed(frame(0x80,199,99,0,p),2);x.snapshot();assert x.word(x.ctx+8)==2
x=VM();x.normal();x.send(10,b'pending',10);x.snapshot();x.feed(frame(seq=199,ack=101),11);assert x.call('Pending')==1 and x.call('Rejected')==1
x.feed(frame(seq=199,ack=100),12);assert x.call('Pending')==0
cases.append('ACK before SYN and ACK beyond sent data cannot establish a link or discard unacknowledged data; malformed LSP fields/tables are rejected')
x=VM();x.normal();p=frame(seq=201,session=10,data=b'later');x.feed(p);x.snapshot();x.feed(p);assert x.call('Held')==1 and x.call('Events')==0;x.snapshot()
x.feed(frame(seq=200,session=10,data=b'first'));s=x.snapshot();assert s.endswith('10:6669727374,10:6c61746572') and x.call('Duplicates')==1
x.feed(frame(seq=200,session=10,data=b'first'));assert x.call('Events')==0
for i in range(8):assert x.send(10,bytes([i]),10)==0
assert x.send(10,b'excess',10)==1 and x.call('Pending')==8
cases.append('Out-of-order retransmissions are deduplicated; in-sequence messages deliver once and transmit window admits exactly eight unacknowledged packets')
x=VM();x.call('cp_iap_start',x.ctx,23,1,0)
for i in range(14):x.call('cp_iap_tick',x.ctx,23,500*(i+1))
assert x.call('Outputs')==16;p=frame(0x80,199,99,0,lsp());assert x.feed(p,7100)==1 and x.word(CONSUMED)==len(p) and x.call('Outputs')==16
x.u.mem_write(OUT,b'\xa5'*4096);assert x.call('cp_iap_output',x.ctx,OUT,1,N)==3 and x.word(N)==0 and bytes(x.u.mem_read(OUT,4096))==b'\xa5'*4096
x.snapshot();assert x.feed(b'',7200)==0;x.snapshot();x.feed(frame(seq=199),7300);assert x.word(x.ctx+8)==3
cases.append('A full output queue retains a complete received frame without processing or overwriting it; short output buffers preserve data and pending negotiation resumes after drain')
x=VM();x.normal()
for i in range(16):assert x.feed(frame(seq=(200+i)&255,session=10,data=bytes([i])),10)==0
assert x.call('Events')==8 and x.call('Held')==8;first=x.snapshot();x.call('cp_iap_tick',x.ctx,23,20);second=x.snapshot()
assert first.split('|')[2].split(',')==[f'10:{i:02x}' for i in range(8)] and second.split('|')[2].split(',')==[f'10:{i:02x}' for i in range(8,16)]
cases.append('Application backpressure retains the next receive window until events drain, without early ACK or duplicate/lost delivery')
x=VM();x.normal();seq=199
for i in range(600):
 seq=(seq+1)&255;good=frame(seq=seq,session=10,data=bytes(range(16)));bad=bytearray(good);at=rng.randrange(len(bad));bad[at]^=1<<rng.randrange(8)
 x.feed(bytes(bad),100+i);assert x.call('Events')==0;x.snapshot();x.feed(good,100+i);assert x.snapshot().endswith('10:'+bytes(range(16)).hex())
before=bytes(x.u.mem_read(x.ctx,x.call('Size')));assert x.feed(b'bad',100,epoch=24)==5 and x.word(CONSUMED)==0 and bytes(x.u.mem_read(x.ctx,len(before)))==before
x.call('cp_iap_eof',x.ctx,23);assert x.word(x.ctx+8)==4 and x.call('cp_iap_tick',x.ctx,23,10000)==4
x=VM();x.normal(now=0xfffff000);x.send(10,b'wrap',0xffffff00);x.snapshot();assert x.call('cp_iap_tick',x.ctx,23,(0xffffff00+4000)&0xffffffff)==0 and x.call('Outputs')==1
cases.append('600 single-bit corruptions reject damaged packets and resynchronize; stale epochs are immutable, EOF retires timers and retransmission deadlines survive tick wrap')
x=VM();x.normal();x.send(10,b'not sent',10);x.feed(frame(seq=200,ack=99,session=10,data=b'not delivered'),11)
assert x.call('Events')==1 and x.call('Outputs')>0;x.call('cp_iap_eof',x.ctx,23);assert x.call('Outputs')==x.call('Events')==0
assert x.call('cp_iap_init',x.ctx,x.ctx+20,24)==0 and x.call('Sent')==99 and x.word(x.ctx+4)==24
assert x.call('cp_iap_start',x.ctx,24,0,100)==0
x=VM();x.normal();x.send(10,b'data');assert x.feed(frame(0x10),2)==4 and x.call('Reason')==3 and not x.call('Outputs')
cases.append('EOF/reset discard queued output and events; a retired context safely reinitializes from its own saved configuration under a new epoch')
x=VM();x.normal(profile=lsp(window=1,wire=64,rto=0,ack=0,retries=0,max_ack=0));assert x.send(10,b'x'*55)==3
assert x.send(10,b'x'*54)==0 and x.send(10,b'y'*54)==0 and x.call('Pending')==0;x.snapshot();x.call('cp_iap_tick',x.ctx,23,10000);assert not x.call('Outputs')
x=VM();x.normal();p=frame(seq=200,session=10,data=b'x'*90);x.feed(p[:10],1);x.call('cp_iap_tick',x.ctx,23,9002)
x.feed(frame(seq=200,session=10,data=b'resume'),9003);assert x.snapshot().endswith('10:726573756d65') and x.call('Bad')>=1
cases.append('Peer maximum wire length and zero-retry mode are honored; expired partial frames resynchronize without publishing incomplete payloads')
x=VM();x.normal();x.feed(frame(0x80,199,99,0,lsp()),100);assert x.word(x.ctx+8)==3 and x.call('Duplicates')==1 and x.call('Bad')==0 and x.call('Outputs')==1
x.snapshot();x.send(10,b'new',101);x.feed(frame(0xc0,199,100,0,lsp()),102);assert x.call('Pending')==0 and x.call('Duplicates')==2 and not x.call('Events')
cases.append('An identical retransmitted SYN is acknowledged after entering normal state, recovering a lost final handshake ACK without resetting session state')
report=dict(passed=True,compiledARM=True,sourceSHA256=pins,contextBytes=x.call('Size'),oracleActions=len(commands),oracleSessionExchanges=768,corruptionCases=600,cases=cases,scope='Production ARM link engine compared to unchanged pinned Rust for valid supported wire/event traces; bounded queues, malformed input, epoch and timer defenses independently tested. No USB/iPhone/authentication/session-message proof.')
(BUILD/'arm-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
