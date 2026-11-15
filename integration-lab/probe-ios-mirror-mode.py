"""Query the actual iOS VM's Valeria USB capture mode; no phone responder stub."""
from pathlib import Path
import hashlib,json,queue,struct,subprocess,threading,time
ROOT=Path(__file__).resolve().parents[1];OUT=Path('D:/AzeraEmulators/ios-mirror-mode');OUT.mkdir(parents=True,exist_ok=True)
peer=subprocess.Popen(['wsl','-d','VPhoneLab','--exec','python3','/mnt/c/Users/Matteo/Desktop/AzeraHeadunit/integration-lab/ios-usb-peer.py'],stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True,bufsize=1)
lines=queue.Queue()
def reader():
 for line in peer.stdout:lines.put(line)
 lines.put('')
threading.Thread(target=reader,daemon=True).start()
trace=[];result=dict(time=time.time(),actualIOSVM=True,physicalPhone=False,quickTimeCaptureEstablished=False)
def request(**args):
 peer.stdin.write(json.dumps(args)+'\n');peer.stdin.flush();line=lines.get(timeout=20)
 if not line:raise RuntimeError('Virtual USB peer exited: '+peer.stderr.read()[-1000:])
 r=json.loads(line);trace.append(dict(request=args,response=r))
 if 'error' in r:raise RuntimeError(r['error'])
 return r
def control(request_number,value,index,length):
 return bytes.fromhex(request(op='control',setup=struct.pack('<BBHHH',0xc0,request_number,value,index,length).hex())['data'])
try:
 before=request(op='prepare');result['before']=before
 result['getMode']=control(0x45,0,0,4).hex()
 result['setValeriaMode']=control(0x52,0,2,1).hex()
 device=bytes.fromhex(request(op='control',setup=struct.pack('<BBHHH',0x80,6,0x100,0,18).hex())['data'])
 configs=[]
 for index in range(device[17]):
  header=bytes.fromhex(request(op='control',setup=struct.pack('<BBHHH',0x80,6,0x200+index,0,9).hex())['data']);size=int.from_bytes(header[2:4],'little')
  config=bytes.fromhex(request(op='control',setup=struct.pack('<BBHHH',0x80,6,0x200+index,0,size).hex())['data']);configs.append(config.hex())
 result['afterConfigurations']=configs
 found=[]
 for hexdata in configs:
  raw=bytes.fromhex(hexdata);at=0
  while at+2<=len(raw) and raw[at]>=2:
   n=raw[at]
   if at+n>len(raw):break
   if raw[at+1]==4 and n>=9 and raw[at+5:at+8]==b'\xff\x2a\xff':found.append(dict(configuration=raw[5],interface=raw[at+2]))
   at+=n
 result['captureInterfaces']=found;result['captureInterfaceExposed']=bool(found)
except Exception as e:result['error']=type(e).__name__+': '+str(e)
finally:
 peer.stdin.close()
 try:peer.wait(timeout=10)
 except subprocess.TimeoutExpired:peer.terminate();peer.wait(timeout=10)
 # A failed/cancelled virtual transfer must never leave coordinated iOS paused.
 resume="import sys;sys.path.insert(0,'/opt/vphone/src/vphone-linux/tools');from qmp import Qmp;q=Qmp('/opt/vphone/work/devices/iphone16-dozen-shadow-test/control.qmp');q.s.settimeout(8);q.cmd('cont')"
 result['resumeExit']=subprocess.run(['wsl','-d','VPhoneLab','--exec','python3','-c',resume],capture_output=True,timeout=12).returncode
 result['trace']=trace
 result['producerSHA256']=hashlib.sha256(Path(__file__).read_bytes()).hexdigest()
 (OUT/'validation.json').write_text(json.dumps(result,indent=2)+'\n')
 (OUT/(str(time.time_ns())+'.json')).write_text(json.dumps(result,indent=2)+'\n')
 print(json.dumps({k:v for k,v in result.items() if k not in ['trace','before','afterConfigurations']},indent=2))
