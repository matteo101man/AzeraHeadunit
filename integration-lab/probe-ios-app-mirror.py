"""Observe an explicitly started ReplayKit capture in the actual task iOS VM.

Run under VPhoneLab after accepting the iOS recording prompt. This never reads
the session key or substitutes screenshots for ReplayKit video callbacks.
Private raw app frames remain on D:. A failure is a useful, nonzero result.
"""
from pathlib import Path
import base64,hashlib,json,sys,time
sys.path.insert(0,'/mnt/d/iOS-research/native-mint')
from vphone_guest import Guest
ROOT=Path('/mnt/c/Users/Matteo/Desktop/AzeraHeadunit')
OUT=Path('/mnt/d/AzeraEmulators/ios-app-mirror')/str(time.time_ns())
OUT.mkdir(parents=True)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
guest=Guest()
def rpc(method,**params):
 return guest.http('POST','/v1/rpc',json.dumps(dict(id=1,method=method,params=params)).encode(),timeout=10).get('result',{})
def read(path,limit=65536):
 r=rpc('files.read',path=path,binary=True,limit=limit)
 if r.get('truncated'):raise ValueError('Capture diagnostic exceeds limit')
 return base64.b64decode(r['content'],validate=True)
build=json.loads((ROOT/'phone-bridge/iphone/build-validation.json').read_text())
report=dict(passed=False,actualIOSVM=True,physicalPhoneTested=False,appOnly=True,
 wholeDeviceMirror=False,audioTested=False,CEReceiverTested=False,
 ipaSHA256=build['ipaSHA256'],sourceSHA256=build['sourceSHA256'],
 producerSHA256=sha(Path(__file__)),observed=time.time(),timeline=[])
try:
 app=rpc('apps.info',bundle_id=build['bundleID'])
 folder=app['data_path']+'/Documents'
 entries=rpc('files.list',path=folder)['entries']
 captures=[e for e in entries if e['name'].startswith('Mirror-') and e['is_directory']]
 latest=max(captures,key=lambda e:e['mtime']);report['captureDirectory']=latest['name']
 for _ in range(12):
  status=json.loads(read(latest['path']+'/status.json'))
  if not report['timeline'] or report['timeline'][-1]!=status:report['timeline'].append(status)
  report['status']=status
  if status.get('frames',0)>=6 or status.get('state') in ['no-video-output','unavailable','start-error','capture-error','encoder-unavailable','encode-error']:break
  time.sleep(3)
 entries=rpc('files.list',path=latest['path'])['entries'];artifacts={}
 for e in entries:
  if e['name']=='config.bin' or (e['name'].startswith(('frame-','rgb565-')) and e['name'].endswith('.bin')):
   data=read(e['path'],768000);dest=OUT/e['name'];dest.write_bytes(data);artifacts[e['name']]=dict(bytes=len(data),sha256=sha(dest))
 report['artifacts']=artifacts
 report['passed']=(report['status'].get('encodedFrames',0)>0 and 'config.bin' in artifacts and 'frame-1.bin' in artifacts) or (report['status'].get('rawFrames',0)>0 and 'rgb565-1.bin' in artifacts)
 report['scope']='Actual ReplayKit callbacks and RGB565 or VideoToolbox output in the installed iOS VM app. No screenshot relay, physical iPhone, whole-device broadcast, audio or CE delivery proof.'
except Exception as exc:report['error']=type(exc).__name__+': '+str(exc)
finally:
 report['run']=str(OUT);(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n')
 (ROOT/'integration-lab/ios-app-mirror-validation.json').write_text(json.dumps(report,indent=2)+'\n')
 print(json.dumps({k:v for k,v in report.items() if k not in ['sourceSHA256','timeline']},indent=2),flush=True)
if not report['passed']:raise SystemExit(1)
