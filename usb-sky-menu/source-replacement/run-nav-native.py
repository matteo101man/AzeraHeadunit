"""Retained OEM NAV registration against a passive replacement IPC fixture."""
from pathlib import Path
import hashlib,json,shutil,sys,time
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
OUT=HERE.parent/'GMarket-replacement-v1-candidate'
tested_sources={name:hashlib.sha256((HERE/name).read_bytes()).hexdigest() for name in ('runtime/nav-owner.c','runtime/nav-owner.h','runtime/legacy.c','runtime/nav-route.c','runtime/nav-route.h')}
archive=OUT/'nav-native-runs'/str(time.time_ns());archive.mkdir(parents=True,exist_ok=True)
for name in ('nav-native-validation.json','nav-native-console.txt'):
 if (OUT/name).exists():shutil.copyfile(OUT/name,archive/name)
SHARE=ROOT/'analysis/prototypes/usb-startup/gmarket-nav-test/share';SHARE.mkdir(parents=True,exist_ok=True)
nav=ROOT/'My Device/DiskA/application/NAVI'
shutil.copytree(nav,SHARE/'NAVI',dirs_exist_ok=True)
originals={}
for p in nav.rglob('*'):
 if p.is_file():originals[str(p.relative_to(ROOT))]=hashlib.sha256(p.read_bytes()).hexdigest()
for p in (ROOT/'My Device/DiskA/Shared').glob('*.dll'):
 shutil.copyfile(p,SHARE/'NAVI'/p.name)
 originals[str(p.relative_to(ROOT))]=hashlib.sha256(p.read_bytes()).hexdigest()
shutil.copyfile(ROOT/'My Device/DiskA/Model.bin',SHARE/'Model.bin')
cfg=nav/'NaviCfg.inf'
data=cfg.read_bytes().replace(b'/DiskA/Application/NAVI/',b'/DiskB/NAVI/').replace(b'/DiskA/Model.bin',b'/DiskB/Model.bin').replace(b'/DiskA2/',b'/DiskB/__maps_DiskA2/')
(SHARE/'NAVI/NaviCfg.inf').write_bytes(data)
binary=OUT/'GMarketNavTest.exe';expected=hashlib.sha256(binary.read_bytes()).hexdigest()
shutil.copyfile(binary,SHARE/'AzeraUsbStartupProbe.exe')
(SHARE/'GM-NAV-EMULATOR-ONLY.marker').write_text('Passive NAV IPC fixture. Do not deploy to the headunit.\n')
result_file=SHARE/'nav-result.txt'
if result_file.exists():result_file.rename(SHARE/f'nav-result.previous-{time.time_ns()}.txt')
sys.path.insert(0,str(ROOT/'analysis/emulator-tools'));import test_azera_boot as boot
host=HERE/'build/nav-native-host';host.mkdir(parents=True,exist_ok=True)
for name in ('cerf.exe','db.json'):shutil.copyfile(boot.HOST/name,host/name)
boot.HOST=host;boot.DEVICE=host/'devices/azera-test'
result=boot.run(tag='gmarket-nav-registration',guest_additions=True,application=False,seconds=110,
 readonly_maps=True,micom_preview=True,usb_startup_test_root=SHARE,usb_startup_positive_control=True,
 private_completion_marker=(result_file,'retained NAV registration and introduction'))
console=ROOT/'analysis/emulator-tools/azera-gmarket-nav-registration-console.txt'
text=console.read_text(errors='replace')
exceptions=[l for l in text.splitlines() if "Exception '" in l and any(x in l for x in ('AzeraUsbStartupProbe.exe','HMA2Navi.exe'))]
outcome=result_file.read_text(encoding='utf-16') if result_file.exists() else 'NO COMPLETION'
unchanged=all(hashlib.sha256((ROOT/p).read_bytes()).hexdigest()==h for p,h in originals.items())
receipt_evidence=all(token in text for token in ('GM NAV CAPTURE media receipt','Receive MM handle','Receive Acc On'))
# Flush/close the exact-byte observer's counts before the completion marker.
# UART debug text may still be buffered when the host stops on that marker.
route_evidence=outcome.endswith(' R5 E0')
passed=result.get('stoppedOnPrivateCompletion',False) and outcome.startswith('PASS') and not result['fatalReported'] and not exceptions and unchanged and receipt_evidence and route_evidence
passed=passed and hashlib.sha256(binary.read_bytes()).hexdigest()==expected and hashlib.sha256((SHARE/'AzeraUsbStartupProbe.exe').read_bytes()).hexdigest()==expected
passed=passed and all(hashlib.sha256((HERE/name).read_bytes()).hexdigest()==digest for name,digest in tested_sources.items())
report={'passed':passed,'outcome':outcome,'scope':'OEM NAV startup registration and three factory introduction messages with non-navigation owners absent; passive IPC fixture',
 'fullNavigationCompatibilityTested':False,'physicalHardwareTested':False,'rawHardwareForwardingEnabled':False,
 'probeSHA256':expected,'legacySHA256':tested_sources['runtime/legacy.c'],
 'navOwnerSHA256':tested_sources['runtime/nav-owner.c'],
 'navOwnerHeaderSHA256':tested_sources['runtime/nav-owner.h'],
 'navRouteSHA256':tested_sources['runtime/nav-route.c'],'navRouteHeaderSHA256':tested_sources['runtime/nav-route.h'],
 'syntheticRouteRecipientReceiptEvidence':route_evidence,
 'originalsUnchanged':unchanged,'originalSHA256':originals,'privateExceptions':exceptions,'boot':result}
report['recipientReceiptEvidence']=receipt_evidence
shutil.copyfile(console,OUT/'nav-native-console.txt');(OUT/'nav-native-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','outcome','scope','physicalHardwareTested')},indent=2))
if not passed:raise SystemExit(1)
