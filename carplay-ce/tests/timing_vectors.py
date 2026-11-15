"""Independent integer/Fraction oracle and deterministic timing conversations."""
from pathlib import Path
from fractions import Fraction
import hashlib,json,random,struct
Q=1<<32;MASK=(1<<64)-1
def trunc(n,d):return n//d if n>=0 else -((-n)//d)
def delta(a,b):return ((a-b+(1<<63))&MASK)-(1<<63)
def packet(kind=210,t1=0,t2=0,t3=0):return struct.pack('>BBHIQQQ',128,kind,7,0,t1&MASK,t2&MASK,t3&MASK)
class Clock:
 def __init__(self):self.clear()
 def clear(self):
  self.ntp=self.pending=self.best=self.offset=self.epoch=self.active=self.last=self.pending_ms=self.waiting=self.synced=self.picks=self.index=self.samples=self.adjustments=self.rem=0;self.delays=[0]*8
 def current(self,epoch,now):
  if not epoch:return 2
  if not self.active:return 4
  if epoch!=self.epoch:return 3
  elapsed=(now-self.last)&0xffffffff
  if elapsed>60000:self.clear();return 3
  units=self.rem+elapsed*Q;self.ntp=(self.ntp+units//1000)&MASK;self.rem=units%1000;self.last=now;return 0
 def apply(self,op,epoch,now,anchor,p,n):
  out=bytes(32);size=0;r=2
  if op==0:
   if epoch and not self.active:
    self.clear();self.active=1;self.epoch=epoch;self.last=now;self.ntp=anchor;self.picks=2;self.best=MASK;self.delays=[MASK]*8;r=0
  elif op==4:self.clear();r=0
  elif op in [1,3]:
   r=self.current(epoch,now)
   if not r and op==1:
    if self.waiting and ((now-self.pending_ms)&0xffffffff)<1000:r=1
    else:self.pending=self.ntp;self.pending_ms=now;self.waiting=1;out=packet(t3=self.pending);size=32
  elif op in [2,5]:
   if n==32 and p[:1]==b'\x80' and p[1] in [210,211] and p[2:8]==b'\0\x07'+bytes(4):
    r=self.current(epoch,now)
    if not r:
     _,kind,_,_,t1,t2,t3=struct.unpack('>BBHIQQQ',p)
     if kind==210:out=packet(211,t3,self.ntp,self.ntp);size=32
     elif not self.waiting or ((now-self.pending_ms)&0xffffffff)>=1000 or t1!=self.pending:r=3
     else:
      elapsed=delta(self.ntp,t1);processing=delta(t3,t2);left=delta(t2,t1);right=delta(t3,self.ntp)
      if elapsed<0 or elapsed>10*Q or processing<0 or processing>elapsed or abs(left)>86400*Q or abs(right)>86400*Q:r=2
      else:
       self.waiting=0;self.pending=self.pending_ms=0;self.samples+=1;rtt=elapsed-processing;offset=trunc(left+right,2)
       if rtt<self.best:self.best=rtt;self.offset=offset
       self.picks-=1
       if not self.picks:
        rtt,offset=self.best,self.offset;self.picks=2;self.best=MASK;self.offset=0;use=all(rtt<=d for d in self.delays);self.delays[self.index]=rtt;self.index=(self.index+1)%8
        if use:
         if not self.synced or abs(offset)>int(Fraction(128,1000)*Q):applied=offset;self.synced=1;self.index=0;self.delays=[MASK]*8
         else:applied=trunc(offset,8)
         self.ntp=(self.ntp+applied)&MASK;self.adjustments+=1
  result=bytearray(128);struct.pack_into('<IIQQQQ',result,0,r,size,self.ntp,self.pending,self.best,self.offset&MASK)
  struct.pack_into('<6I',result,40,self.last,self.active,self.waiting,self.synced,self.samples,self.adjustments);result[64:96]=out
  struct.pack_into('<8I',result,96,self.picks,self.index,self.pending_ms,self.epoch,144,int(not self.active and not self.epoch),self.rem,0)
  return bytes(result)
def create(folder):
 folder=Path(folder);model=Clock();commands=[];results=[];cases=[];now=1000;epoch=71;anchor=3890000000*Q
 def emit(op,p=b'',n=None,e=None,at=None,seed=None):
  nonlocal now
  if at is not None:now=at&0xffffffff
  p=p.ljust(32,b'\0');assert len(p)==32;n=len(p) if n is None else n;e=epoch if e is None else e
  a=anchor if seed is None else seed;command=struct.pack('<4IQ',op,e,now,n,a)+p+bytes(8);commands.append(command);result=model.apply(op,e,now,a,p,n);results.append(result);return struct.unpack_from('<I',result)[0]
 def begin(at=1000,seed=None):emit(4);assert emit(0,at=at,seed=seed)==0
 def sample(skew_ms=5000,rtt_ms=40):
  assert emit(1,at=now+10)==0;t1=model.pending;t2=(t1+int(Fraction(skew_ms*2+rtt_ms,2000)*Q))&MASK
  assert emit(2,packet(211,t1,t2,t2),at=now+rtt_ms)==0
 begin();assert emit(0)==2;assert emit(3,e=72)==3;emit(4);assert emit(1)==4;assert results[-2][116:120]==b'\1\0\0\0';cases.append('epoch checks, duplicate begin, inactive calls and complete stop erasure')
 begin();origin=0x0102030405060708
 assert emit(5,packet(t3=origin))==0;assert results[-1][64:96]==packet(211,origin,anchor,anchor)
 for at,value in [(0,0),(1,212),(2,1),(3,8),(4,1),(7,1)]:
  bad=bytearray(packet());bad[at]=value;assert emit(2,bytes(bad))==2
 for n in [0,1,31,33,1452]:assert emit(2,packet(),n=n)==2
 cases.append('in-place exact 32-byte request reply, origin echo and malformed header/length rejection')
 begin();sample();assert not model.synced;sample();assert model.synced and model.adjustments==1
 before=model.ntp;sample(16);sample(16);assert model.adjustments==2 and model.ntp-before==int(Fraction(100+2,1000)*Q)
 cases.append('two-sample initial clock step followed by an eighth-gain small correction without setting the system clock')
 # Establish a low-delay window, then reject a slower two-sample pick.
 sample(8,10);sample(8,10);adjust=model.adjustments;sample(90,80);sample(90,80);assert model.adjustments==adjust
 cases.append('minimum-delay history rejects a higher RTT correction')
 begin();assert emit(1)==0;t=model.pending;assert emit(1,at=now+20)==1
 assert emit(2,packet(211,t+1,t,t))==3
 assert emit(2,packet(211,t,t+Q,t+2*Q))==2
 assert emit(2,packet(211,t,t+100000*Q,t+100000*Q))==2
 assert emit(2,packet(211,t,t,t),at=now+1000)==3
 assert emit(1)==0;assert model.pending!=t
 cases.append('unexpired requests cannot be overwritten; stale origin, expired, negative RTT and excessive skew replies do not synchronize')
 begin(0xfffffff0,seed=MASK-20*Q//1000);sample(-100,40);sample(-100,40);assert model.synced;assert emit(3,at=now+100)==0
 cases.append('2036 NTP-era and 32-bit millisecond rollover support signed corrections')
 begin();assert emit(3,at=61001)==3 and not model.active
 begin();assert emit(3,at=999)==3 and not model.active
 cases.append('excessive monotonic gap or backward clock retires the old clock')
 begin();before=model.ntp
 for _ in range(1000):assert emit(3,at=now+1)==0
 assert model.ntp-before==Q and model.rem==0
 cases.append('one thousand 1ms ticks preserve one exact NTP second without accumulated truncation')
 rng=random.Random(0x415a4552);begin()
 for i in range(500):
  if i%29==0:emit(2,bytes(rng.randrange(256) for _ in range(32)))
  sample(rng.randrange(-100,101),rng.randrange(2,101))
 assert model.samples==500 and model.synced;emit(4)
 cases.append('500 deterministic independently modeled delay/skew samples with malformed packet interleaving')
 (folder/'timing-commands.bin').write_bytes(b''.join(commands));(folder/'timing-expected.bin').write_bytes(b''.join(results))
 meta=dict(commands=len(commands),commandBytes=64,resultBytes=128,contextBytes=144,groups=len(cases),checks=cases,commandsSHA256=hashlib.sha256(b''.join(commands)).hexdigest(),expectedSHA256=hashlib.sha256(b''.join(results)).hexdigest(),fixtureOnly=True)
 (folder/'timing-vectors.json').write_text(json.dumps(meta,indent=2)+'\n');return meta
