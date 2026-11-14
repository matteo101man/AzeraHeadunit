"""Isolated Linux TCP clients against the production CE IPv6 listening API."""
from pathlib import Path
import fcntl,json,os,select,socket,struct,subprocess,sys,threading,time
share=Path(sys.argv[1]).resolve();assert share.is_dir() and share.name=='share'
namespace=os.readlink('/proc/self/ns/net');assert namespace!=os.readlink('/proc/1/ns/net')
def ip(*args):return subprocess.run(['ip',*args],check=True,capture_output=True,text=True)
def atomic(name,data):
 p=share/(name+'.tmp');p.write_bytes(data);p.replace(share/name)
assert [i['ifname'] for i in json.loads(ip('-j','addr').stdout)]==['lo']
tap=os.open('/dev/net/tun',os.O_RDWR|os.O_NONBLOCK);fcntl.ioctl(tap,0x400454ca,struct.pack('16sH',b'azsrv0',0x1002))
ip('link','set','dev','azsrv0','address','02:12:34:56:78:9a','addrgenmode','none');ip('link','set','azsrv0','up');ip('-6','addr','add','fe80::1/64','dev','azsrv0','nodad')
index=socket.if_nametoindex('azsrv0');counts=dict(framesToLinux=0,framesToCE=0,connections=0,closed=0,busyRejected=0,received=0,sent=0,epochs=0);errors=[];workers=[];sockets=[];stop=threading.Event()
def connect(port):
 c=socket.socket(socket.AF_INET6,socket.SOCK_STREAM);sockets.append(c);c.settimeout(12);c.bind(('fe80::1',0,0,index));c.connect(('fe80::a0:b0ff:fec0:d0e0',port,0,index));return c
def exchange(c,n,salt):
 try:
  p=bytes((j*13+salt)&255 for j in range(n));c.sendall(p);counts['sent']+=n;c.shutdown(socket.SHUT_WR);data=bytearray()
  while True:
   part=c.recv(4096)
   if not part:break
   data.extend(part);assert len(data)<=n
  assert bytes(data)==p;counts['received']+=len(data);counts['closed']+=1
 except Exception as exc:errors.append(repr(exc))
 finally:c.close()
def clients():
 try:
  for epoch in [1,2]:
   path=share/f'listener-ready-{epoch:08x}.bin';deadline=time.monotonic()+100
   while not stop.is_set():
    if path.exists() and len(path.read_bytes())==12:break
    assert time.monotonic()<deadline;time.sleep(.01)
   if stop.is_set():return
   assert struct.unpack('<3I',path.read_bytes())==(0x4c535a41,1,epoch)
   a=connect(7000);b=connect(7001);counts['connections']+=2
   busy=connect(7000)
   try:busy.recv(1)
   except ConnectionResetError:counts['busyRejected']+=1
   else:raise AssertionError('busy connection was not reset')
   finally:busy.close()
   batch=[threading.Thread(target=exchange,args=(a,20000,epoch*7)),threading.Thread(target=exchange,args=(b,7777,epoch*7+31))]
   workers.extend(batch)
   for t in batch:t.start()
   for t in batch:t.join(20);assert not t.is_alive()
   assert not errors,errors
   c=connect(7000);counts['connections']+=1;exchange(c,333,epoch*7+99);assert not errors,errors;counts['epochs']+=1
 except Exception as exc:errors.append(repr(exc))
client=threading.Thread(target=clients);client.start();tx=rx=0;start=time.monotonic();error=None
atomic('linux-listener-ready.json',json.dumps(dict(pid=os.getpid(),namespace=namespace,interface='azsrv0',peerIPv6='fe80::1')).encode())
try:
 while time.monotonic()-start<180 and not (share/'linux-listener-stop').exists():
  p=share/f'v6-tx-{tx:08x}.bin'
  if p.exists():
   data=p.read_bytes();assert 14<=len(data)<=1514 and data[12:14]==b'\x86\xdd';assert os.write(tap,data)==len(data);p.unlink();tx+=1;counts['framesToLinux']+=1
  if select.select([tap],[],[],.001)[0]:
   data=os.read(tap,2048);assert 14<=len(data)<=1514;atomic(f'v6-rx-{rx:08x}.bin',data);rx+=1;counts['framesToCE']+=1
except Exception as exc:error=repr(exc)
finally:
 stop.set()
 for c in sockets:c.close()
 client.join(2)
 for t in workers:t.join(2)
 os.close(tap);after=json.loads(ip('-j','addr').stdout)
 atomic('linux-listener-result.json',json.dumps(dict(**counts,error=error,clientErrors=errors,threadsClosed=not client.is_alive() and all(not t.is_alive() for t in workers),namespace=namespace,interfacesAfterStop=after,elapsed=time.monotonic()-start)).encode())
