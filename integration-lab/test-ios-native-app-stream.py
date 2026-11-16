"""Production ARM USBmux/PSK/reassembly against the actual iOS VM USB device.
Native CE USB/entropy callbacks and virtual clock scheduling remain boundaries.
No usbmuxd/PC socket implements the phone protocol for this test.
"""
from pathlib import Path
import hashlib,json,queue,struct,subprocess,sys,threading,time
ROOT=Path(__file__).resolve().parents[1];base=ROOT/'phone-bridge/tests/test_ios_stream.py'
COORDINATED='--uncoordinated' not in sys.argv
source=base.read_text().split('v=VM();',1)[0].replace("ROOT/'phone-bridge/build/ios-stream'","ROOT/'phone-bridge/build/ios-stream-live'")
extra='''
#include "../../../carplay-ce/mirror-rgb565.c"
static CP_MIRROR_RGB565 mirror;static uint8_t mirror_pixels[768000];
uint32_t MirrorBegin(void){return cp_mirror_rgb565_begin(&mirror,71,mirror_pixels,sizeof mirror_pixels);}
uint32_t MirrorFeed(const uint8_t*p,uint32_t n){return cp_mirror_rgb565_feed(&mirror,71,p,n,LabClock(0));}
uint32_t MirrorMeta(uint32_t*out){out[0]=mirror.ready;out[1]=mirror.width;out[2]=mirror.height;out[3]=mirror.used;out[4]=mirror.frames;out[5]=(uint32_t)mirror_pixels;return 0;}
uint32_t MirrorConsume(void){return cp_mirror_rgb565_consume(&mirror,71,LabClock(0));}
'''
source=source.replace("(OUT/'harness.c').write_text(source)","source+="+repr(extra)+"\n(OUT/'harness.c').write_text(source)")
scope={'__file__':str(base)};exec(compile(source,str(base),'exec'),scope)
Base=scope['VM'];REGS=scope['REGS'];SYMBOLS=scope['symbols'];LR=scope['UC_ARM_REG_LR'];PC=scope['UC_ARM_REG_PC'];R0=scope['UC_ARM_REG_R0']
OUT=Path('D:/AzeraEmulators/ios-native-mirror')/str(time.time_ns());OUT.mkdir(parents=True)
build=json.loads((ROOT/'phone-bridge/iphone/build-validation.json').read_text());sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
key=Path('D:/AzeraEmulators/ios-runtime/mirror-session.key').read_bytes();assert len(key)==32
peer=None;vm=None;lines=queue.Queue();trace=[]
report=dict(passed=False,actualIOSVM=True,physicalPhoneTested=False,appOnly=True,wholeDeviceMirror=False,audioTested=False,nativeCEUSBAPIsTested=False,ARMClientExecuted=False,ARMReassemblerExecuted=False,coordinatedGuestClocks=COORDINATED,ipaSHA256=build['ipaSHA256'],sourceSHA256=build['sourceSHA256'],producerSHA256=sha(Path(__file__)),frames=[])
def request(**args):
 peer.stdin.write(json.dumps(args)+'\n');peer.stdin.flush();line=lines.get(timeout=25)
 if not line:raise ConnectionError('Actual iOS USB peer closed')
 r=json.loads(line);trace.append(dict(op=args['op'],endpoint=args.get('endpoint'),length=args.get('length'),returned=r.get('bytes')))
 if 'error' in r:raise ConnectionError(r.get('stage','')+': '+r['error'])
 return r
class Live(Base):
 def __init__(self):super().__init__();self.usb_pending=bytearray();self.u.mem_write(0x600000,key)
 def hook(self,u,pc,size,data):
  if pc not in self.hooks:return
  name=self.hooks[pc]
  if name not in ['LabRead','LabWrite']:return super().hook(u,pc,size,data)
  a=[u.reg_read(r) for r in REGS]
  if name=='LabRead':
   if not self.usb_pending:
    # Always request a full, max-packet-aligned URB. Header-sized requests
    # must be served from retained bytes, not truncate a physical USB packet.
    r=request(op='transfer',endpoint=0x81,length=32768);self.usb_pending+=bytes.fromhex(r['data'])
   n=min(a[2],len(self.usb_pending));assert n
   u.mem_write(a[1],bytes(self.usb_pending[:n]));del self.usb_pending[:n];u.mem_write(a[3],struct.pack('<I',n))
  else:
   payload=bytes(u.mem_read(a[1],a[2]));r=request(op='transfer',endpoint=1,length=len(payload),data=payload.hex());assert r['bytes']==len(payload);u.mem_write(a[3],struct.pack('<I',len(payload)))
  self.now+=5;u.reg_write(R0,1);u.reg_write(PC,u.reg_read(LR))
def change_screen(up):
 # Called between ARM record reads, with no USB transfer in flight. The Form's
 # right margin was visually inspected; these are scrolls, never action taps.
 direction=('2400','1850') if up else ('1850','2400')
 script="import sys;sys.path.insert(0,'/opt/vphone/src/vphone-linux/tools');from qmp import Qmp;q=Qmp('/opt/vphone/work/devices/iphone16-dozen-shadow-test/control.qmp');q.s.settimeout(8);q.cmd('cont')"
 subprocess.run(['wsl','-d','VPhoneLab','--exec','python3','-c',script],check=True,capture_output=True,timeout=10)
 subprocess.run(['wsl','-d','VPhoneLab','--exec','python3','/opt/vphone/src/vphone-linux/tools/qmp.py','/opt/vphone/work/devices/iphone16-dozen-shadow-test/control.qmp','swipe','1180',direction[0],'1180',direction[1],'700','20'],check=True,capture_output=True,timeout=12)
try:
 peer=subprocess.Popen(['wsl','-d','VPhoneLab','--exec','python3','/mnt/c/Users/Matteo/Desktop/AzeraHeadunit/integration-lab/ios-usb-peer.py']+(['--coordinated-clock'] if COORDINATED else []),stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True,bufsize=1)
 def reader():
  for line in peer.stdout:lines.put(line)
  lines.put('')
 threading.Thread(target=reader,daemon=True).start();descriptors=request(op='prepare');report['actualUSBDescriptors']=descriptors
 vm=Live();report['ARMClientExecuted']=True;assert vm.call('Begin',0x600000)==0,'ARM native USBmux/PSK handshake failed';assert vm.call('MirrorBegin')==0;report['ARMReassemblerExecuted']=True
 report['mutualAuthentication']=True
 for count in range(128):
  result,payload=vm.receive();assert result==0,('ARM encrypted receive failed',result)
  if not payload:report['heartbeats']=report.get('heartbeats',0)+1;continue
  assert vm.call('MirrorFeed',0x610000,len(payload))==0
  vm.call('MirrorMeta',0x630000);ready,w,h,used,frames,pointer=struct.unpack('<6I',vm.u.mem_read(0x630000,24))
  if not ready:continue
  assert 0<w<=800 and 0<h<=480 and used==w*h*2
  pixels=bytes(vm.u.mem_read(pointer,used));dest=OUT/('frame-'+str(len(report['frames'])+1)+'.bin');dest.write_bytes(pixels)
  report['frames'].append(dict(width=w,height=h,bytes=used,sha256=sha(dest)))
  assert vm.call('MirrorConsume')==0 and bytes(vm.u.mem_read(pointer,768000))==bytes(768000)
  if len(report['frames'])==3:break
  change_screen(len(report['frames'])%2==1)
 assert len(report['frames'])==3 and len({x['sha256'] for x in report['frames']})>=2
 assert vm.call('Write',0,0)==0;report['authenticatedStopSent']=True;report['passed']=True
except Exception as e:report['error']=type(e).__name__+': '+str(e)
finally:
 if peer:
  peer.stdin.close()
  try:peer.wait(timeout=10)
  except subprocess.TimeoutExpired:peer.terminate();peer.wait(timeout=5)
 report['run']=str(OUT);report['transfers']=trace
 report['clientSourceSHA256']={str(p.relative_to(ROOT)):sha(p) for p in [base,ROOT/'phone-bridge/ce/ios-stream.c',ROOT/'phone-bridge/ce/ios-stream.h',ROOT/'iphone-usb/core/wire.h',ROOT/'pc-access/channel.c',ROOT/'carplay-ce/mirror-rgb565.c',ROOT/'carplay-ce/mirror-rgb565.h']}
 report['scope']='Production C ARM USBmux negotiation, mutual PSK crypto and RGB565 reassembly against the actual iOS VM ReplayKit/CryptoKit app over actual virtual USB. Host callbacks supply USB transfers, entropy and virtual ticks; no synthetic phone or PC usbmuxd client. No native CE USB driver callback, G Market page, physical timing, whole-device capture or audio acceptance.'
 (OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');(ROOT/'integration-lab/ios-native-app-stream-validation.json').write_text(json.dumps(report,indent=2)+'\n')
 print(json.dumps({k:v for k,v in report.items() if k not in ['sourceSHA256','clientSourceSHA256','transfers','actualUSBDescriptors']},indent=2),flush=True)
if not report['passed']:raise SystemExit(1)
