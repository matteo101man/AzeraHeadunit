"""Verify the built companion's installation and interactive launch in our VM.
Run in VPhoneLab. Does not enter passcodes, pair radios or change account state.
"""
from pathlib import Path
import hashlib,json,sys,time
sys.path.insert(0,'/mnt/d/iOS-research/native-mint')
sys.path.insert(0,'/opt/vphone/src/vphone-linux/tools')
from vphone_guest import Guest
from qmp import Qmp

ROOT=Path('/mnt/c/Users/Matteo/Desktop/AzeraHeadunit')
APP=ROOT/'phone-bridge/iphone'
build=json.loads((APP/'build-validation.json').read_text())
ipa=APP/'xtool/AzeraBridgeLab.ipa'
assert build['ipaSHA256']==hashlib.sha256(ipa.read_bytes()).hexdigest()
for name,value in build['sourceSHA256'].items():
    assert hashlib.sha256((APP/name).read_bytes()).hexdigest()==value,name
run=Path('/mnt/d/AzeraEmulators/ios-companion')/str(time.time_ns());run.mkdir(parents=True)
result=dict(time=time.time(),ipaSHA256=build['ipaSHA256'],sourceSHA256=build['sourceSHA256'],
            producerSHA256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
            installed=False,launched=False,foregroundVerified=False,physicalBLETested=False,
            scope='Actual packaged SwiftUI/CoreBluetooth app in iOS VM; no BLE peripheral, RF or CE transfer is implied')
guest=Guest()
phase='installation'
try:
    result['installation']=guest.rpc('apps.info',bundle_id=build['bundleID'])
    result['installed']=result['installation'].get('bundle_id')==build['bundleID']
    if not result['installed']:raise RuntimeError('Installed bundle ID did not match')
    print('Verified installed bundle; checking unlock.',flush=True)
    phase='unlock'
    body=json.dumps({'id':1,'method':'screen.unlock','params':{'timeout':45}}).encode()
    result['unlock']=guest.http('POST','/v1/rpc',body,timeout=55).get('result',{})
    phase='launch'
    result['launch']=guest.rpc('apps.launch',bundle_id=build['bundleID'])
    phase='foreground'
    result['foreground']=guest.rpc('apps.foreground')
    result['foregroundVerified']=result['foreground'].get('bundle_id')==build['bundleID'] and result['foreground'].get('verified') is True
    result['launched']=result['foregroundVerified']
    print('Foreground verified: '+str(result['foregroundVerified']),flush=True)
    phase='uiSnapshot'
    body=json.dumps({'id':1,'method':'ui.tree','params':{'nested':True,'max_elements':120,'max_depth':20,'timeout_ms':5000}}).encode()
    result['ui']=guest.http('POST','/v1/rpc',body,timeout=15).get('result',{})
except Exception as exc:
    result[phase+'Error']=type(exc).__name__+': '+str(exc)
finally:
    try:
        session=json.loads(Path('/mnt/d/AzeraEmulators/ios-usb-session.json').read_text(encoding='utf-8-sig'))
        q=Qmp(session['qmp']);q.s.settimeout(8)
        result['vmState']=q.cmd('query-status')
        shot=run/'screen.png';q.cmd('screendump',filename=str(shot),format='png');q.f.close();q.s.close()
        result['screenshot']=str(shot);result['screenshotSHA256']=hashlib.sha256(shot.read_bytes()).hexdigest()
    except Exception as exc:result['screenshotError']=str(exc)
    result['passed']=result['installed'] and result['launched'] and result['foregroundVerified']
    (run/'validation.json').write_text(json.dumps(result,indent=2)+'\n')
    (ROOT/'integration-lab/ios-companion-validation.json').write_text(json.dumps(result,indent=2)+'\n')
    build['installedInVM']=result['installed'];build['launchedInVM']=result['launched']
    build['vmValidation']='integration-lab/ios-companion-validation.json'
    (APP/'build-validation.json').write_text(json.dumps(build,indent=2)+'\n')
    print(json.dumps({k:v for k,v in result.items() if k not in ['ui','installation','sourceSHA256']},indent=2))
