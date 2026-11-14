"""Isolated Linux TCP/TAP transport proxy to the unchanged Rust mfid handler."""
from pathlib import Path
import fcntl,json,os,select,socket,struct,subprocess,sys,time,threading,plistlib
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
endpoint_counts=dict(connections=0,closed=0,sent=0,received=0,epochs=[],requests=0,options=0,unauthorized=0,statuses=[],receiverInfo=0);endpoint_errors=[];endpoint_stop=threading.Event();endpoint_socket=None
def endpoint_clients():
 global endpoint_socket
 try:
  for epoch in [1,2,3]:
   path=share/f'session-endpoint-{epoch}.json';deadline=time.monotonic()+150
   while not path.exists():
    if endpoint_stop.wait(.01):return
    assert time.monotonic()<deadline
   descriptor=json.loads(path.read_text());assert descriptor['epoch']==epoch and descriptor['port']==7000 and descriptor['requestBytes']==98
   c=socket.socket(socket.AF_INET6,socket.SOCK_STREAM);endpoint_socket=c;c.settimeout(12);c.bind(('fe80::1',0,0,index));c.connect((descriptor['address'],descriptor['port'],0,index));endpoint_counts['connections']+=1
   c.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1);requests=[(share/f'rtsp-request-{i}.bin').read_bytes() for i in [1,2,3,4]];expected=[(share/f'rtsp-expected-{i}.bin').read_bytes() for i in [1,2,3,4]];buffer=bytearray();captured=bytearray()
   def response(number):
    while b'\r\n\r\n' not in buffer:
     part=c.recv(7);assert part;buffer.extend(part);assert len(buffer)<=4096
    end=buffer.index(b'\r\n\r\n')+4;lines=bytes(buffer[:end-4]).split(b'\r\n');status=int(lines[0].split()[1]);headers={k.lower():v.strip() for k,v in (line.split(b':',1) for line in lines[1:])};assert headers[b'cseq']==str(number).encode();total=end+int(headers[b'content-length'])
    while len(buffer)<total:
     part=c.recv(19);assert part;buffer.extend(part)
    wire=bytes(buffer[:total]);del buffer[:total];assert wire==expected[number-1];captured.extend(wire);endpoint_counts['received']+=len(wire);endpoint_counts['requests']+=1;endpoint_counts['statuses'].append(status)
    if status==200 and number==2:
     assert headers[b'content-type']==b'application/x-apple-binary-plist';body=wire[end:];assert body==(share/'info-expected-body.bin').read_bytes();info=plistlib.loads(body)
     assert info==dict(sourceVersion='0.1-lab',features=0,statusFlags=4,model='AzeraCE',manufacturer='Community',deviceID='AZERA-LAB-ONLY',name='Azera Headunit',bluetoothIDs=[],nightMode=False,rightHandDrive=False,displays=[],hidDevices=[])
     endpoint_counts['receiverInfo']+=1;atomic(f'info-body-{epoch}.bin',body)
    elif status==200:endpoint_counts['options']+=1
    elif status==470:endpoint_counts['unauthorized']+=1
    else:raise AssertionError('unexpected response status')
   pos=0
   for amount in [1,2,7,19,99]:
    chunk=requests[0][pos:pos+amount]
    if chunk:c.sendall(chunk);endpoint_counts['sent']+=len(chunk);pos+=len(chunk);time.sleep(.01)
   response(1);pipeline=b''.join(requests[1:]);c.sendall(pipeline);endpoint_counts['sent']+=len(pipeline);c.shutdown(socket.SHUT_WR);response(2);response(3);response(4);assert not buffer and c.recv(1)==b''
   atomic(f'rtsp-responses-{epoch}.bin',captured);c.close();endpoint_socket=None;endpoint_counts['closed']+=1;endpoint_counts['epochs'].append(epoch)
   atomic(f'projection-client-done-{epoch}.bin',struct.pack('<3I',0x53435a41,1,epoch))
 except Exception as exc:endpoint_errors.append(repr(exc))
 finally:
  if endpoint_socket is not None:endpoint_socket.close();endpoint_socket=None
endpoint_thread=threading.Thread(target=endpoint_clients);endpoint_thread.start()
atomic('linux-mfi-ready.json',json.dumps(dict(pid=os.getpid(),namespace=namespace,interface='azmfi0',peerIPv6='fe80::1',ifindex=index)).encode())
try:
 while time.monotonic()-start<180 and not (share/'linux-mfi-stop').exists():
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
