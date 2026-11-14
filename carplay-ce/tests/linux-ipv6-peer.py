"""Isolated Linux kernel IPv6 TAP peer for the native CE receiver backend."""
from pathlib import Path
import fcntl,json,os,select,socket,struct,subprocess,sys,time
share=Path(sys.argv[1]).resolve();assert share.is_dir() and share.name=='share'
namespace=os.readlink('/proc/self/ns/net');assert namespace!=os.readlink('/proc/1/ns/net')
def ip(*args):return subprocess.run(['ip',*args],check=True,capture_output=True,text=True)
def atomic(name,data):
 p=share/(name+'.tmp');p.write_bytes(data);p.replace(share/name)
assert [i['ifname'] for i in json.loads(ip('-j','addr').stdout)]==['lo']
tap=os.open('/dev/net/tun',os.O_RDWR|os.O_NONBLOCK);fcntl.ioctl(tap,0x400454ca,struct.pack('16sH',b'azv60',0x1002))
ip('link','set','dev','azv60','address','02:12:34:56:78:9a','addrgenmode','none')
ip('link','set','azv60','up');ip('-6','addr','add','fe80::1/64','dev','azv60','nodad')
index=socket.if_nametoindex('azv60')
udp=socket.socket(socket.AF_INET6,socket.SOCK_DGRAM);udp.bind(('fe80::1',45123,0,index));udp.setblocking(False)
listener=socket.socket(socket.AF_INET6,socket.SOCK_STREAM);listener.setsockopt(socket.SOL_SOCKET,socket.SO_REUSEADDR,1);listener.bind(('fe80::1',45124,0,index));listener.listen(4);listener.setblocking(False)
connections={};counts=dict(framesToLinux=0,framesToCE=0,udpEchoes=0,tcpConnections=0,tcpReceived=0,tcpEchoed=0,tcpClosed=0,neighborSolicitations=0,neighborAdvertisements=0)
tx=rx=0;error=None;start=time.monotonic()
atomic('linux-ipv6-ready.json',json.dumps(dict(pid=os.getpid(),namespace=namespace,interface='azv60',peerIPv6='fe80::1',ifindex=index)).encode())
try:
 while time.monotonic()-start<190 and not (share/'linux-ipv6-stop').exists():
  p=share/f'v6-tx-{tx:08x}.bin'
  if p.exists():
   data=p.read_bytes();assert 14<=len(data)<=1514 and data[12:14]==b'\x86\xdd'
   if len(data)>=55 and data[20]==58:
    if data[54]==135:counts['neighborSolicitations']+=1
    if data[54]==136:counts['neighborAdvertisements']+=1
   assert os.write(tap,data)==len(data);p.unlink();tx+=1;counts['framesToLinux']+=1
  readable,writable,_=select.select([tap,udp,listener,*connections], [c for c,pending in connections.items() if pending],[],.001)
  if tap in readable:
   data=os.read(tap,2048);assert 14<=len(data)<=1514;atomic(f'v6-rx-{rx:08x}.bin',data);rx+=1;counts['framesToCE']+=1
  if udp in readable:
   data,address=udp.recvfrom(2048);assert address[0].lower()=='fe80::a0:b0ff:fec0:d0e0';udp.sendto(data,address);counts['udpEchoes']+=1
  if listener in readable:
   c,address=listener.accept();assert address[0].lower()=='fe80::a0:b0ff:fec0:d0e0';c.setblocking(False);connections[c]=bytearray();counts['tcpConnections']+=1
  for c in list(connections):
   if c in readable:
    data=c.recv(32768)
    if data:connections[c].extend(data);counts['tcpReceived']+=len(data)
    elif not connections[c]:c.close();del connections[c];counts['tcpClosed']+=1;continue
   if c in writable and connections[c]:
    n=c.send(connections[c]);del connections[c][:n];counts['tcpEchoed']+=n
except Exception as exc:error=repr(exc)
finally:
 for c in connections:c.close()
 udp.close();listener.close();os.close(tap)
 after=json.loads(ip('-j','addr').stdout)
 atomic('linux-ipv6-result.json',json.dumps(dict(**counts,error=error,namespace=namespace,interfacesAfterStop=after,elapsed=time.monotonic()-start)).encode())
