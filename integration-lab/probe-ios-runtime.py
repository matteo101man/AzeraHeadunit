"""Credential-free guest capability and live virtual USB topology probe."""
from pathlib import Path
import hashlib,json,sys,time
sys.path.insert(0,'/mnt/d/iOS-research/native-mint')
sys.path.insert(0,'/opt/vphone/src/vphone-linux/tools')
from vphone_guest import Guest
from qmp import Qmp
OUT=Path('/mnt/d/AzeraEmulators/ios-runtime');OUT.mkdir(exist_ok=True)
guest=Guest();result={'time':time.time(),'physicalPhoneTested':False}
result['screen']=guest.rpc('device.screen')
result['network']=guest.rpc('device.network')
result['script']=guest.script('''
var p=ObjC.use('NSProcessInfo').processInfo();
var cb=ObjC.use('CBCentralManager');
({version:p.operatingSystemVersionString(),memory:Number(p.physicalMemory()),
  bluetooth_authorization:Number(cb.authorization())});
''',timeout=45)
q=Qmp('/opt/vphone/work/devices/iphone16-dozen-shadow-test/control.qmp')
q.s.settimeout(8)
children=q.cmd('qom-list',path='/machine/unattached')['return']
usb=[x['name'] for x in children if x.get('type')=='child<vresearch-vusb>']
result['virtualUSBObjects']=[]
for name in usb:
    path='/machine/unattached/'+name
    result['virtualUSBObjects'].append({'path':path,'chardev':q.cmd('qom-get',path=path,property='chardev')})
shot=OUT/'runtime.png'
result['screenshot']=q.cmd('screendump',filename=str(shot),format='png')
q.f.close();q.s.close()
if shot.is_file():result['screenshotSHA256']=hashlib.sha256(shot.read_bytes()).hexdigest()
(OUT/'validation.json').write_text(json.dumps(result,indent=2)+'\n')
print(json.dumps(result,indent=2))
