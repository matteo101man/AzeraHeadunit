"""Original-ROM production display worker integration with a synthetic MCU peer."""
from pathlib import Path
import hashlib,json,shutil,sys,time
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
OUT=HERE.parent/'GMarket-replacement-v1-candidate'
report_file=OUT/'display-native-validation.json';console_file=OUT/'display-native-console.txt'
archive=OUT/'display-native-runs'/str(time.time_ns());archive.mkdir(parents=True,exist_ok=True)
for p in (report_file,console_file):
 if p.exists():shutil.copyfile(p,archive/p.name)
SHARE=ROOT/'analysis/prototypes/usb-startup/gmarket-display-test/share';SHARE.mkdir(parents=True,exist_ok=True)
binary=OUT/'GMarketDisplayTest.exe';expected=hashlib.sha256(binary.read_bytes()).hexdigest()
build=json.loads((OUT/'display-test-build-validation.json').read_text());assert build['sha256']==expected
source_hashes=build['sourceFilesSHA256']
assert all(hashlib.sha256((HERE/name).read_bytes()).hexdigest()==digest for name,digest in source_hashes.items())
shutil.copyfile(binary,SHARE/'AzeraUsbStartupProbe.exe')
(SHARE/'GM-DISPLAY-EMULATOR-ONLY.marker').write_text('Synthetic MCU fixture. Do not deploy to the headunit.\n')
result_file=SHARE/'display-result.txt'
if result_file.exists():result_file.rename(SHARE/f'display-result.previous-{time.time_ns()}.txt')
sys.path.insert(0,str(ROOT/'analysis/emulator-tools'));import test_azera_boot as boot
host=HERE/'build/display-native-host';host.mkdir(parents=True,exist_ok=True)
for name in ('cerf.exe','db.json'):shutil.copyfile(boot.HOST/name,host/name)
boot.HOST=host;boot.DEVICE=host/'devices/azera-test'
result=boot.run(tag='gmarket-display-worker',guest_additions=True,application=False,seconds=100,
 micom_preview=False,usb_startup_test_root=SHARE,usb_startup_positive_control=True,
 private_completion_marker=(result_file,'display synthetic recipients'))
console=ROOT/'analysis/emulator-tools/azera-gmarket-display-worker-console.txt'
text=console.read_text(errors='replace');exceptions=[l for l in text.splitlines() if "Exception '" in l and "'AzeraUsbStartupProbe.exe'" in l]
outcome=result_file.read_text(encoding='utf-16') if result_file.exists() else 'NO COMPLETION'
passed=result.get('stoppedOnPrivateCompletion',False) and outcome.startswith('PASS') and outcome.endswith(' T98 R386 E0') and not result['fatalReported'] and not exceptions
passed=passed and hashlib.sha256(binary.read_bytes()).hexdigest()==expected and hashlib.sha256((SHARE/'AzeraUsbStartupProbe.exe').read_bytes()).hexdigest()==expected
passed=passed and all(hashlib.sha256((HERE/name).read_bytes()).hexdigest()==digest for name,digest in source_hashes.items())
report={'passed':passed,'outcome':outcome,'scope':'Original CE ROM display transaction scheduling and exact-byte delivery to four synthetic component windows; no physical display, foreground or sound-authority proof',
 'physicalHardwareTested':False,'syntheticRecipients':True,'fullArbitrationTested':False,
 'sourceFilesSHA256':source_hashes,'displaySHA256':hashlib.sha256((HERE/'runtime/display.c').read_bytes()).hexdigest(),'displayHeaderSHA256':hashlib.sha256((HERE/'runtime/display.h').read_bytes()).hexdigest(),'ownershipGuardSHA256':hashlib.sha256((HERE/'runtime/owners.c').read_bytes()).hexdigest(),
 'exactByteRecipientReceiptEvidence':outcome.endswith(' T98 R386 E0'),
 'probeSHA256':expected,
 'privateExceptions':exceptions,'boot':result}
shutil.copyfile(console,console_file);report_file.write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','outcome','scope','physicalHardwareTested')},indent=2))
if not passed:raise SystemExit(1)
