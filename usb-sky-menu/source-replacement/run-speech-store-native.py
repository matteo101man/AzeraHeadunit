"""Native CE speech callbacks and private record persistence on disposable RAM."""
from pathlib import Path
import hashlib,json,shutil,sys,time,re
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
OUT=HERE.parent/'GMarket-replacement-v1-candidate'
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
producer=digest(Path(__file__));report_file=OUT/'speech-store-native-validation.json';console_file=OUT/'speech-store-native-console.txt'
# Retain previous small evidence, not copies of emulator disks or toolchains.
archive=OUT/'speech-store-native-runs'/str(time.time_ns())
if report_file.exists() or console_file.exists():
 archive.mkdir(parents=True,exist_ok=True)
 for p in (report_file,console_file):
  if p.exists():shutil.copyfile(p,archive/p.name)
share=ROOT/'analysis/prototypes/usb-startup/gmarket-speech-store-test/share';share.mkdir(parents=True,exist_ok=True)
binary=OUT/'GMarketSpeechStoreTest.exe';expected=digest(binary)
build=json.loads((OUT/'speech-store-test-build-validation.json').read_text());assert build['sha256']==expected
hashes=build['sourceFilesSHA256'];assert all(digest(HERE/n)==v for n,v in hashes.items())
shutil.copyfile(binary,share/'AzeraUsbStartupProbe.exe')
(share/'GM-STORE-EMULATOR-ONLY.marker').write_text('Private original-ROM RAM storage fixture. Never deploy this test to a headunit.\n')
result_file=share/'store-result.txt'
if result_file.exists():result_file.rename(share/f'store-result.previous-{time.time_ns()}.txt')
sys.path.insert(0,str(ROOT/'analysis/emulator-tools'));import test_azera_boot as boot
# Use the already-created private host. Its historical evidence is sealed elsewhere.
host=HERE/'build/speech-library-native-host'
assert (host/'cerf.exe').is_file() and (host/'db.json').is_file(),'Restore the private emulator host before this probe'
boot.HOST=host;boot.DEVICE=host/'devices/azera-test'
result=boot.run(tag='gmarket-speech-store-worker',guest_additions=True,application=False,seconds=70,
 micom_preview=False,usb_startup_test_root=share,usb_startup_positive_control=True,
 private_completion_marker=(result_file,'speech store native'))
console=ROOT/'analysis/emulator-tools/azera-gmarket-speech-store-worker-console.txt';text=console.read_text(errors='replace')
exceptions=[l for l in text.splitlines() if "Exception '" in l and "'AzeraUsbStartupProbe.exe'" in l]
outcome=result_file.read_text(encoding='utf-16') if result_file.exists() else 'NO COMPLETION'
passed=bool(re.fullmatch(r'PASS speech store native T49 S0 E[0-9]+ K[0-9]+',outcome)) and result.get('stoppedOnPrivateCompletion',False) and not result['fatalReported'] and not exceptions
stable=digest(Path(__file__))==producer and digest(binary)==expected and digest(share/'AzeraUsbStartupProbe.exe')==expected and all(digest(HERE/n)==v for n,v in hashes.items())
passed=passed and stable
report={'passed':passed,'outcome':outcome,'caseCount':49 if passed else None,
 'scope':'Actual original CE file IO, enumeration, allocations and maintained service callbacks. Profile append/reset, DSM persistence, fragmented cache commit/borrow/release, fresh owner re-read, incomplete staging skip, generation selection, corrupt latest refusal, oversized reservation and unknown namespace file refusal. Disposable RAM storage only. No power-loss durability, compaction, controller integration, real SDK callback execution or physical readiness proof.',
 'physicalHardwareTested':False,'controllerIntegrated':False,'speechEngineInitialized':False,'powerLossDurabilityTested':False,
 'sourceFilesSHA256':hashes,'producerSHA256':producer,'probeSHA256':expected,'stableBytesVerified':stable,'privateExceptions':exceptions,'boot':result}
shutil.copyfile(console,console_file);report_file.write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','outcome','scope')},indent=2))
if not passed:raise SystemExit(1)
