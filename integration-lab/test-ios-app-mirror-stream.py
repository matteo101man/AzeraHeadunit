"""Live Swift CryptoKit -> USBmux -> independent PC authentication and pixels."""
from pathlib import Path
import hashlib,json,queue,struct,subprocess,sys,threading,time
ROOT=Path(__file__).resolve().parents[1];sys.path.insert(0,str(ROOT/'pc-access'))
from channel import Channel
OUT=Path('D:/AzeraEmulators/ios-live-mirror')/str(time.time_ns());OUT.mkdir(parents=True)
class Peer:
 def __init__(self):
  self.p=subprocess.Popen(['wsl','-d','VPhoneLab','--exec','python3','/mnt/c/Users/Matteo/Desktop/AzeraHeadunit/integration-lab/ios-app-mirror-stream.py'],stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True,bufsize=1);self.lines=queue.Queue();self.closed=False
  def reader():
   for line in self.p.stdout:self.lines.put(line)
   self.lines.put('')
  threading.Thread(target=reader,daemon=True).start();assert self.reply()['ready']
 def settimeout(self,_):pass
 def reply(self):
  line=self.lines.get(timeout=35)
  if not line:raise ConnectionError('USBmux app adapter closed')
  r=json.loads(line)
  if 'error' in r:raise ConnectionError(r['error'])
  return r
 def request(self,**args):self.p.stdin.write(json.dumps(args)+'\n');self.p.stdin.flush();return self.reply()
 def recv(self,n):return bytes.fromhex(self.request(op='read',length=n)['data'])
 def sendall(self,data):assert self.request(op='write',data=data.hex())['written']==len(data)
 def close(self):
  if self.closed:return
  self.closed=True
  try:self.p.stdin.write('{"op":"close"}\n');self.p.stdin.flush();self.p.stdin.close();self.p.wait(timeout=5)
  except Exception:self.p.terminate();self.p.wait(timeout=5)
key=Path('D:/AzeraEmulators/ios-runtime/mirror-session.key').read_bytes();assert len(key)==32
build=json.loads((ROOT/'phone-bridge/iphone/build-validation.json').read_text());sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
report=dict(passed=False,actualIOSVM=True,physicalPhoneTested=False,appOnly=True,wholeDeviceMirror=False,audioTested=False,CEReceiverTested=False,ipaSHA256=build['ipaSHA256'],sourceSHA256=build['sourceSHA256'],producerSHA256=sha(Path(__file__)),peerSHA256=sha(Path(__file__).with_name('ios-app-mirror-stream.py')),frames=[])
peer=None;channel=None
try:
 peer=Peer()
 try:Channel(peer,bytes([key[0]^1])+key[1:],pc=False)
 except ValueError:report['incorrectKeyRejected']=True
 else:raise AssertionError('Wrong pairing key accepted')
 peer.close();peer=Peer();channel=Channel(peer,key,pc=False);report['mutualAuthentication']=True
 gesturesDone=threading.Event()
 def gesture_changes():
  # The app Form was visually inspected before this test. Scroll its visible
  # blank right margin to generate real display updates without tapping actions.
  for start,end in [(2400,1900),(1900,2400),(2400,1900),(1900,2400)]:
   if gesturesDone.wait(4):break
   subprocess.run(['wsl','-d','VPhoneLab','--exec','python3','/opt/vphone/src/vphone-linux/tools/qmp.py','/opt/vphone/work/devices/iphone16-dozen-shadow-test/control.qmp','swipe','1180',str(start),'1180',str(end),'700','20'],capture_output=True,timeout=12)
 gestureThread=threading.Thread(target=gesture_changes,daemon=True);gestureThread.start()
 pixels=None;used=0;stamp=last=0;records=0;deadline=time.monotonic()+150
 while len(report['frames'])<3 and time.monotonic()<deadline:
  body=channel.receive();records+=1
  if not body:report['heartbeats']=report.get('heartbeats',0)+1;continue
  assert len(body)>=25
  kind,w,h,current,offset=struct.unpack_from('<IIIQI',body);assert kind==3 and 0<w<=800 and 0<h<=480 and w%2==h%2==0
  if offset==0:
   assert current>last;pixels=bytearray(w*h*2);used=0;stamp=current;shape=(w,h)
  assert pixels is not None and current==stamp and (w,h)==shape and offset==used and used+len(body)-24<=len(pixels)
  pixels[used:used+len(body)-24]=body[24:];used+=len(body)-24
  if used==len(pixels):
   dest=OUT/('frame-'+str(len(report['frames'])+1)+'.bin');dest.write_bytes(pixels);last=stamp
   report['frames'].append(dict(width=w,height=h,bytes=len(pixels),sha256=sha(dest),timestamp=stamp));pixels=None
 report['encryptedRecords']=records;report['passed']=len(report['frames'])==3 and report.get('incorrectKeyRejected',False)
 channel.send(b'');report['authenticatedStopSent']=True
except Exception as e:report['error']=type(e).__name__+': '+str(e)
finally:
 if 'gesturesDone' in globals():gesturesDone.set();gestureThread.join(timeout=15)
 if channel:channel.close()
 elif peer:peer.close()
 report['run']=str(OUT);report['scope']='Live ReplayKit RGB565 buffers from the actual Swift iOS app, mutual PSK proof and sequenced CryptoKit AEAD verified independently on PC, through actual VM USB/IP and isolated USBmuxd. No synthetic phone or screenshot relay. No native CE USB transport, whole-device capture, audio or physical phone acceptance.'
 (OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');(ROOT/'integration-lab/ios-live-mirror-validation.json').write_text(json.dumps(report,indent=2)+'\n')
 print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
if not report['passed']:raise SystemExit(1)
