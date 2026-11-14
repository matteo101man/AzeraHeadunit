"""Bind splash software checks to the exact release files; native report separate."""
from pathlib import Path
import json, hashlib

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'usb-sky-menu/AzeraSafeMenu-v1'
def read(path): return json.loads((ROOT / path).read_text())
def sha(path): return hashlib.sha256(path.read_bytes()).hexdigest()

rows = []
for report, payload in [
    ('usb-sky-menu/source-safe-splash/splash-arm-validation.json', 'AzeraHeronSplash.exe'),
    ('usb-sky-menu/safe-splash-launcher-arm-validation.json', 'MatMessage.dll'),
]:
    j = read(report)
    assert j['passed'] and all(c['passed'] for c in j['cases'])
    assert j['sha256'] == sha(OUT / payload)
    rows.append({'report': report, 'sha256': j['sha256'], 'passingCases': len(j['cases'])})
for report in ['usb-sky-menu/safe-loader-arm-validation.json',
               'usb-sky-menu/safe-installer-arm-validation.json',
               'analysis/capabilities/agree-splash-arm-validation.json']:
    j = read(report)
    assert all(c['passed'] for c in j['cases'])
    rows.append({'report': report, 'passingCases': len(j['cases'])})
native = read('usb-sky-menu/safe-installer-native-validation.json')
assert native['passed'] and native['installerSHA256'] == sha(OUT / 'AzeraMenuInstall.exe')
asset = read('usb-sky-menu/source-safe-splash/assets/asset-manifest.json')
assert asset['bmpSHA256'] == sha(OUT / 'HeronSplash.bmp')
assert sha(OUT / 'AzeraScene.dll') == 'e3e5c63c725ec362d59c87727f41db81fa344c16dcaafbc1a6822d1134bc127c'
result = {
    'softwareChecksPassed': True, 'physicalCarTested': False,
    'checks': rows, 'nativeInstaller': native, 'asset': asset,
    'nativeSplash': read('analysis/prototypes/heron-native/native-validation.json'),
    'sceneUnchanged': True,
    'limits': ['Native splash observations are recorded separately; ARM checks do not prove physical-car delivery.',
               'Four-second normal Agree input preserves OEM readiness; disabled Agree remains visible for manual continuation.'],
    'releaseFiles': [{'file': p.name, 'bytes': p.stat().st_size, 'sha256': sha(p)}
                     for p in sorted(OUT.iterdir()) if p.is_file() and p.name != 'FILES-SHA256.json'],
}
(ROOT / 'usb-sky-menu/safe-heron-release-validation.json').write_text(json.dumps(result, indent=2) + '\n')
print(json.dumps({'softwareChecksPassed': True, 'passingCases': sum(r['passingCases'] for r in rows)}))
