"""Independent kernel UDP phone, isolated TAP and packet transcript."""
from pathlib import Path
import fcntl,json,os,select,socket,struct,subprocess,sys,threading,time
share=Path(sys.argv[1]).resolve();assert share.is_dir() and share.name=='share';namespace=os.readlink('/proc/self/ns/net');assert namespace!=os.readlink('/proc/1/ns/net')
def ip(*a):return subprocess.run(['ip',*a],check=True,capture_output=True,text=True)
def atomic(n,b):p=share/(n+'.tmp');p.write_bytes(b);p.replace(share/n)
assert [i['ifname'] for i in json.loads(ip('-j','addr').stdout)]==['lo']
tap=os.open('/dev/net/tun',os.O_RDWR|os.O_NONBLOCK);fcntl.ioctl(tap,0x400454ca,struct.pack('16sH',b'aztime0',0x1002));ip('link','set','dev','aztime0','address','02:12:34:56:78:9a','addrgenmode','none');ip('link','set','aztime0','up')
for address in ['fe80::1/64','fe80::2/64']:ip('-6','addr','add',address,'dev','aztime0','nodad')
index=socket.if_nametoindex('aztime0');sockets=[];stop=threading.Event();errors=[];wire=[];counts=dict(epochs=0,requestsAnswered=0,answersReceived=0,invalidSent=0,framesToLinux=0,framesToCE=0)
def udp(address,port):
 s=socket.socket(socket.AF_INET6,socket.SOCK_DGRAM);s.bind((address,port,0,index));sockets.append(s);return s
phone=udp('fe80::1',45402);badport=udp('fe80::1',45403);badpeer=udp('fe80::2',45402);target=('fe80::a0:b0ff:fec0:d0e0',45401,0,index)
def packet(kind,t1=0,t2=0,t3=0):return struct.pack('>BBHIQQQ',128,kind,7,0,t1&((1<<64)-1),t2&((1<<64)-1),t3&((1<<64)-1))
def send(s,p,epoch,label):s.sendto(p,target);wire.append(dict(epoch=epoch,direction='toCE',source=s.getsockname()[0],port=s.getsockname()[1],label=label,hex=p.hex()))
def exists(prefix,epoch):return (share/f'{prefix}-{epoch:08x}.bin').exists()
def clients():
 try:
  for epoch in [1,2]:
   deadline=time.monotonic()+60
   while not exists('timing-ready',epoch):
    if stop.wait(.005):return
    assert time.monotonic()<deadline
   first=0x11110000+epoch;second=0x22220000+epoch;answers=set();answered=0;stage=0
   send(phone,packet(210,t3=first),epoch,'beforeCommit')
   while time.monotonic()<deadline:
    if stop.is_set():return
    ready=select.select(sockets,[],[],.005)[0]
    for s in ready:
     p,source=s.recvfrom(2048);assert s is phone,'wrong peer/port received a timing response';assert source[0].lower()==target[0] and source[1]==45401
     assert len(p)==32 and p[0]==128 and p[1] in [210,211] and p[2:8]==b'\0\7'+bytes(4)
     wire.append(dict(epoch=epoch,direction='fromCE',source=source[0],port=source[1],label='timing',hex=p.hex()))
     _,kind,_,_,t1,t2,t3=struct.unpack('>BBHIQQQ',p)
     if kind==210:
      # Keep rejection probes serialized: the bounded CE UDP receive slot can
      # drop a probe if a periodic clock reply is injected in the same pump.
      # Unanswered clock requests expire normally; resume replies after probes.
      if stage<4:continue
      # Independent synthetic phone clock: 5s ahead with 20ms one-way delay.
      timestamp=t3+5*(1<<32)+(1<<32)//50;send(phone,packet(211,t3,timestamp,timestamp),epoch,'matchedResponse');answered+=1;counts['requestsAnswered']+=1
     else:
      assert t1 in [first,second] and t1 not in answers and t3>=t2 and t2>0;answers.add(t1);counts['answersReceived']+=1
    if first in answers and stage==0:send(badport,packet(210,t3=33),epoch,'wrongPort');counts['invalidSent']+=1;stage=1
    if stage==1 and exists('timing-port-rejected',epoch):send(badpeer,packet(210,t3=44),epoch,'wrongPeer');counts['invalidSent']+=1;stage=2
    if stage==2 and exists('timing-peer-rejected',epoch):send(phone,b'bad timing',epoch,'malformed');counts['invalidSent']+=1;stage=3
    if stage==3 and exists('timing-malformed-rejected',epoch):send(phone,packet(210,t3=second),epoch,'validRequest');stage=4
    if stage==4 and len(answers)==2 and answered>=3:atomic(f'timing-peer-done-{epoch:08x}.bin',struct.pack('<3I',0x55545a41,1,epoch));stage=5
    if stage==5 and exists('timing-retired',epoch):counts['epochs']+=1;break
   else:raise TimeoutError(('timing epoch',epoch,stage,answers,answered))
 except Exception as exc:errors.append(repr(exc))
client=threading.Thread(target=clients);client.start();tx=rx=0;error=None;start=time.monotonic();atomic('linux-timing-ready.json',json.dumps(dict(pid=os.getpid(),namespace=namespace,interface='aztime0')).encode())
try:
 while time.monotonic()-start<180 and not (share/'linux-timing-stop').exists():
  path=share/f'v6-tx-{tx:08x}.bin'
  if path.exists():
   p=path.read_bytes();assert 14<=len(p)<=1514 and p[12:14]==b'\x86\xdd';assert os.write(tap,p)==len(p);path.unlink();tx+=1;counts['framesToLinux']+=1
  if select.select([tap],[],[],.001)[0]:
   p=os.read(tap,2048);assert 14<=len(p)<=1514;atomic(f'v6-rx-{rx:08x}.bin',p);rx+=1;counts['framesToCE']+=1
except Exception as exc:error=repr(exc)
finally:
 stop.set();client.join(2)
 for s in sockets:s.close()
 os.close(tap);atomic('timing-wire.json',json.dumps(wire,indent=2).encode());atomic('linux-timing-result.json',json.dumps(dict(**counts,error=error,clientErrors=errors,threadClosed=not client.is_alive(),namespace=namespace,interfacesAfterStop=json.loads(ip('-j','addr').stdout))).encode())
