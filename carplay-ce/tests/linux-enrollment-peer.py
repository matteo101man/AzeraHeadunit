"""Isolated Linux TCP/TAP transport proxy to the unchanged Rust mfid handler."""
from pathlib import Path
import fcntl,hashlib,json,os,select,socket,struct,subprocess,sys,time,threading,plistlib
import cryptography
from cryptography.hazmat.primitives import hashes,serialization
from cryptography.hazmat.primitives.asymmetric import ed25519,x25519
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305
from cryptography.hazmat.primitives.kdf.hkdf import HKDF
assert cryptography.__version__=='46.0.3'
share=Path(sys.argv[1]).resolve();assert share.is_dir() and share.name=='share'
namespace=os.readlink('/proc/self/ns/net');assert namespace!=os.readlink('/proc/1/ns/net')
def ip(*args):return subprocess.run(['ip',*args],check=True,capture_output=True,text=True)
def atomic(name,data):
 p=share/(name+'.tmp');p.write_bytes(data);p.replace(share/name)
assert [i['ifname'] for i in json.loads(ip('-j','addr').stdout)]==['lo']
tap=os.open('/dev/net/tun',os.O_RDWR|os.O_NONBLOCK);fcntl.ioctl(tap,0x400454ca,struct.pack('16sH',b'azmfi0',0x1002))
ip('link','set','dev','azmfi0','address','02:12:34:56:78:9a','addrgenmode','none');ip('link','set','azmfi0','up');ip('-6','addr','add','fe80::1/64','dev','azmfi0','nodad')
index=socket.if_nametoindex('azmfi0');listener=socket.socket(socket.AF_INET6,socket.SOCK_STREAM);listener.setsockopt(socket.SOL_SOCKET,socket.SO_REUSEADDR,1);listener.bind(('fe80::1',45333,0,index));listener.listen(4);listener.setblocking(False)
connections={};tx=rx=request=0;error=None;start=time.monotonic();sizes=[1,2,7,511,19];fragment=0
counts=dict(framesToLinux=0,framesToCE=0,tcpConnections=0,tcpReceived=0,tcpSent=0,tcpClosed=0,requests=0)
endpoint_counts=dict(connections=0,closed=0,sent=0,received=0,epochs=[],requests=0,options=0,unauthorized=0,statuses=[],receiverInfo=0,pairMessages=0,pairVerified=0,encryptedRequests=0,unavailableMedia=0,setupMessages=0,enrollments=0,setupSRPVerified=0,setupSignaturesVerified=0);endpoint_errors=[];endpoint_stop=threading.Event();endpoint_socket=None
def endpoint_clients():
 global endpoint_socket
 try:
  vector_meta=json.loads((share/'enrollment-vectors.json').read_text())
  for epoch in [1,2,3]:
   meta=vector_meta['epochs'][epoch-1];count=meta['requests'];pv_start=meta['pvStart'];info_seq=meta['infoSeq']
   path=share/f'session-endpoint-{epoch}.json';deadline=time.monotonic()+150
   while not path.exists():
    if endpoint_stop.wait(.01):return
    assert time.monotonic()<deadline
   descriptor=json.loads(path.read_text());assert descriptor['epoch']==epoch and descriptor['port']==7000 and descriptor['requestBytes']==98
   c=socket.socket(socket.AF_INET6,socket.SOCK_STREAM);endpoint_socket=c;c.settimeout(12);c.bind(('fe80::1',0,0,index));c.connect((descriptor['address'],descriptor['port'],0,index));endpoint_counts['connections']+=1
   c.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1);requests=[(share/f'channel-request-{epoch}-{i}.bin').read_bytes() for i in range(1,count+1)];expected=[(share/f'channel-expected-{epoch}-{i}.bin').read_bytes() for i in range(1,count+1)];buffer=bytearray();captured=bytearray();plaintext=bytearray();read_key=None
   def fill(n):
    while len(buffer)<n:
     part=c.recv(19);assert part;buffer.extend(part)
   def response(number,encrypted=False):
    if encrypted:
     fill(2);header=bytes(buffer[:2]);size=int.from_bytes(header,'little');fill(size+18);raw=bytes(buffer[:size+18]);del buffer[:size+18];wire=ChaCha20Poly1305(read_key).decrypt(b'\0'*4+struct.pack('<Q',number-info_seq),raw[2:],header);endpoint_counts['encryptedRequests']+=1
    else:
     while b'\r\n\r\n' not in buffer:
      fill(len(buffer)+1);assert len(buffer)<=4096
     end=buffer.index(b'\r\n\r\n')+4;heads=bytes(buffer[:end-4]).split(b'\r\n');fields={k.lower():v.strip() for k,v in (line.split(b':',1) for line in heads[1:])};total=end+int(fields[b'content-length']);fill(total);raw=wire=bytes(buffer[:total]);del buffer[:total]
    assert wire==expected[number-1];captured.extend(raw);plaintext.extend(wire);endpoint_counts['received']+=len(raw);endpoint_counts['requests']+=1
    header,body=wire.split(b'\r\n\r\n',1);lines=header.split(b'\r\n');status=int(lines[0].split()[1]);headers={k.lower():v.strip() for k,v in (line.split(b':',1) for line in lines[1:])};assert headers[b'cseq']==str(number).encode() and int(headers[b'content-length'])==len(body);endpoint_counts['statuses'].append(status)
    if number==info_seq:
     assert headers[b'content-type']==b'application/x-apple-binary-plist' and body==(share/'info-expected-body.bin').read_bytes();info=plistlib.loads(body);assert info==dict(sourceVersion='0.1-lab',features=0,statusFlags=4,model='AzeraCE',manufacturer='Community',deviceID='AZERA-LAB-ONLY',name='Azera Headunit',bluetoothIDs=[],nightMode=False,rightHandDrive=False,displays=[],hidDevices=[]);endpoint_counts['receiverInfo']+=1;atomic(f'info-body-{epoch}.bin',body)
    elif number in [pv_start,pv_start+1]:assert headers[b'content-type']==b'application/pairing+tlv8';endpoint_counts['pairMessages']+=1
    elif epoch==1 and number in [3,4,5]:assert headers[b'content-type']==b'application/pairing+tlv8';endpoint_counts['setupMessages']+=1
    elif status==200:endpoint_counts['options']+=1
    elif status==470:endpoint_counts['unauthorized']+=1
    elif status==500:endpoint_counts['unavailableMedia']+=1
    else:raise AssertionError('unexpected response status')
    return body
   def send(p):c.sendall(p);endpoint_counts['sent']+=len(p)
   def tlv(items):
    out=b''
    for k,p in items:
     for at in range(0,max(1,len(p)),255):chunk=p[at:at+255];out+=bytes([k,len(chunk)])+chunk
    return out
   def untlv(p):
    fields={};at=0;previous=None
    while at<len(p):
     assert at+2<=len(p);k,n=p[at:at+2];at+=2;assert at+n<=len(p);chunk=p[at:at+n];at+=n;fields[k]=fields.get(k,b'')+chunk if previous==(k,255) else chunk;previous=(k,n)
    return fields
   def req(seq,body):return f'POST /pair-setup RTSP/1.0\r\nCSeq: {seq}\r\nContent-Length: {len(body)}\r\n\r\n'.encode()+body
   pos=0
   for amount in [1,2,7,19,99]:
    chunk=requests[0][pos:pos+amount]
    if chunk:send(chunk);pos+=len(chunk);time.sleep(.01)
   response(1);send(requests[1]);response(2)
   phone=ed25519.Ed25519PrivateKey.from_private_bytes(bytes(range(33,65)))
   expected_id=(share/'enrollment-accessory-id.bin').read_bytes();accessory_key=(share/'channel-accessory-key.bin').read_bytes()
   if epoch==1:
    send(requests[2]);challenge=untlv(response(3));assert challenge[6]==b'\2';salt=challenge[2];B=int.from_bytes(challenge[3],'big');N=int.from_bytes((share/'enrollment-group.bin').read_bytes(),'big');assert N.bit_length()==3072 and 0<B<N and len(salt)==16
    pad=lambda n:n.to_bytes(384,'big');H=lambda *p:hashlib.sha512(b''.join(p)).digest();integer=lambda p:int.from_bytes(p,'big');g=5;a=integer(b'\x42'*32);A=pow(g,a,N);k=integer(H(pad(N),pad(g)));x=integer(H(salt,H(b'Pair-Setup',b':',b'3939')));u=integer(H(pad(A),pad(B)));S=pow((B-k*pow(g,x,N))%N,a+u*x,N);K=H(S.to_bytes(max(1,(S.bit_length()+7)//8),'big'));xor=bytes(x^y for x,y in zip(H(pad(N)),H(b'\5')));proof=H(xor,H(b'Pair-Setup'),salt,pad(A),pad(B),K)
    m3=req(4,tlv([(6,b'\3'),(3,pad(A)),(4,proof)]));assert m3==requests[3];send(m3);m4=untlv(response(4));assert m4[6]==b'\4' and m4[4]==H(pad(A),proof,K);endpoint_counts['setupSRPVerified']+=1
    derive=lambda salt,info:HKDF(hashes.SHA512(),32,salt,info).derive(K);encrypt=derive(b'Pair-Setup-Encrypt-Salt',b'Pair-Setup-Encrypt-Info');pub=phone.public_key().public_bytes(serialization.Encoding.Raw,serialization.PublicFormat.Raw);signed=derive(b'Pair-Setup-Controller-Sign-Salt',b'Pair-Setup-Controller-Sign-Info')+b'phone'+pub;sub=tlv([(1,b'phone'),(3,pub),(10,phone.sign(signed))]);m5=req(5,tlv([(6,b'\5'),(5,ChaCha20Poly1305(encrypt).encrypt(b'\0'*4+b'PS-Msg05',sub,b''))]));assert m5==requests[4]
    send(m5+requests[pv_start-1]);m6=untlv(response(5));assert m6[6]==b'\6';acc=untlv(ChaCha20Poly1305(encrypt).decrypt(b'\0'*4+b'PS-Msg06',m6[5],b''));assert acc[1]==expected_id and acc[3]==accessory_key;ed25519.Ed25519PublicKey.from_public_bytes(acc[3]).verify(acc[10],derive(b'Pair-Setup-Accessory-Sign-Salt',b'Pair-Setup-Accessory-Sign-Info')+acc[1]+acc[3]);endpoint_counts['setupSignaturesVerified']+=1;endpoint_counts['enrollments']+=1
   else:send(requests[pv_start-1])
   m2=untlv(response(pv_start));assert m2[6]==b'\2';client=x25519.X25519PrivateKey.from_private_bytes(bytes(101+i+epoch for i in range(32)));public=client.public_key().public_bytes(serialization.Encoding.Raw,serialization.PublicFormat.Raw);shared=client.exchange(x25519.X25519PublicKey.from_public_bytes(m2[3]));hkdf=lambda salt,info:HKDF(hashes.SHA512(),32,salt,info).derive(shared);key=hkdf(b'Pair-Verify-Encrypt-Salt',b'Pair-Verify-Encrypt-Info');sub=untlv(ChaCha20Poly1305(key).decrypt(b'\0'*4+b'PV-Msg02',m2[5],b''));assert sub[1]==expected_id;ed25519.Ed25519PublicKey.from_public_bytes(accessory_key).verify(sub[10],m2[3]+sub[1]+public)
   sig=phone.sign(public+b'phone'+m2[3]);body=tlv([(6,b'\3'),(5,ChaCha20Poly1305(key).encrypt(b'\0'*4+b'PV-Msg03',tlv([(1,b'phone'),(10,sig)]),b''))]);seq=pv_start+1;m3=f'POST /pair-verify RTSP/1.0\r\nCSeq: {seq}\r\nContent-Length: {len(body)}\r\n\r\n'.encode()+body;assert m3==requests[seq-1]
   read_key=hkdf(b'Control-Salt',b'Control-Read-Encryption-Key');send(m3+(share/f'channel-send-{epoch}-{info_seq}.bin').read_bytes());assert response(seq)==b'\6\1\4';endpoint_counts['pairVerified']+=1;response(info_seq,True)
   send((share/f'channel-send-{epoch}-{info_seq+1}.bin').read_bytes());c.shutdown(socket.SHUT_WR);response(info_seq+1,True);response(info_seq+2,True);assert not buffer and c.recv(1)==b''
   assert bytes(captured)==(share/f'channel-wire-expected-{epoch}.bin').read_bytes();atomic(f'channel-wire-{epoch}.bin',captured);atomic(f'channel-plaintext-{epoch}.bin',plaintext);c.close();endpoint_socket=None;endpoint_counts['closed']+=1;endpoint_counts['epochs'].append(epoch)
   atomic(f'projection-client-done-{epoch}.bin',struct.pack('<3I',0x53435a41,1,epoch))
 except Exception as exc:endpoint_errors.append(repr(exc))
 finally:
  if endpoint_socket is not None:endpoint_socket.close();endpoint_socket=None
endpoint_thread=threading.Thread(target=endpoint_clients);endpoint_thread.start()
atomic('linux-mfi-ready.json',json.dumps(dict(pid=os.getpid(),namespace=namespace,interface='azmfi0',peerIPv6='fe80::1',ifindex=index)).encode())
try:
 while time.monotonic()-start<300 and not (share/'linux-mfi-stop').exists():
  p=share/f'v6-tx-{tx:08x}.bin'
  if p.exists():
   data=p.read_bytes();assert 14<=len(data)<=1514 and data[12:14]==b'\x86\xdd';assert os.write(tap,data)==len(data);p.unlink();tx+=1;counts['framesToLinux']+=1
  for state in connections.values():
   if state['request'] is not None and not state['responseLoaded']:
    p=share/('mfi-response-%08x.bin'%state['request'])
    if p.exists():
     data=p.read_bytes();assert 3<=len(data)<=8185;state['out'].extend(data);state['responseLoaded']=True;p.unlink()
  readable,writable,_=select.select([tap,listener,*connections],[c for c,s in connections.items() if s['out']],[],.001)
  if tap in readable:
   data=os.read(tap,2048);assert 14<=len(data)<=1514;atomic(f'v6-rx-{rx:08x}.bin',data);rx+=1;counts['framesToCE']+=1
  if listener in readable:
   c,address=listener.accept();assert address[0].lower()=='fe80::a0:b0ff:fec0:d0e0';c.setblocking(False);c.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1);connections[c]=dict(input=bytearray(),out=bytearray(),request=None,responseLoaded=False);counts['tcpConnections']+=1
  for c in list(connections):
   state=connections[c]
   if c in readable:
    data=c.recv(256)
    if not data:
     assert state['responseLoaded'] and not state['out'];c.close();del connections[c];counts['tcpClosed']+=1;continue
    assert state['request'] is None;state['input'].extend(data);counts['tcpReceived']+=len(data);p=state['input'];assert len(p)<=131
    if p[0] in (1,3):needed=1
    elif p[0]==2 and len(p)>=3:
     n=int.from_bytes(p[1:3],'big');assert 1<=n<=128;needed=3+n
    else:
     assert p[0]==2;continue
    if len(p)>=needed:
     assert len(p)==needed;state['request']=request;atomic(f'mfi-request-{request:08x}.bin',bytes(p));request+=1;counts['requests']+=1
   if c in writable and state['out']:
    n=c.send(state['out'][:sizes[fragment%len(sizes)]]);fragment+=1;del state['out'][:n];counts['tcpSent']+=n
except Exception as exc:error=repr(exc)
finally:
 endpoint_stop.set()
 if endpoint_socket is not None:endpoint_socket.close()
 endpoint_thread.join(2)
 for c in connections:c.close()
 listener.close();os.close(tap);after=json.loads(ip('-j','addr').stdout)
 atomic('linux-mfi-result.json',json.dumps(dict(**counts,error=error,namespace=namespace,interfacesAfterStop=after,elapsed=time.monotonic()-start,providerHandlerInRust=True,endpointClients=endpoint_counts,endpointErrors=endpoint_errors,endpointThreadClosed=not endpoint_thread.is_alive())).encode())
