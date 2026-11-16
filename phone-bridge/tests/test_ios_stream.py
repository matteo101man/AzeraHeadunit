"""Production ARM USBmux + PSK channel with independent fragmented USB peer."""
from pathlib import Path
import hashlib,hmac,json,secrets,struct,subprocess,sys
from cryptography.hazmat.primitives import hashes
from cryptography.hazmat.primitives.kdf.hkdf import HKDF
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305
ROOT=Path(__file__).resolve().parents[2];OUT=ROOT/'phone-bridge/build/ios-stream';OUT.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
source='''#include "../../ce/ios-stream.c"
#include "../../../pc-access/channel.c"
extern int LabRead(void*,uint8_t*,uint32_t,uint32_t*);
extern int LabWrite(void*,const uint8_t*,uint32_t,uint32_t*);
extern int LabRandom(void*,uint8_t*,uint32_t);
extern uint32_t LabClock(void*);
static IOS_STREAM stream;static uint32_t lease=71;
uint32_t Begin(const uint8_t*k){IOS_STREAM_IO io={0,LabRead,LabWrite,LabRandom,LabClock,&lease};return ios_stream_begin(&stream,&io,71,k,32414);}
uint32_t Read(uint8_t*p,uint32_t*n){return ios_stream_read_record(&stream,p,n);}
uint32_t Write(const uint8_t*p,uint32_t n){return ios_stream_write_record(&stream,p,n);}
uint32_t Revoke(void){lease++;return 0;}
uint32_t Closed(void){uint32_t i;if(stream.active||stream.channel.ready)return 0;for(i=0;i<sizeof stream.packet;i++)if(stream.packet[i])return 0;for(i=0;i<sizeof stream.record;i++)if(stream.record[i])return 0;return 1;}
'''
(OUT/'harness.c').write_text(source)
(OUT/'imports.s').write_text('.syntax unified\n.arm\n'+''.join('.global '+n+'\n'+n+':\nbx lr\n' for n in ['LabRead','LabWrite','LabRandom','LabClock']))
(OUT/'layout.ld').write_text('ENTRY(Begin)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe';archive=ROOT/'carplay-ce/build/crypto/libazera-crypto.a';common=[zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O2','-ffreestanding','-fno-builtin']
for cmd in [common+['-c',OUT/'harness.c','-o',OUT/'harness.o'],common+['-c',OUT/'imports.s','-o',OUT/'imports.o'],[zig,'build-exe',OUT/'harness.o',OUT/'imports.o',archive,'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',OUT/'layout.ld','-fentry=Begin','-femit-bin='+str(OUT/'harness.elf')]]:
 r=subprocess.run(list(map(str,cmd)),capture_output=True);assert not r.returncode,r.stderr.decode()[-4000:]
with (OUT/'harness.elf').open('rb') as f:
 e=ELFFile(f);symbols={s.name:s['st_value'] for s in e.get_section_by_name('.symtab').iter_symbols()};sections=[(s['sh_addr'],s.data()) for s in e.iter_sections() if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS']
REGS=[UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3];key=bytes(range(32));plain=bytes((i*37)&255 for i in range(32768))
class VM:
 def __init__(self,bad_key=False,bad_tag=False):
  self.u=Uc(UC_ARCH_ARM,UC_MODE_ARM);self.u.mem_map(0x10000,0x1000000)
  for addr,data in sections:self.u.mem_write(addr,data)
  self.u.mem_write(0x600000,key);self.hooks={symbols[n]:n for n in ['LabRead','LabWrite','LabRandom','LabClock']};self.u.hook_add(UC_HOOK_CODE,self.hook)
  self.incoming=bytearray();self.outgoing=bytearray();self.application=bytearray();self.stage=0;self.host_next=1;self.peer_seq=778;self.now=100;self.bad_key=bad_key;self.bad_tag=bad_tag;self.read_fail=False;self.stopped=False;self.reads=0;self.writes=0
 def tcp(self,payload=b'',syn=False):
  tcp=struct.pack('>HHIIBBHHH',32414,1,777 if syn else self.peer_seq,self.host_next,0x50,0x12 if syn else 0x10,256,0,0)
  self.incoming+=struct.pack('>IIIHH',6,36+len(payload),0xfaceface,0,0)+tcp+payload
  if not syn:self.peer_seq+=len(payload)
 def packet(self,p):
  protocol=struct.unpack_from('>I',p)[0]
  if protocol==0:self.incoming+=p;return
  if protocol==2:assert p[-1]==7;return
  assert protocol==6 and p[16:20]==struct.pack('>HH',1,32414)
  seq,ack=struct.unpack_from('>II',p,20)
  if p[29]==2:self.tcp(syn=True);return
  assert p[29]==16
  payload=p[36:]
  if not payload:return
  assert seq==self.host_next;self.host_next+=len(payload);self.application+=payload
  if self.stage==0 and len(self.application)>=40:
   hello=bytes(self.application[:40]);del self.application[:40];assert hello[:8]==b'AZPC0001';self.transcript=hello+secrets.token_bytes(32)
   proof=hmac.digest(key,self.transcript+b'P','sha512')
   if self.bad_key:proof=bytes([proof[0]^1])+proof[1:]
   self.tcp(self.transcript[40:]+proof);self.stage=1
  if self.stage==1 and len(self.application)>=64:
   proof=bytes(self.application[:64]);del self.application[:64];assert proof==hmac.digest(key,self.transcript+b'C','sha512')
   self.rx=HKDF(hashes.SHA512(),32,self.transcript,b'AZPC CE to PC v1').derive(key);self.tx=HKDF(hashes.SHA512(),32,self.transcript,b'AZPC PC to CE v1').derive(key)
   records=bytearray()
   for sequence,data in enumerate([b'',b'actual protocol fixture',plain]):
    header=struct.pack('<IQ',len(data),sequence);records+=header+ChaCha20Poly1305(self.tx).encrypt(bytes(4)+header[4:],data,header)
   if self.bad_tag:records[27]^=1
   self.tcp(records);self.stage=2
  if self.stage==2 and self.application:
   assert len(self.application)==28;header=bytes(self.application[:12]);assert struct.unpack('<IQ',header)==(0,0)
   assert ChaCha20Poly1305(self.rx).decrypt(bytes(4)+header[4:],bytes(self.application[12:]),header)==b'';self.application.clear();self.stopped=True
 def hook(self,u,pc,size,_):
  if pc not in self.hooks:return
  name=self.hooks[pc];a=[u.reg_read(r) for r in REGS];value=1
  if name=='LabClock':value=self.now
  elif name=='LabRandom':u.mem_write(a[1],secrets.token_bytes(a[2]))
  elif name=='LabRead':
   self.reads+=1;n=0 if self.read_fail else min(a[2],len(self.incoming),61)
   if n:u.mem_write(a[1],bytes(self.incoming[:n]));del self.incoming[:n]
   u.mem_write(a[3],struct.pack('<I',n));value=int(n>0)
  elif name=='LabWrite':
   self.writes+=1;n=min(a[2],37);self.outgoing+=u.mem_read(a[1],n);u.mem_write(a[3],struct.pack('<I',n))
   while len(self.outgoing)>=8:
    total=struct.unpack_from('>I',self.outgoing,4)[0];assert 8<=total<=65536
    if len(self.outgoing)<total:break
    p=bytes(self.outgoing[:total]);del self.outgoing[:total];self.packet(p)
  u.reg_write(UC_ARM_REG_R0,value);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
 def call(self,name,*args):
  for r,v in zip(REGS,list(args)+[0]*4):self.u.reg_write(r,v)
  self.u.reg_write(UC_ARM_REG_SP,0xfff000);self.u.reg_write(UC_ARM_REG_LR,0x1000000);self.u.emu_start(symbols[name],0x1000000,count=50000000);assert self.u.reg_read(UC_ARM_REG_PC)==0x1000000;return self.u.reg_read(UC_ARM_REG_R0)
 def receive(self):
  r=self.call('Read',0x610000,0x620000);n=struct.unpack('<I',self.u.mem_read(0x620000,4))[0];return r,bytes(self.u.mem_read(0x610000,n))
v=VM();assert v.call('Begin',0x600000)==0
for expected in [b'',b'actual protocol fixture',plain]:assert v.receive()==(0,expected)
assert v.call('Write',0,0)==0 and v.stopped
v=VM(bad_key=True);assert v.call('Begin',0x600000)==3 and v.call('Closed')
v=VM(bad_tag=True);assert v.call('Begin',0x600000)==0;assert v.receive()[0]==3 and v.call('Closed');assert bytes(v.u.mem_read(0x610000,32768))==bytes(32768)
v=VM();assert v.call('Begin',0x600000)==0;v.call('Revoke');assert v.receive()[0]==4 and v.call('Closed')
v=VM();assert v.call('Begin',0x600000)==0;v.read_fail=True;assert v.receive()[0]==1 and v.call('Closed')
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
report=dict(passed=True,compiledARM=True,partialUSBReadMax=61,partialUSBWriteMax=37,coalescedRecordsAndKeepalives=True,largePlaintextBytes=len(plain),independentHKDFAndAEAD=True,wrongKeyAndTagRejected=True,staleLeaseRejected=True,earlyIOFailureWipesOutput=True,authenticatedStop=True,sourceSHA256={str(p.relative_to(ROOT)):sha(p) for p in [Path(__file__),ROOT/'phone-bridge/ce/ios-stream.c',ROOT/'phone-bridge/ce/ios-stream.h',ROOT/'iphone-usb/core/wire.h',ROOT/'pc-access/channel.c',ROOT/'pc-access/channel.h',archive]},actualIOSVMTested=False,nativeCEUSBAPIsTested=False,physicalPhoneTested=False)
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
