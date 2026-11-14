"""Isolated Linux PPP, off-subnet echo and DNS fixture; no outside interface."""
from pathlib import Path
import errno,json,os,pty,select,socket,struct,subprocess,sys,time,tty
share=Path(sys.argv[1]).resolve();assert share.is_dir() and share.name=='share'
namespace=os.readlink('/proc/self/ns/net');assert namespace!=os.readlink('/proc/1/ns/net')
def ip(*args):return subprocess.run(['ip',*args],check=True,capture_output=True,text=True)
def atomic(name,data):
 tmp=share/(name+'.tmp');tmp.write_bytes(data);tmp.replace(share/name)
assert [i['ifname'] for i in json.loads(ip('-j','addr').stdout)]==['lo']
ip('link','set','lo','up');ip('addr','add','198.18.0.1/32','dev','lo')
master,slave=pty.openpty();tty.setraw(slave);os.set_blocking(master,False)
log=(share/'linux-pppd.log').open('wb')
command=['/usr/sbin/pppd',os.ttyname(slave),'115200','local','noauth','nodetach','debug','logfd','2',
 'nodefaultroute','noproxyarp','noipdefault','novj','novjccomp','noccp','nobsdcomp','nodeflate','noipv6','silent','ifname','azn0',
 'lcp-max-terminate','1','lcp-restart','1','ip-up-script','/bin/true','ip-down-script','/bin/true',
 'ms-dns','10.77.0.1','10.77.0.1:10.77.0.2']
process=subprocess.Popen(command,stdin=subprocess.DEVNULL,stdout=log,stderr=log)
udp=socket.socket(socket.AF_INET,socket.SOCK_DGRAM);udp.bind(('198.18.0.1',45123));udp.setblocking(False)
dns=socket.socket(socket.AF_INET,socket.SOCK_DGRAM);dns.bind(('0.0.0.0',53));dns.setblocking(False)
start=time.monotonic();tx=rx=sent=received=echoed=0;queries=[];pending=bytearray();error=None;interfaces=[]
atomic('linux-ready.json',json.dumps(dict(pid=os.getpid(),pppdPID=process.pid,namespace=namespace,command=command,offSubnetAddress='198.18.0.1')).encode())
def answer(data):
 if len(data)<17 or len(data)>512:return None
 ident,flags,qd,an,ns,ar=struct.unpack_from('!6H',data)
 if flags&0x8000 or qd!=1:return None
 off=12;labels=[]
 while off<len(data) and data[off]:
  n=data[off];off+=1
  if n>63 or off+n>=len(data):return None
  labels.append(data[off:off+n]);off+=n
 if off+5>len(data):return None
 off+=1;qtype,qclass=struct.unpack_from('!HH',data,off);off+=4
 name=b'.'.join(labels).lower();queries.append(dict(name=name.decode('ascii','replace'),type=qtype,qclass=qclass))
 if name!=b'headunit.azera.test' or qclass!=1:return None
 header=struct.pack('!6H',ident,0x8080|(flags&0x100),1,int(qtype==1),0,0)
 record=struct.pack('!HHHIH4B',0xc00c,1,1,5,4,198,18,0,1) if qtype==1 else b''
 return header+data[12:off]+record
try:
 while time.monotonic()-start<170 and not (share/'linux-stop').exists():
  if process.poll() is not None:break
  path=share/f'ppp-tx-{tx:08x}.bin'
  if path.exists():
   data=path.read_bytes();assert 0<len(data)<=512;pending.extend(data);path.unlink();tx+=1
  if pending:
   try:n=os.write(master,pending)
   except BlockingIOError:n=0
   if n:sent+=n;del pending[:n]
  ready,_,_=select.select([master,udp,dns],[],[],0.002)
  if master in ready:
   try:data=os.read(master,4096)
   except OSError as exc:
    if exc.errno==errno.EIO:break
    raise
   if data:atomic(f'ppp-rx-{rx:08x}.bin',data);rx+=1;received+=len(data)
  if udp in ready:
   data,address=udp.recvfrom(2048)
   if address[0]=='10.77.0.2' and data==b'Azera routed proof':udp.sendto(data,address);echoed+=1
  if dns in ready:
   data,address=dns.recvfrom(2048);response=answer(data) if address[0]=='10.77.0.2' else None
   if response:dns.sendto(response,address)
except Exception as exc:error=repr(exc)
finally:
 if process.poll() is None:
  process.terminate()
  try:process.wait(timeout=5)
  except subprocess.TimeoutExpired:process.kill();process.wait(timeout=5)
 ip('addr','del','198.18.0.1/32','dev','lo')
 interfaces=json.loads(ip('-j','addr').stdout);routes=json.loads(ip('-j','route').stdout)
 udp.close();dns.close();os.close(master);os.close(slave);log.close()
 atomic('linux-result.json',json.dumps(dict(exitCode=process.returncode,error=error,txFiles=tx,rxFiles=rx,bytesToPPP=sent,bytesFromPPP=received,
  echoed=echoed,dnsQueries=queries,elapsedSeconds=time.monotonic()-start,namespace=namespace,interfacesAfterStop=interfaces,routesAfterStop=routes)).encode())
if error:raise SystemExit(error)
