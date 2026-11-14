"""Bind responsiveness release proofs to files without claiming car validation."""
from pathlib import Path
import hashlib,json
ROOT=Path(__file__).resolve().parents[2]
OUT=ROOT/'usb-sky-menu/AzeraSafeMenu-v1'
def read(name):return json.loads((ROOT/name).read_text(encoding='utf-8'))
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
scene=sha(OUT/'AzeraScene.dll');rows=[]
for name in ('safe-bluetooth-routing-arm-validation.json','safe-bluetooth-menu-arm-validation.json',
             'safe-bluetooth-diagnostics-arm-validation.json','safe-voice-ui-arm-validation.json',
             'safe-status-observer-scene-validation.json','safe-status-refresh-arm-validation.json'):
    j=read('usb-sky-menu/'+name)
    assert all(c['passed'] for c in j['cases']),name
    assert j.get('sha256',j.get('sceneSha256',j.get('sceneSHA256')))==scene,name
    rows.append({'report':name,'cases':len(j['cases'])})
runtime=read('usb-sky-menu/source-safe-scene/runtime-log-validation.json')
assert runtime['productionSourceSHA256']==sha(ROOT/'usb-sky-menu/source-safe-scene/runtime-log.c')
assert all(c['passed'] for c in runtime['cases'])
installer=read('usb-sky-menu/safe-installer-native-validation.json')
assert installer['passed'] and installer['installerSHA256']==sha(OUT/'AzeraMenuInstall.exe')
launcher=read('usb-sky-menu/safe-splash-launcher-arm-validation.json')
assert launcher['passed'] and launcher['sha256']==sha(OUT/'MatMessage.dll')
native=read('analysis/prototypes/responsive-native/native-validation.json')
assert native['passed'] and native['sceneSHA256']==scene
assert native['loaderSHA256']==sha(OUT/'MatMessage.dll')
assert native['asyncRuntimeLogWritten'] and native['actualUTF16ExportVerified']
report={'softwareChecksPassed':True,'physicalCarTested':False,'sceneSHA256':scene,
        'checks':rows,'asyncRuntimeWriterCases':len(runtime['cases']),
        'nativeInstaller':installer,'nativeApp':native,
        'originalSkipProof':read('analysis/prototypes/bt-route-proof/original-skip-route.json'),
        'carFindings':read('analysis/prototypes/bt-route-proof/car-runtime2-review.json'),
        'limitations':['New physical-car latency unmeasured.',
                       'Skip packet matches OEM; live AVRCP receiver guards remain unobserved.',
                       'Saved profile capability bytes do not establish live connection capability.'],
        'files':{p.name:sha(p) for p in OUT.iterdir() if p.is_file() and p.name!='FILES-SHA256.json'}}
(ROOT/'usb-sky-menu/safe-responsive-validation.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
print(json.dumps({'softwareChecksPassed':True,'sceneCases':sum(r['cases'] for r in rows),
                  'asyncRuntimeWriterCases':len(runtime['cases'])}))
