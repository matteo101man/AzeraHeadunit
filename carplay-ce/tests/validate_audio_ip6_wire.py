"""Production ARM audio owner through actual lwIP and independent Ethernet bytes."""
from pathlib import Path
import ipaddress
parent=Path(__file__).with_name('validate_audio_ip6.py');text=parent.read_text().split('def meta():',1)[0]
# Build the same harness without its UDP stubs and link the verified lwIP archive.
network_path=Path(__file__).resolve().parents[1]/'build/ip6/build.json'
import json,hashlib
network=json.loads(network_path.read_text());assert network['passed']
ROOT=Path(__file__).resolve().parents[2];sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
for name,h in network['sourceSHA256'].items():assert sha(ROOT/name)==h,name
network_archive=Path(network['archive']);assert sha(network_archive)==network['archiveSHA256']
# The parent builds via the packet harness bootstrap; rewrite that bootstrap
# before evaluation, rather than touching any existing proof/artifact.
packet_parent=Path(__file__).with_name('validate_audio_stream.py')
source=packet_parent.read_text().split('def meta():',1)[0]
source=source.replace("OUT=HERE/'build/audio-stream-tests'","OUT=HERE/'build/audio-ip6-wire-tests'")
source=source.replace("sources=[HERE/'audio-stream.c',HERE/'tests/audio-stream-arm.c']","sources=[HERE/'audio-stream.c',HERE/'audio-ip6.c',HERE/'tests/audio-ip6-arm.c']")
source=source.replace("'-ffreestanding','-fno-builtin'","'-ffreestanding','-fno-builtin','-DCP_AUDIO_REAL_IP6=1'")
source=source.replace("*objects,archive,'-target'",f"*objects,archive,Path({str(network_archive)!r}),'-target'")
exec(compile(source,str(packet_parent),'exec'))
for p in [parent,packet_parent,HERE/'audio-ip6.h',HERE/'ip6.h',network_path,network_archive]:pins[str(p.relative_to(ROOT))]=sha(p)
pins.update(network['sourceSHA256'])
from unicorn.arm_const import UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3
def invoke(name,*args):
 regs=[UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3]
 for r in regs:u.reg_write(r,0)
 for r,a in zip(regs,args):u.reg_write(r,a)
 for i,a in enumerate(args[4:]):u.mem_write(0x40ff000+i*4,struct.pack('<I',a))
 u.reg_write(UC_ARM_REG_SP,0x40ff000);u.reg_write(UC_ARM_REG_LR,0x300000);u.emu_start(sym[name],0x300000,count=10000000);assert u.reg_read(UC_ARM_REG_PC)==0x300000,name;return u.reg_read(UC_ARM_REG_R0)
MAC,FRAME,N,FROM,PORT=0x4001000,0x4002000,0x4003000,0x4004000,0x4005000
own_mac=bytes.fromhex('02a0b0c0d0e0');phone_mac=bytes.fromhex('02123456789a');own=ipaddress.IPv6Address('fe80::a0:b0ff:fec0:d0e0').packed;peer=ipaddress.IPv6Address('fe80::1').packed
def checksum(p):
 if len(p)&1:p+=b'\0'
 total=sum(struct.unpack('!'+str(len(p)//2)+'H',p))
 while total>>16:total=(total&65535)+(total>>16)
 return (~total)&65535
def ethernet(p,proto=17,src=peer,dst=own,hop=64):return own_mac+phone_mac+b'\x86\xdd'+struct.pack('!IHBB',6<<28,len(p),proto,hop)+src+dst+p
def udp(p,dport=45403,sport=7001,src=peer,bad=False):
 body=struct.pack('!HHHH',sport,dport,8+len(p),0)+p;value=checksum(src+own+struct.pack('!I3xB',len(body),17)+body) or 65535
 return ethernet(body[:6]+struct.pack('!H',value^int(bad))+body[8:],src=src)
def inject(p):u.mem_write(FRAME,p);assert invoke('cp_ip6_input',FRAME,len(p))==0
def drain():
 frames=[]
 while True:
  r=invoke('cp_ip6_output',FRAME,1514,N)
  if r==1:return frames
  assert r==0;frames.append(bytes(u.mem_read(FRAME,struct.unpack('<I',u.mem_read(N,4))[0])))
def meta():call(8);return struct.unpack('<32I',raw('meta',128))
def rtp(payload,nonce=0):
 h=struct.pack('>BBHII',0x80,100,nonce,nonce*320,0);return h+ChaCha20Poly1305(bytes(range(32))).encrypt(bytes(4)+struct.pack('<Q',nonce),payload,h[4:])+struct.pack('<Q',nonce)
def view():assert call(4)==0;return bytes(u.mem_read(word('view'),word('view_bytes')))
call(9);u.mem_write(MAC,own_mac);assert invoke('cp_ip6_start',MAC,1000,sym['random_number'])==0
invoke('cp_ip6_tick',2001);invoke('cp_ip6_tick',3001);drain()
assert invoke('cp_ip6_udp_open',0,5353)==0 and invoke('cp_ip6_udp_open',1,45401)==0
pcm=struct.pack('>320h',*[i-160 for i in range(320)]);wire=rtp(pcm);cases=[]
assert call(0)==call(2)==0;inject(udp(wire));assert call(1)==1 and not meta()[18]
assert call(3)==0 and call(4)==1
inject(udp(wire,bad=True));assert call(1)==1 and not meta()[5]
inject(udp(wire,src=ipaddress.IPv6Address('fe80::2').packed));assert call(1)==1 and meta()[6]==1
inject(udp(wire));assert call(1)==0 and view()==pcm;assert call(5)==0
inject(udp(wire));assert call(1)==1 and meta()[6]==2
cases.append('actual lwIP enforces IPv6 UDP checksums; pre-RECORD, foreign-address and replayed packets cannot produce PCM')
inject(udp(b'control only',dport=45404));assert call(1)==1 and meta()[7]==1 and call(4)==1
# Corrupt AEAD while preserving the independent UDP checksum.
tampered=bytearray(rtp(pcm,1));tampered[20]^=1;inject(udp(tampered));assert call(1)==1
inject(udp(rtp(pcm,1)));assert call(1)==0 and view()==pcm and meta()[25]==1;assert call(5)==0
cases.append('authenticated decryption and nonce tracking run after actual network validation; control UDP never becomes PCM')
u.mem_write(sym['payload'],pcm);assert call(6)==0;before=drain()
icmp=bytes([136,0,0,0])+struct.pack('!I',0x60000000)+peer+bytes([2,1])+phone_mac
icmp=icmp[:2]+struct.pack('!H',checksum(peer+own+struct.pack('!I3xB',len(icmp),58)+icmp))+icmp[4:]
inject(ethernet(icmp,58,hop=255));frames=before+drain();audio=[f for f in frames if f[20]==17]
assert len(audio)==1
frame=audio[0];assert frame[:6]==phone_mac and frame[22:38]==own and frame[38:54]==peer
payload=frame[54:];assert struct.unpack('!HHHH',payload[:8])[:3]==(45403,7001,684)
assert checksum(own+peer+struct.pack('!I3xB',len(payload),17)+payload)==0
p=payload[8:];assert len(p)==676 and int.from_bytes(p[-8:],'little')==0
assert ChaCha20Poly1305(bytes(range(32,64))).decrypt(bytes(4)+p[-8:],p[12:-8],p[4:12])==pcm
(OUT/'uplink-ethernet.bin').write_bytes(frame);(OUT/'downlink-ethernet.bin').write_bytes(udp(wire))
cases.append('uplink crosses real neighbor discovery and Ethernet/IPv6/UDP; independent checksum, destination, input key and PCM verification pass')
assert call(7)==7
for cycle in range(6):
 # Caller replaces stream keys each lifetime; no restarting nonces on old keys.
 call(9);fresh=bytes([(cycle+1)*7])*64;u.mem_write(sym['keys'],fresh)
 assert call(0)==call(2)==call(3)==0;assert call(7)==7
assert invoke('cp_ip6_udp_open',2,45403)==0 and invoke('cp_ip6_udp_open',3,45404)==0
assert invoke('cp_ip6_udp_open',0,5353)==2 and invoke('cp_ip6_udp_open',1,45401)==2
invoke('cp_ip6_stop')
cases.append('all four production UDP slots coexist; audio cleanup/reopen leaves discovery/timing reservations intact across six fresh-key lifetimes')
report=dict(passed=True,compiledARM=True,groups=len(cases),checks=cases,sourceSHA256=pins,ARM_SHA256=sha(OUT/'harness.elf'),realLwIP=True,UDPBoundaryMocked=False,independentEthernetChecksum=True,downlinkSHA256=sha(OUT/'downlink-ethernet.bin'),uplinkSHA256=sha(OUT/'uplink-ethernet.bin'),RTSPIntegrated=False,nativeCETested=False,physicalPhoneTested=False,scope='Production ARM owner plus unchanged lwIP IPv6/UDP with independent synthetic Ethernet/AEAD peer. No OS sockets or UDP stubs. Does not establish RTSP/audio negotiation, native wave playback over network, real iPhone, MFi or factory routing.')
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
