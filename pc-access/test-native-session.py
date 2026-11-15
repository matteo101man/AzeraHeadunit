"""Encrypted PC client -> actual original-ROM CE dispatcher, files and desktop.
The file-mailbox adapter is deliberately distinct from production TCP.
"""
from pathlib import Path
import hashlib,hmac,json,re,secrets,struct,subprocess,sys,threading,time
from cryptography.hazmat.primitives import hashes
from cryptography.hazmat.primitives.kdf.hkdf import HKDF
HERE=Path(__file__).resolve().parent;ROOT=HERE.parent;TOOLS=ROOT/'analysis/emulator-tools'
sys.path.insert(0,str(HERE));from channel import Channel;from client import Client
OUT=HERE/'build/session';OUT.mkdir(parents=True,exist_ok=True)
run=ROOT/'analysis/prototypes/usb-startup'/('pc-session-'+str(time.time_ns()));share=run/'share';share.mkdir(parents=True)
pins={};sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
def expand(p):
 pins[str(p.relative_to(ROOT))]=sha(p)
 return re.sub(r'^#include "([^"\n]+)"',lambda m:expand(p.parent/m[1]),p.read_text(),flags=re.M)
(run/'collector.c').write_text(expand(HERE/'native-session-probe.c'))
archive=ROOT/'carplay-ce/build/crypto/libazera-crypto.a';template=ROOT/'usb-sky-menu/source-local/base/build-exe.py';code=template.read_text()
code=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',code,flags=re.M);code=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({share.as_posix()!r})',code,flags=re.M)
code=code.replace("exe=OUT/'AzeraCollector.exe'","exe=OUT/'AzeraUsbStartupProbe.exe'").replace('.data : { *(.data*) }','.data : { LONG(0); *(.data*) }').replace("'imports.o','-target'","'imports.o',"+repr(str(archive))+",'-target'")
(run/'build.py').write_text(code);r=subprocess.run([sys.executable,str(run/'build.py')],capture_output=True,text=True);assert not r.returncode,(r.stdout+r.stderr)[-6000:]
(share/'AZERA-PC-SESSION-LAB.marker').write_text('Private original-ROM validation only. No actual user pairing keys.\n')
def wait(path,timeout=140):
 end=time.monotonic()+timeout
 while time.monotonic()<end:
  if path.exists() and path.stat().st_size:return path.read_bytes()
  time.sleep(.02)
 raise TimeoutError(path.name)
def atomic(path,data):
 tmp=path.with_suffix('.tmp');tmp.write_bytes(data);tmp.replace(path)
class Mailbox:
 def __init__(self):self.number=0;self.pending=b'';self.closed=False
 def sendall(self,data):self.number+=1;atomic(share/f'request-{self.number:04}.bin',data)
 def recv(self,n):
  if self.closed:return b''
  if not self.pending:self.pending=wait(share/f'reply-{self.number:04}.bin',40)
  data,self.pending=self.pending[:n],self.pending[n:];return data
 def close(self):self.closed=True
outcome={};failures=[]
def pc():
 try:
  hello=wait(share/'ce-hello.bin');assert len(hello)==40 and hello[:8]==b'AZPC0001'
  key=bytes((i*7+1)%256 for i in range(32));t=hello+secrets.token_bytes(32)
  atomic(share/'host-hello.bin',t[40:]+hmac.digest(key,t+b'P','sha512'))
  assert hmac.compare_digest(wait(share/'ce-auth.bin'),hmac.digest(key,t+b'C','sha512'))
  def derive(info):return HKDF(algorithm=hashes.SHA512(),length=32,salt=t,info=info).derive(key)
  channel=Channel.__new__(Channel);channel.sock=Mailbox();channel.tx=derive(b'AZPC PC to CE v1');channel.rx=derive(b'AZPC CE to PC v1');channel.sent=channel.received=0;channel.ready=True
  client=Client(channel);root=client.list('\\');assert root
  payload=bytes((i*43+29)%256 for i in range(131333));source=OUT/'upload-source.bin';source.write_bytes(payload)
  client.upload(source,'\\DiskB\\pc-資料.bin');assert (share/'pc-資料.bin').read_bytes()==payload
  entries=client.list('\\DiskB');entry=next(x for x in entries if x['name']=='pc-資料.bin');assert entry['size']==len(payload)
  target=OUT/('download-'+str(time.time_ns())+'.bin');client.download('\\DiskB\\pc-資料.bin',target,len(payload));assert target.read_bytes()==payload
  client.call(3,struct.pack('<QI',100,51)+'\\DiskB\\cancelled.bin\0'.encode('utf-16le'));client.call(4,struct.pack('<I',51)+b'short');client.call(6);assert not (share/'cancelled.bin').exists() and not list(share.glob('cancelled.bin.azpc*'))
  try:client.upload(source,'\\DiskB\\pc-資料.bin');raise AssertionError('Existing target overwritten')
  except OSError:pass
  w,h,pixels=client.capture();assert (w,h)==(800,480) and len(pixels)==w*h*2 and any(pixels)
  (OUT/'desktop-rgb565.bin').write_bytes(pixels)
  from PIL import Image
  import numpy as np
  data=np.frombuffer(pixels,dtype='<u2').reshape(h,w);rgb=np.stack([((data>>11)&31)*255//31,((data>>5)&63)*255//63,(data&31)*255//31],axis=-1).astype('uint8');Image.fromarray(rgb).save(OUT/'desktop.png')
  client.pointer(1,130,140);client.pointer(2,130,140);client.key(True,65);client.key(False,65)
  client.key(True,16);client.pointer(1,150,160);client.release();client.close()
  outcome.update(authenticated=True,uploadBytes=len(payload),downloadBytes=len(payload),independentBytesMatched=True,cancelledUploadRemoved=True,existingTargetPreserved=True,desktopSHA256=hashlib.sha256(pixels).hexdigest(),desktopSize=[w,h],commands=channel.sent)
 except Exception as e:failures.append(type(e).__name__+': '+str(e))
thread=threading.Thread(target=pc,daemon=True);thread.start()
sys.path.insert(0,str(TOOLS));import test_azera_boot as boot
sys.path.insert(0,str(ROOT/'usb-sky-menu/source-replacement'));import native_host
host=native_host.prepare(boot,'pc-session-native-host')
result=boot.run(tag='pc-session',guest_additions=True,application=False,seconds=240,usb_startup_test_root=share,usb_startup_positive_control=True,private_completion_marker=(share/'pc-session-result.txt','native PC session complete'))
thread.join(5)
raw=(share/'pc-session-info.bin').read_bytes() if (share/'pc-session-info.bin').exists() else b'';values=list(struct.unpack('<16I',raw)) if len(raw)==64 else []
lines=(TOOLS/'azera-pc-session-boot.log').read_text(errors='replace').splitlines();start=next((i for i,s in enumerate(lines) if 'Azera legacy autorun queued entry=0' in s),None);exceptions=[s for s in lines[start:] if "Exception '" in s] if start is not None else ['No dispatch']
passed=not failures and not thread.is_alive() and values[:3]==[0x53435a41,1,1] and values[4:8]==[1]*4 and values[8]>=2 and values[9]>=2 and values[10]>=2 and values[11]>=2 and values[12]==1 and not exceptions and result['stoppedOnPrivateCompletion'] and not result['fatalReported']
report=dict(passed=passed,failures=failures,results=values,sourceSHA256=pins,client=outcome,boot=result,host=host,run=str(run),nativeCEFilesAndGDITested=True,nativeCEInjectedInputTested=True,physicalHIDTested=False,productionTCPTested=False,transport='authenticated encrypted records over private test mailbox')
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ['sourceSHA256','boot','host']},indent=2));assert passed
