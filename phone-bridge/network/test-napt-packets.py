"""Compile actual SDK NAPT against real lwIP headers and inspect packet bytes."""
from pathlib import Path
import ctypes,hashlib,json,struct,subprocess,time
import ipaddress
ROOT=Path(__file__).resolve().parents[2];HERE=Path(__file__).resolve().parent;PORT=HERE/'napt-packet'
LWIP=HERE.parent/'.platformio/packages/framework-espidf/components/lwip/lwip/src';OUT=HERE/'napt-packet-tests'/str(time.time_ns());OUT.mkdir(parents=True)
cmd=[str(ROOT/'analysis/collector-tools/ziglang/zig.exe'),'cc','-O1','-shared','-I',str(PORT),'-I',str(LWIP/'include'),'-I',str(LWIP/'core/ipv4'),str(PORT/'packet.c'),str(LWIP/'core/def.c'),str(LWIP/'core/inet_chksum.c'),'-o',str(OUT/'napt.dll'),'-MD','-MF',str(OUT/'deps.d')]
subprocess.run(cmd,check=True)
lib=ctypes.CDLL(str(OUT/'napt.dll'))
for name in ['Forward','Receive']:getattr(lib,name).argtypes=[ctypes.c_void_p,ctypes.c_uint];getattr(lib,name).restype=ctypes.c_int
lib.Advance.argtypes=[ctypes.c_uint]
def checksum(data):
 if len(data)%2:data+=b'\0'
 value=sum(struct.unpack('!'+str(len(data)//2)+'H',data))
 while value>>16:value=(value&65535)+(value>>16)
 return (~value)&65535
def addr(s):return ipaddress.IPv4Address(s).packed
def ip(src,dst,proto,body):
 h=struct.pack('!BBHHHBBH4s4s',0x45,0,20+len(body),17,0,64,proto,0,addr(src),addr(dst))
 return h[:10]+struct.pack('!H',checksum(h))+h[12:]+body
def segment(src,dst,proto,sport,dport,payload=b'packet test',flags=0x02,seq=100):
 if proto==17:b=struct.pack('!4H',sport,dport,8+len(payload),0)+payload;offset=6
 else:b=struct.pack('!HHIIBBHHH',sport,dport,seq,0,5<<4,flags,8192,0,0)+payload;offset=16
 pseudo=addr(src)+addr(dst)+struct.pack('!BBH',0,proto,len(b));c=checksum(pseudo+b) or 65535
 return ip(src,dst,proto,b[:offset]+struct.pack('!H',c)+b[offset+2:])
def verify(packet):
 assert checksum(packet[:20])==0
 proto=packet[9];body=packet[20:]
 if proto in [6,17]:
  if proto==17 and body[6:8]==b'\0\0':return
  assert checksum(packet[12:20]+struct.pack('!BBH',0,proto,len(body))+body)==0
 elif proto==1:assert checksum(body)==0
def ports(packet):return struct.unpack_from('!HH',packet,20)
captures=[];cases=[]
def run(name,packet):
 verify(packet);buffer=ctypes.create_string_buffer(packet,len(packet));result=getattr(lib,name)(buffer,len(packet));out=buffer.raw;verify(out)
 captures.append(dict(direction=name,result=result,before=packet.hex(),after=out.hex()));return result,out
CE='10.77.0.2';WAN='192.168.4.2';REMOTE='198.18.0.1'
assert lib.Reset()==1
packet=segment(CE,REMOTE,17,55000,45123,b'Azera routed proof');result,translated=run('Forward',packet)
assert result==0 and translated[12:16]==addr(WAN) and translated[16:20]==addr(REMOTE) and translated[28:]==packet[28:]
mapped=ports(translated)[0];assert 49152<=mapped<=61439
reply=segment(REMOTE,WAN,17,45123,mapped,b'Azera routed proof');result,returned=run('Receive',reply)
assert returned[16:20]==addr(CE) and ports(returned)[1]==55000 and returned[28:]==packet[28:]
cases.append('UDP outbound/reply addresses, ports, payload and both checksums')

for peer,port in [('198.18.0.2',45123),(REMOTE,45124)]:
 unexpected=segment(peer,WAN,17,port,mapped);result,out=run('Receive',unexpected);assert out==unexpected
cases.append('Unexpected remote IP or remote port does not map to the headunit')

second=segment('10.77.0.3',REMOTE,17,55000,45123);result,out=run('Forward',second);other=ports(out)[0];assert other!=mapped and result==0
result,out=run('Receive',segment(REMOTE,WAN,17,45123,other));assert out[16:20]==addr('10.77.0.3') and ports(out)[1]==55000
result,out=run('Receive',reply);assert out[16:20]==addr(CE)
cases.append('Colliding internal UDP source ports receive distinct mapped ports and correct replies')

lib.Advance(3000);assert lib.Entries()==0
result,out=run('Receive',reply);assert out==reply
cases.append('Expired UDP entries cannot translate a later reply')

assert lib.Reset()==1
body=struct.pack('!4H',55001,45123,8+3,0)+b'odd';zero=ip(CE,REMOTE,17,body);result,out=run('Forward',zero)
assert result==0 and out[26:28]==b'\0\0' and out[28:]==b'odd'
cases.append('IPv4 UDP zero checksum stays disabled, including odd payload length')

assert lib.Reset()==1
syn=segment(CE,REMOTE,6,56000,443,b'',2);result,out=run('Forward',syn);tcp_port=ports(out)[0];assert result==0 and out[12:16]==addr(WAN)
synack=segment(REMOTE,WAN,6,443,tcp_port,b'',0x12,1000);result,out=run('Receive',synack);assert out[16:20]==addr(CE) and ports(out)[1]==56000
data=segment(CE,REMOTE,6,56000,443,b'hello over TCP',0x18,101);result,out=run('Forward',data);assert result==0 and out[12:16]==addr(WAN) and out[40:]==data[40:]
cases.append('TCP SYN, SYN/ACK and data translate with correct IP/TCP checksums')
unknown=segment(CE,REMOTE,6,56001,443,b'unknown',0x10);result,out=run('Forward',unknown);assert result==-4
cases.append('TCP without an established NAT flow is rejected')

assert lib.Reset()==1
echo=struct.pack('!BBHHH',8,0,0,1234,1)+b'ping';echo=echo[:2]+struct.pack('!H',checksum(echo))+echo[4:]
result,out=run('Forward',ip(CE,REMOTE,1,echo));assert result==0 and out[12:16]==addr(WAN)
response=b'\0\0\0\0'+echo[4:];response=response[:2]+struct.pack('!H',checksum(response))+response[4:]
result,out=run('Receive',ip(REMOTE,WAN,1,response));assert out[16:20]==addr(CE)
cases.append('ICMP echo and reply translate while preserving the ICMP checksum')

assert lib.DisableDown()==1 and lib.Entries()==0
result,out=run('Forward',packet);assert result==0 and out==packet
cases.append('Disabling a DOWN interface frees NAT state and stops translation')

assert lib.Reset()==1
first=segment(CE,REMOTE,17,55000,45123);_,out=run('Forward',first);sameport=ports(out)[0]
_,out=run('Forward',segment(CE,'198.18.0.2',17,55000,45124));assert ports(out)[0]==sameport
stale=segment(REMOTE,WAN,17,45123,sameport);_,out=run('Receive',stale);assert out==stale
cases.append('Documented SDK behavior: reusing one internal UDP endpoint replaces its previous remote endpoint')
assert lib.DisableDown()==1
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
# Pin the actual SDK source and headers, including all transitive real lwIP
# protocol definitions. No SDK files are patched or copied into the test port.
sources=[Path(__file__),PORT/'packet.c',PORT/'lwipopts.h',PORT/'arch/cc.h',LWIP/'core/ipv4/ip4_napt.c',LWIP/'core/def.c',LWIP/'core/inet_chksum.c']+list((LWIP/'include').rglob('*.h'))
report=dict(passed=True,hostCompiledActualSDKNAPT=True,cases=cases,sourceSHA256={str(p.relative_to(ROOT)):sha(p) for p in sources},library=str(OUT/'napt.dll'),librarySHA256=sha(OUT/'napt.dll'),captures=captures,
 firmwareBuildReportSHA256=sha(HERE/'dist/esp32-network/build-validation.json'),xtensaRuntimeEmulated=False,physicalWiFiTested=False,completeFirmwarePacketForwardingVerified=False,
 limitations=['Host-only allocation, timer and interface boundary fixtures; not the whole firmware or radio', 'UDP mapping tracks one remote endpoint per internal address/port; reuse replaces that remote', 'No packet fragmentation, chained-pbuf or sustained-load coverage in this proof'])
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');(HERE/'napt-packet-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ['sourceSHA256','captures']},indent=2))
