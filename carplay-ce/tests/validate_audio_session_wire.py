"""Paired encrypted RTSP admission followed by real lwIP audio Ethernet on ARM."""
from pathlib import Path
import json,hashlib,re,ipaddress,subprocess
ROOT=Path(__file__).resolve().parents[2];HERE=ROOT/'carplay-ce';OUT=HERE/'build/audio-session-wire-tests';OUT.mkdir(parents=True,exist_ok=True)
network_path=HERE/'build/ip6/build.json';network=json.loads(network_path.read_text());sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest();assert network['passed'];network_archive=Path(network['archive']);assert sha(network_archive)==network['archiveSHA256']
for n,h in network['sourceSHA256'].items():assert sha(ROOT/n)==h,n
parent=HERE/'tests/validate_audio_session.py';harness=HERE/'tests/audio-session-arm.c';fixture=harness.read_text()
fixture,n=re.subn(r'^uint32_t cp_ip6_udp_(?:open|close|read|send)[^\n]*\n','',fixture,flags=re.M);assert n==4
names=['state','peer','listen','unlisten','read','write','close','abort']
fixture+='\nuint32_t network_random(void){return 12345;}\n';(OUT/'fixture.c').write_text(fixture)
# The original wrapper object contains both TCP and UDP. Keep its exact UDP
# source and rename only the unused TCP exports when compiling this fixture;
# the control peer/listener boundary remains the explicitly mocked harness.
network_wrapper=OUT/'ip6-udp.o';defines=['-Dcp_ip6_tcp_'+name+'=fixture_unused_tcp_'+name for name in names]
command=[ROOT/'analysis/collector-tools/ziglang/zig.exe','cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O1','-ffreestanding','-fshort-wchar','-fno-builtin','-fno-pic','-fno-stack-protector','-fno-unwind-tables','-fno-asynchronous-unwind-tables',*defines,'-I'+str(HERE/'ip6-port'),'-I'+str(HERE/'third_party/lwip/src/include'),'-c',HERE/'ip6.c','-o',network_wrapper]
r=subprocess.run([str(x) for x in command],capture_output=True);assert not r.returncode,r.stderr.decode(errors='replace')
text=parent.read_text().split('\ncases=[]',1)[0]
# Expand the parent's session bootstrap before building a separate wire harness.
bootstrap=(HERE/'tests/validate_session_setup.py').read_text().split('\ncases=[]',1)[0]
bootstrap=bootstrap.replace("OUT=HERE/'build/session-setup-tests'","OUT=HERE/'build/audio-session-wire-tests'")
bootstrap=bootstrap.replace("'session-setup.c','tests/session-setup-arm.c'","'session-setup.c','audio-stream.c','audio-offer.c','audio-ip6.c','audio-session.c','build/audio-session-wire-tests/fixture.c'")
bootstrap=bootstrap.replace("'-fno-builtin','-I',HERE","'-fno-builtin','-I',HERE,'-I',HERE/'tests'")
bootstrap=bootstrap.replace("*objects,base.srp_archive,base.archive,'-target'",f"*objects,base.srp_archive,base.archive,Path({str(network_wrapper)!r}),Path({str(network_archive)!r}),'-target'")
anchor="exec(compile(source,str(parent),'exec'))";assert text.count(anchor)==1;text=text.replace(anchor,"exec(compile(bootstrap,str(parent),'exec'))")
exec(compile(text,str(parent),'exec'))
for p in [harness,HERE/'tests/validate_session_setup.py',HERE/'tests/validate_audio_session.py',network_path,network_archive,network_wrapper]:pins[str(p.relative_to(ROOT))]=sha(p)
pins.update(network['sourceSHA256'])
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
def invoke(name,*args):
 regs=[UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3]
 for r in regs:base.u.reg_write(r,0)
 for r,a in zip(regs,args):base.u.reg_write(r,a)
 for i,a in enumerate(args[4:]):base.u.mem_write(0x7ff000+i*4,struct.pack('<I',a))
 base.u.reg_write(UC_ARM_REG_SP,0x7ff000);base.u.reg_write(UC_ARM_REG_LR,0x500000);base.u.emu_start(base.symbols[name],0x500000,count=10000000);assert base.u.reg_read(UC_ARM_REG_PC)==0x500000;return base.u.reg_read(UC_ARM_REG_R0)
MAC,FRAME,N=0x710000,0x720000,0x721000
own_mac=bytes.fromhex('02a0b0c0d0e0');phone_mac=bytes.fromhex('02123456789a');own=ipaddress.IPv6Address('fe80::a0:b0ff:fec0:d0e0').packed;peer=ipaddress.IPv6Address('fe80::1').packed
def checksum(p):
 if len(p)&1:p+=b'\0'
 value=sum(struct.unpack('!'+str(len(p)//2)+'H',p))
 while value>>16:value=(value&65535)+(value>>16)
 return (~value)&65535
def ethernet(p,dport=45500,bad=False,src=peer):
 udp=struct.pack('!HHHH',7001,dport,len(p)+8,0)+p;check=checksum(src+own+struct.pack('!I3xB',len(udp),17)+udp) or 65535;udp=udp[:6]+struct.pack('!H',check^int(bad))+udp[8:]
 return own_mac+phone_mac+b'\x86\xdd'+struct.pack('!IHBB',6<<28,len(udp),17,64)+src+own+udp
def inject(p):base.u.mem_write(FRAME,p);assert invoke('cp_ip6_input',FRAME,len(p))==0
def init_network():
 base.u.mem_write(MAC,own_mac);assert invoke('cp_ip6_start',MAC,1000,base.symbols['network_random'])==0;invoke('cp_ip6_tick',2001);invoke('cp_ip6_tick',3001)
 assert invoke('cp_ip6_udp_open',3,5353)==0
def stopped():return audio()[3:7]==[0,0,0,0] and call(64)==1
cases=[];start();init_network();rpc();p,t=prepared(framesPerPacket=320)
wire=ethernet(packet());inject(wire);assert call(40)==0 and call(61)==1;assert advance(t,len(p)-1)==0 and not audio()[5];assert advance(t,1)==0 and audio()[5] and not audio()[6]
p,t=stage(b'','RECORD',out=b'');assert advance(t,len(p)-1)==0 and not audio()[6];assert advance(t,1)==0 and audio()[6] and call(61)==1
inject(wire);assert call(40)==0;pcm,token=output();assert pcm==struct.pack('>320h',*[i-160 for i in range(320)]);assert call(62)==0
cases.append('real pair-verify and encrypted RTSP replies gate actual lwIP audio sockets; pre-RECORD Ethernet is flushed and first authenticated PCM matches')
inject(wire);assert call(40)==0 and call(61)==1
inject(ethernet(packet(counter=1),bad=True));assert call(40)==0 and call(61)==1
inject(ethernet(packet(counter=1),src=ipaddress.IPv6Address('fe80::2').packed));assert call(40)==0 and call(61)==1
inject(ethernet(packet(counter=1)));assert call(40)==0 and output()[0]==pcm;assert call(62)==0
cases.append('actual network checksum, authenticated peer, AEAD and replay barriers compose under keys derived from the independent phone handshake')
rpc(screen,out=screen_reply);assert audio()[10:12]==[1,1]
rpc(bp(dict(streams=[dict(type=100,streamConnectionID=72)])),'TEARDOWN',out=b'');assert stopped() and audio()[10:12]==[1,1] and call(60)
inject(ethernet(packet(counter=2)));assert call(40)==0 and call(61)==7
rpc(audio_offer('72'),status=500,out=b'');rpc(audio_offer(73,framesPerPacket=320),out=audio_reply(73));assert audio()[6]
inject(ethernet(packet()));assert call(40)==0 and call(61)==1
fresh=ethernet(packet(73));inject(fresh);assert call(40)==0 and output()[0]==pcm and audio()[15]>token;assert call(62)==0
cases.append('audio teardown closes real ports while screen/start survive; reused ID and old-key packets cannot enter a fresh-ID stream')
rpc(b'','TEARDOWN',out=b'');assert stopped() and not call(60)
assert invoke('cp_ip6_udp_open',0,45500)==0 and invoke('cp_ip6_udp_open',1,45501)==0 and invoke('cp_ip6_udp_open',2,45401)==0
assert invoke('cp_ip6_udp_open',3,5353)==2
call(6);invoke('cp_ip6_stop')
cases.append('full teardown releases audio and timing UDP slots without touching independently reserved discovery; final control stop retires the composite owner')
(OUT/'negotiated-downlink.bin').write_bytes(wire);(OUT/'fresh-downlink.bin').write_bytes(fresh)
report=dict(passed=True,protocolTraceSHA256=save_trace(),compiledARM=True,groups=len(cases),checks=cases,sourceSHA256=pins,armSHA256=sha(OUT/'harness.elf'),actualPairVerify=True,actualEncryptedAudioSETUP=True,lastReplyByteCommitVerified=True,realLwIP=True,UDPBoundaryMocked=False,TCPBoundaryMocked=True,fixtureTCPExportDefines=defines,negotiatedDownlinkSHA256=sha(OUT/'negotiated-downlink.bin'),freshDownlinkSHA256=sha(OUT/'fresh-downlink.bin'),nativeCETested=False,physicalPhoneTested=False,scope='Production ARM pair verification, RTSP/cipher/session admission and real lwIP UDP audio compose with an independent synthetic Python phone. TCP/control bytes and peer metadata remain fixture boundaries; the original IPv6 wrapper source is compiled with only TCP exports renamed to isolate those stubs. No native audio playback, USB, MFi, real phone, microphone capture, playout scheduling or factory output grant in this proof.')
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
