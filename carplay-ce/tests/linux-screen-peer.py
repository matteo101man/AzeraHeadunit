"""Independent Linux TCP screen sender inside a fresh network namespace."""
from pathlib import Path
import fcntl,json,os,select,socket,struct,subprocess,sys,threading,time
share=Path(sys.argv[1]).resolve();assert share.is_dir() and share.name=='share'
namespace=os.readlink('/proc/self/ns/net');assert namespace!=os.readlink('/proc/1/ns/net')
def ip(*args):return subprocess.run(['ip',*args],check=True,capture_output=True,text=True)
def atomic(name,data):p=share/(name+'.tmp');p.write_bytes(data);p.replace(share/name)
assert [i['ifname'] for i in json.loads(ip('-j','addr').stdout)]==['lo']
tap=os.open('/dev/net/tun',os.O_RDWR|os.O_NONBLOCK);fcntl.ioctl(tap,0x400454ca,struct.pack('16sH',b'azscr0',0x1002))
ip('link','set','dev','azscr0','address','02:12:34:56:78:9a','addrgenmode','none');ip('link','set','azscr0','up');ip('-6','addr','add','fe80::1/64','dev','azscr0','nodad');index=socket.if_nametoindex('azscr0')
counts=dict(connections=0,closed=0,normalEOF=False,badReset=False,sent=[0,0],framesToLinux=0,framesToCE=0);errors=[];stop=threading.Event();active=None
def client():
 global active
 try:
  for phase in [1,2]:
   deadline=time.monotonic()+90
   while not (share/f'screen-tcp-phase-{phase}.bin').exists():
    if stop.wait(.01):return
    assert time.monotonic()<deadline
   c=socket.socket(socket.AF_INET6,socket.SOCK_STREAM);active=c;c.settimeout(20);c.bind(('fe80::1',0,0,index));c.connect(('fe80::a0:b0ff:fec0:d0e0',45400,0,index));c.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1);counts['connections']+=1
   wire=(share/('screen-wire.bin' if phase==1 else 'screen-bad-wire.bin')).read_bytes();at=0;sizes=[1,2,7,511,4093,19];part=0
   while at<len(wire):
    data=wire[at:at+sizes[part%len(sizes)]];c.sendall(data);counts['sent'][phase-1]+=len(data);at+=len(data);part+=1
   if phase==1:c.shutdown(socket.SHUT_WR);assert c.recv(1)==b'';counts['normalEOF']=True
   else:
    try:
     c.recv(1)
     raise AssertionError('bad authentication did not reset TCP')
    except ConnectionResetError:counts['badReset']=True
   c.close();active=None;counts['closed']+=1;atomic(f'screen-tcp-done-{phase}.bin',struct.pack('<I',phase))
 except Exception as exc:errors.append(repr(exc))
 finally:
  if active is not None:active.close();active=None
thread=threading.Thread(target=client);thread.start();tx=rx=0;error=None;start=time.monotonic();atomic('linux-screen-ready.json',json.dumps(dict(pid=os.getpid(),namespace=namespace,interface='azscr0')).encode())
try:
 while time.monotonic()-start<180 and not (share/'linux-screen-stop').exists():
  for _ in range(16):
   p=share/f'v6-tx-{tx:08x}.bin'
   if not p.exists():break
   data=p.read_bytes();assert 14<=len(data)<=1514 and data[12:14]==b'\x86\xdd';assert os.write(tap,data)==len(data);p.unlink();tx+=1;counts['framesToLinux']+=1
  readable,_,_=select.select([tap],[],[],.001)
  if readable:
   data=os.read(tap,2048);assert 14<=len(data)<=1514;atomic(f'v6-rx-{rx:08x}.bin',data);rx+=1;counts['framesToCE']+=1
except Exception as exc:error=repr(exc)
finally:
 stop.set()
 if active is not None:
  try:active.shutdown(socket.SHUT_RDWR)
  except OSError:pass
 thread.join(timeout=5);os.close(tap);after=json.loads(ip('-j','addr').stdout)
 report=dict(counts,error=error,clientErrors=errors,threadClosed=not thread.is_alive(),namespace=namespace,interfacesAfterStop=after)
 atomic('linux-screen-result.json',json.dumps(report,indent=2).encode())
