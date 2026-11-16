"""Actual CE ARM DLL callbacks -> actual iOS VM USB -> production reassembler.
USB_FUNCS scheduling/files/mutexes are host fixtures; no physical CE acceptance.
"""
from pathlib import Path
import hashlib,json,queue,struct,subprocess,sys,threading,time
ROOT=Path(__file__).resolve().parents[1];base=ROOT/'iphone-usb/tests/arm_test.py'
scope={'__file__':str(base)};exec(compile(base.read_text().split('results=[]',1)[0],str(base),'exec'),scope)
Base=scope['VM'];REGS=scope['REGS'];R0=scope['UC_ARM_REG_R0'];PC=scope['UC_ARM_REG_PC'];LR=scope['UC_ARM_REG_LR']
OUT=Path('D:/AzeraEmulators/ios-native-driver')/str(time.time_ns());OUT.mkdir(parents=True)
key=Path('D:/AzeraEmulators/ios-runtime/mirror-session.key').read_bytes();assert len(key)==32
peer=None;lines=queue.Queue();trace=[];sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
report=dict(passed=False,actualIOSVM=True,physicalPhoneTested=False,physicalCEUSBTested=False,appOnly=True,wholeDeviceMirror=False,frames=[],driverSHA256=sha(ROOT/'iphone-usb/dist/AzeraIPhone.dll'))
def request(**args):
 peer.stdin.write(json.dumps(args)+'\n');peer.stdin.flush();r=json.loads(lines.get(timeout=25));trace.append(dict(op=args['op'],requested=args.get('length'),returned=r.get('bytes')))
 if 'error' in r:raise RuntimeError(r)
 return r
class Live(Base):
 def __init__(self,device,config):
  super().__init__(command=5);self.device_bytes=device;self.config_bytes=config;self.u.mem_map(0x900000,0x100000);self.u.mem_write(self.info,struct.pack('<I',32)+device+b'\0\0'+struct.pack('<II',0,0x714000));self.u.mem_write(0x714000,struct.pack('<I',28)+config[:9]+b'\0'*15);self.u.mem_write(self.native,struct.pack('<I',28)+config[9:18]+b'\0'*15)
 def call(self,address,args):
  sp=0x8ff000
  for i,r in enumerate(REGS):self.u.reg_write(r,args[i] if i<len(args) else 0)
  for i,v in enumerate(args[4:]):self.put(sp+i*4,v)
  self.u.reg_write(scope['UC_ARM_REG_SP'],sp);self.u.reg_write(LR,0x50fff0);self.u.emu_start(address,0,count=100000000);assert self.u.reg_read(PC)==0x50fff0,'ARM instruction budget';return self.u.reg_read(R0)
 def hook(self,u,a,size,ctx):
  name=self.shims.get(a)
  if name is None:return super().hook(u,a,size,ctx)
  v=[u.reg_read(r) for r in REGS]+list(struct.unpack('<6I',u.mem_read(u.reg_read(scope['UC_ARM_REG_SP']),24)));ret=1
  if name=='descriptor':
   data=(self.device_bytes if v[4]==1 else self.config_bytes)[:v[7]];u.mem_write(v[8],data);self.transferred=len(data);ret=20
  elif name=='GetModuleFileNameW':u.mem_write(v[1],'\\DiskB\\AzeraIPhone.dll\0'.encode('utf-16le'));ret=22
  elif name=='CreateFileW' and v[1]==0x80000000:ret=44
  elif name=='ReadFile' and v[0]==44:
   data=b'AZMR0001'+key;u.mem_write(v[1],data);self.put(v[3],40)
  elif name=='CreateMutexW':
   chars=bytearray();p=v[2]
   if p:
    while bytes(u.mem_read(p,2))!=b'\0\0':chars.extend(u.mem_read(p,2));p+=2
   if chars.decode('utf-16le')=='AzeraIPhone.AppScreen.Lock.v1':ret=51
   else:return super().hook(u,a,size,ctx)
  elif name=='CreateFileMappingW' and v[4]==768040:ret=52
  elif name=='MapViewOfFile' and v[0]==52:ret=0x900000
  elif name=='ReleaseMutex' and v[0]==51:
   header=struct.unpack('<10I',u.mem_read(0x900000,40))
   if header[3]==2:
    w,h,n=header[7:10];assert n==w*h*2 and n<=768000;pixels=bytes(u.mem_read(0x900028,n));dest=OUT/('frame-'+str(len(report['frames'])+1)+'.bin');dest.write_bytes(pixels);report['frames'].append(dict(width=w,height=h,bytes=n,sha256=sha(dest)))
    if len(report['frames'])==3:self.put(self.mail+24,6)
  elif name=='bulk':
   self.last_request='bulk';self.aborted=False
   if v[0]==30:
    data=bytes(u.mem_read(v[5],v[4]));assert data
    request(op='transfer',endpoint=1,length=len(data),data=data.hex());self.transferred=len(data)
   else:
    assert v[4]==32768;r=request(op='transfer',endpoint=0x81,length=v[4]);data=bytes.fromhex(r['data']);u.mem_write(v[5],data);self.transferred=len(data)
   ret=20
  elif name=='GetTickCount':ret=self.tick
  else:return super().hook(u,a,size,ctx)
  u.reg_write(R0,ret);u.reg_write(PC,u.reg_read(LR))
try:
 peer=subprocess.Popen(['wsl','-d','VPhoneLab','--exec','python3','/mnt/c/Users/Matteo/Desktop/AzeraHeadunit/integration-lab/ios-usb-peer.py'],stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True,bufsize=1)
 def reader():
  for line in peer.stdout:lines.put(line)
 threading.Thread(target=reader,daemon=True).start();descriptor=request(op='prepare');device=bytes.fromhex(descriptor['device']);config=bytes.fromhex(descriptor['config'])
 vm=Live(device,config);assert vm.attach()==1;vm.call(vm.worker,[0]);assert len(report['frames'])==3,vm.summary();assert vm.get(0x900000+12)==0;assert bytes(vm.u.mem_read(0x900028,768000))==bytes(768000)
 report.update(passed=True,actualARMDriverCallbacksExecuted=True,authenticatedUSBStream=True,stopClearedPublicPixels=True)
except Exception as e:report['error']=type(e).__name__+': '+str(e)
finally:
 if peer:
  peer.stdin.close()
  try:peer.wait(timeout=10)
  except subprocess.TimeoutExpired:peer.terminate();peer.wait(timeout=5)
 report['run']=str(OUT);report['transfers']=trace;report['sourceSHA256']={str(p.relative_to(ROOT)):sha(p) for p in [Path(__file__),ROOT/'iphone-usb/ce/driver.c',ROOT/'iphone-usb/ce/app-worker.h',ROOT/'iphone-usb/ce/app-screen.h',ROOT/'phone-bridge/ce/ios-stream.c']}
 (OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');(ROOT/'integration-lab/ios-native-driver-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ['transfers','sourceSHA256']},indent=2),flush=True)
if not report['passed']:raise SystemExit(1)
