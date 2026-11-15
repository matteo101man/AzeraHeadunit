"""Execute current production ARM IPv6 backend; independently construct wire packets."""
from pathlib import Path
import hashlib,ipaddress,json,struct,sys
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
native_path=HERE/'build/ip6-tests/native-validation.json';native=json.loads(native_path.read_text());assert native['passed']
for name,digest in native['sourceSHA256'].items():assert sha(ROOT/name)==digest,name
elf_path=Path(native['run'])/'build/collector.elf'
with elf_path.open('rb') as f:
 e=ELFFile(f);symbols={s.name:s['st_value'] for s in e.get_section_by_name('.symtab').iter_symbols()};sections=[(s['sh_addr'],s.data()) for s in e.iter_sections() if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS']
REGS=[UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3]
MAC,ADDR,PREF,FRAME,N,PAYLOAD,OUT,FROM,PORT,ERR=0x710000,0x710020,0x710040,0x720000,0x721000,0x730000,0x740000,0x742000,0x743000,0x744000
own_mac=b'\x02\xa0\xb0\xc0\xd0\xe0';own=ipaddress.IPv6Address('fe80::a0:b0ff:fec0:d0e0').packed;peer=ipaddress.IPv6Address('fe80::1').packed
class VM:
 def __init__(self):
  self.u=Uc(UC_ARCH_ARM,UC_MODE_ARM);self.u.mem_map(0x10000,0x500000);self.u.mem_map(0x700000,0x100000);self.rand=12345
  for p,data in sections:self.u.mem_write(p,data)
  self.u.mem_write(MAC,own_mac);self.u.mem_write(ADDR,peer);self.u.hook_add(UC_HOOK_CODE,self.hook)
 def put(self,p,n):self.u.mem_write(p,struct.pack('<I',n))
 def word(self,p):return struct.unpack('<I',self.u.mem_read(p,4))[0]
 def hook(self,u,pc,size,data):
  if pc==symbols['CeGenRandom']:
   assert u.reg_read(UC_ARM_REG_R0)==4;self.rand=(1664525*self.rand+1013904223)&0xffffffff;self.put(u.reg_read(UC_ARM_REG_R1),self.rand)
   u.reg_write(UC_ARM_REG_R0,1);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
 def call(self,name,*args):
  for reg in REGS:self.u.reg_write(reg,0)
  for reg,n in zip(REGS,args):self.u.reg_write(reg,n)
  for i,n in enumerate(args[4:]):self.put(0x7ff000+i*4,n)
  self.u.reg_write(UC_ARM_REG_SP,0x7ff000);self.u.reg_write(UC_ARM_REG_LR,0x600000)
  self.u.emu_start(symbols[name],0x600000,count=10000000);assert self.u.reg_read(UC_ARM_REG_PC)==0x600000,name
  return self.u.reg_read(UC_ARM_REG_R0)
 def start(self,now=10000):assert self.call('cp_ip6_start',MAC,now,symbols['random_number'])==0
 def drain(self):
  frames=[]
  while True:
   r=self.call('cp_ip6_output',FRAME,1514,N)
   if r==1:break
   assert r==0;frames.append(bytes(self.u.mem_read(FRAME,self.word(N))))
  return frames
def checksum(data):
 if len(data)%2:data+=b'\0'
 total=sum(struct.unpack('!'+str(len(data)//2)+'H',data))
 while total>>16:total=(total&65535)+(total>>16)
 return (~total)&65535
def udp_frame(payload,bad=False):
 udp=struct.pack('!HHHH',45123,45200,8+len(payload),0)+payload
 pseudo=peer+own+struct.pack('!I3xB',len(udp),17)
 value=checksum(pseudo+udp) or 65535
 udp=udp[:6]+struct.pack('!H',value^1 if bad else value)+udp[8:]
 return own_mac+b'\x02\x12\x34\x56\x78\x9a\x86\xdd'+struct.pack('!IHBB',6<<28,len(udp),17,64)+peer+own+udp
cases=[];x=VM()
for mac,random in [(b'\0'*6,symbols['random_number']),(b'\x01'+b'\0'*5,symbols['random_number']),(own_mac,0)]:
 x.u.mem_write(MAC,mac);assert x.call('cp_ip6_start',MAC,10000,random)==2
x.u.mem_write(MAC,own_mac);x.start();assert x.call('cp_ip6_start',MAC,10000,symbols['random_number'])==2
assert x.call('cp_ip6_address',FROM,PREF)==0 and bytes(x.u.mem_read(FROM,16))==own
x.call('cp_ip6_tick',11001);x.call('cp_ip6_tick',12001);assert x.call('cp_ip6_address',FROM,PREF)==0 and x.word(PREF)==1
x.drain();cases.append('Reject zero/multicast MAC, missing entropy and duplicate starts; derive EUI-64 and complete DAD using timer input')
for n,ether in [(13,b'\x86\xdd'),(1515,b'\x86\xdd'),(60,b'\x08\0')]:
 x.u.mem_write(FRAME,b'\0'*12+ether+b'\0'*60);assert x.call('cp_ip6_input',FRAME,n)==2
assert x.call('cp_ip6_udp_open',4,45200)==2 and x.call('cp_ip6_udp_open',0,45200)==0 and x.call('cp_ip6_udp_open',0,45200)==2
for bad in [True,False]:
 frame=udp_frame(bytes(range(200)),bad);x.u.mem_write(FRAME,frame);assert x.call('cp_ip6_input',FRAME,len(frame))==0
 if bad:assert x.call('cp_ip6_udp_read',0,OUT,200,N,FROM,PORT)==1
 else:
  x.u.mem_write(OUT,b'\xa5'*220);assert x.call('cp_ip6_udp_read',0,OUT,199,N,FROM,PORT)==3 and x.word(N)==0 and bytes(x.u.mem_read(OUT,220))==b'\xa5'*220
  assert x.call('cp_ip6_udp_read',0,OUT,200,N,FROM,PORT)==0 and x.word(N)==200
  assert bytes(x.u.mem_read(OUT,220))==bytes(range(200))+b'\xa5'*20 and bytes(x.u.mem_read(FROM,16))==peer
  assert struct.unpack('<H',x.u.mem_read(PORT,2))[0]==45123
cases.append('Reject invalid Ethernet bounds/type; enforce IPv6 UDP checksum, retain short-buffer datagram and preserve output sentinels')
frame=udp_frame(b'queued before close');x.u.mem_write(FRAME,frame);assert x.call('cp_ip6_input',FRAME,len(frame))==0
assert x.call('cp_ip6_udp_close',4)==2 and x.call('cp_ip6_udp_close',0)==0 and x.call('cp_ip6_udp_close',0)==0
assert x.call('cp_ip6_udp_open',0,45200)==0 and x.call('cp_ip6_udp_read',0,OUT,200,N,FROM,PORT)==1 and x.word(N)==0
frame=udp_frame(b'fresh after reopen');x.u.mem_write(FRAME,frame);assert x.call('cp_ip6_input',FRAME,len(frame))==0
assert x.call('cp_ip6_udp_read',0,OUT,200,N,FROM,PORT)==0 and bytes(x.u.mem_read(OUT,x.word(N)))==b'fresh after reopen'
cases.append('UDP close is bounded/idempotent, releases the port and discards an unread datagram before same-slot reopening')
x.u.mem_write(ADDR,ipaddress.IPv6Address('ff02::fb').packed);x.u.mem_write(PAYLOAD,b'bounded IPv6')
assert x.call('cp_ip6_udp_send',0,ADDR,5353,PAYLOAD,1453)==3
x.drain()
for i in range(16):assert x.call('cp_ip6_udp_send',0,ADDR,5353,PAYLOAD,12)==0
assert x.call('cp_ip6_udp_send',0,ADDR,5353,PAYLOAD,12)==1
x.u.mem_write(OUT,b'\xa5'*1514);assert x.call('cp_ip6_output',OUT,1,N)==3 and x.word(N)==0 and bytes(x.u.mem_read(OUT,1514))==b'\xa5'*1514
frames=x.drain();assert len(frames)==16
for frame in frames:
 assert frame[:6]==b'\x33\x33\0\0\0\xfb' and frame[62:]==b'bounded IPv6'
 udp=frame[54:];assert checksum(frame[22:54]+struct.pack('!I3xB',len(udp),17)+udp)==0
cases.append('16-frame transmit capacity returns backpressure without overwrite; verify multicast MAC, complete UDP payload and independently calculated checksum')
assert x.call('cp_ip6_tcp_write',0,PAYLOAD,12,N)==1 and x.word(N)==0
assert x.call('cp_ip6_tcp_connect',4,ADDR,1234)==2
for cycle in range(8):
 x.call('cp_ip6_stop');now=20000+cycle*4000;x.start(now);x.call('cp_ip6_tick',now+1001);x.call('cp_ip6_tick',now+2001)
 x.u.mem_write(ADDR,peer)
 for slot in range(4):
  r=x.call('cp_ip6_tcp_connect',slot,ADDR,45124);assert r==0,(cycle,slot,r)
 for slot in range(4):x.call('cp_ip6_tcp_abort',slot);assert x.call('cp_ip6_tcp_state',slot,ERR)==0
x.call('cp_ip6_stop');assert x.call('cp_ip6_output',FRAME,1514,N)==2 and x.call('cp_ip6_input',FRAME,60)==2
assert x.call('cp_ip6_udp_close',0)==0
cases.append('Four TCP slots abort and restart across eight lifecycles without exhausting pools; inactive interfaces refuse input/output')
out=HERE/'build/ip6-tests';report=dict(passed=True,compiledARM=True,cases=cases,nativeProofSHA256=sha(native_path),ELFSHA256=sha(elf_path),producerSHA256=sha(Path(__file__)),scope='Production ARM lwIP/wrapper from native proof, explicit entropy fixture and independent Ethernet/IPv6/UDP checksum oracle. Native Linux TCP interoperability remains separate.')
(out/'arm-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
