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
counts=dict(connections=0,closed=0,RTSPRequests=0,encryptedRequests=0,statuses=[],screenBytes=0,screenEOF=False,framesToLinux=0,framesToCE=0);errors=[];stop=threading.Event();active=None;screen_socket=None
from cryptography.hazmat.primitives import hashes,serialization
from cryptography.hazmat.primitives.asymmetric import ed25519,x25519
from cryptography.hazmat.primitives.kdf.hkdf import HKDF
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305
import cryptography
assert cryptography.__version__=='46.0.3'
def client():
 global active,screen_socket
 try:
  deadline=time.monotonic()+90
  while not (share/'screen-setup-ready.bin').exists():
   if stop.wait(.01):return
   assert time.monotonic()<deadline
  c=socket.socket(socket.AF_INET6,socket.SOCK_STREAM);active=c;c.settimeout(20);c.bind(('fe80::1',0,0,index));c.connect(('fe80::a0:b0ff:fec0:d0e0',7000,0,index));c.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1);counts['connections']+=1;buffer=bytearray();read_key=None
  def fill(n):
   while len(buffer)<n:
    part=c.recv(97);assert part;buffer.extend(part)
  def response(seq,encrypted=False):
   if encrypted:
    fill(2);h=bytes(buffer[:2]);n=int.from_bytes(h,'little');fill(n+18);raw=bytes(buffer[:n+18]);del buffer[:n+18];plain=ChaCha20Poly1305(read_key).decrypt(bytes(4)+struct.pack('<Q',seq-3),raw[2:],h);counts['encryptedRequests']+=1
   else:
    while b'\r\n\r\n' not in buffer:fill(len(buffer)+1);assert len(buffer)<4096
    end=buffer.index(b'\r\n\r\n')+4;fields={k.lower():v.strip() for k,v in (line.split(b':',1) for line in bytes(buffer[:end-4]).split(b'\r\n')[1:])};n=end+int(fields[b'content-length']);fill(n);raw=plain=bytes(buffer[:n]);del buffer[:n]
   assert plain==(share/f'setup-response-{seq}.expected').read_bytes();head,body=plain.split(b'\r\n\r\n',1);status=int(head.split(b' ')[1]);counts['statuses'].append(status);atomic(f'setup-response-{seq}.wire',raw);return body
  def send(p):c.sendall(p);counts['RTSPRequests']+=1
  def tlv(pairs):return b''.join(bytes([k,len(v)])+v for k,v in pairs)
  def untlv(p):
   d={};at=0
   while at<len(p):k,n=p[at:at+2];at+=2;d.setdefault(k,bytearray()).extend(p[at:at+n]);at+=n
   return {k:bytes(v) for k,v in d.items()}
  public=lambda k:k.public_key().public_bytes(serialization.Encoding.Raw,serialization.PublicFormat.Raw)
  private=x25519.X25519PrivateKey.from_private_bytes(bytes(range(101,133)));phone=ed25519.Ed25519PrivateKey.from_private_bytes(bytes(range(33,65)));send((share/'setup-request-1.bin').read_bytes());m2=untlv(response(1));shared=private.exchange(x25519.X25519PublicKey.from_public_bytes(m2[3]));hkdf=lambda salt,info:HKDF(hashes.SHA512(),32,salt,info).derive(shared);pair_key=hkdf(b'Pair-Verify-Encrypt-Salt',b'Pair-Verify-Encrypt-Info');sub=untlv(ChaCha20Poly1305(pair_key).decrypt(bytes(4)+b'PV-Msg02',m2[5],b''));assert sub[1]==b'AZERA-CIPHER';ed25519.Ed25519PrivateKey.from_private_bytes(bytes(range(1,33))).public_key().verify(sub[10],m2[3]+sub[1]+public(private))
  sig=phone.sign(public(private)+b'phone'+m2[3]);p=tlv([(6,b'\3'),(5,ChaCha20Poly1305(pair_key).encrypt(bytes(4)+b'PV-Msg03',tlv([(1,b'phone'),(10,sig)]),b''))]);m3=f'POST /pair-verify RTSP/1.0\r\nCSeq: 2\r\nContent-Length: {len(p)}\r\n\r\n'.encode()+p;assert m3==(share/'setup-request-2.bin').read_bytes();send(m3);assert response(2)==b'\6\1\4'
  read_key=hkdf(b'Control-Salt',b'Control-Read-Encryption-Key');write_key=hkdf(b'Control-Salt',b'Control-Write-Encryption-Key')
  def rpc(seq):
   p=(share/f'setup-request-{seq}.bin').read_bytes();h=struct.pack('<H',len(p));send(h+ChaCha20Poly1305(write_key).encrypt(bytes(4)+struct.pack('<Q',seq-3),p,h));return response(seq,True)
  import plistlib
  descriptor=plistlib.loads(rpc(3));assert descriptor==dict(streams=[dict(type=110,dataPort=45400)])
  video=socket.socket(socket.AF_INET6,socket.SOCK_STREAM);screen_socket=video;video.settimeout(20);video.bind(('fe80::1',0,0,index));video.connect(('fe80::a0:b0ff:fec0:d0e0',descriptor['streams'][0]['dataPort'],0,index));video.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1);counts['connections']+=1
  source=(share/'screen-wire.bin').read_bytes();at=128+int.from_bytes(source[:4],'little');at+=128+int.from_bytes(source[at:at+4],'little');wire=source[:at];key=hkdf(b'DataStream-Salt71',b'DataStream-Output-Encryption-Key')
  for i in range(1,7):
   p=(share/f'frame-{i}.expected').read_bytes();h=bytearray(128);struct.pack_into('<I',h,0,len(p)+16);wire+=h+ChaCha20Poly1305(key).encrypt(bytes(4)+struct.pack('<Q',i-1),p,bytes(h))
  atomic('screen-live-wire.bin',wire);at=part=0;sizes=[1,2,7,511,4093,19]
  while at<len(wire):p=wire[at:at+sizes[part%len(sizes)]];video.sendall(p);at+=len(p);part+=1;counts['screenBytes']+=len(p)
  video.shutdown(socket.SHUT_WR);assert video.recv(1)==b'';counts['screenEOF']=True;video.close();screen_socket=None;counts['closed']+=1
  for seq in range(4,9):rpc(seq)
  c.shutdown(socket.SHUT_WR);assert c.recv(1)==b'' and not buffer;c.close();active=None;counts['closed']+=1;atomic('screen-setup-client-done.bin',struct.pack('<I',1))
 except Exception as exc:errors.append(repr(exc))
 finally:
  if screen_socket is not None:screen_socket.close();screen_socket=None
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

 if screen_socket is not None:
  try:screen_socket.shutdown(socket.SHUT_RDWR)
  except OSError:pass
 thread.join(timeout=5);os.close(tap);after=json.loads(ip('-j','addr').stdout)
 report=dict(counts,error=error,clientErrors=errors,threadClosed=not thread.is_alive(),namespace=namespace,interfacesAfterStop=after)
 atomic('linux-screen-result.json',json.dumps(report,indent=2).encode())
