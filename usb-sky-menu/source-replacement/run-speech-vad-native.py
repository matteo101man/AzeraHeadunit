"""Native VAD table and private tag storage on disposable original-ROM CE RAM."""
from pathlib import Path
import hashlib,json,re,shutil,sys,time
import native_host
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
OUT=HERE.parent/'GMarket-replacement-v1-candidate'
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
producer=digest(Path(__file__))
report_file=OUT/'speech-vad-native-validation.json';console_file=OUT/'speech-vad-native-console.txt'
archive=OUT/'speech-vad-native-runs'/str(time.time_ns())
if report_file.exists() or console_file.exists():
 archive.mkdir(parents=True,exist_ok=True)
 for p in (report_file,console_file):
  if p.exists():shutil.copyfile(p,archive/p.name)
binary=OUT/'GMarketSpeechVadTest.exe';expected=digest(binary)
build=json.loads((OUT/'speech-vad-test-build-validation.json').read_text());assert build['sha256']==expected
hashes=build['sourceFilesSHA256'];assert all(digest(HERE/n)==v for n,v in hashes.items())
sys.path.insert(0,str(ROOT/'analysis/emulator-tools'));import test_azera_boot as boot
host=native_host.prepare(boot,'speech-vad-native-host');host_binary=boot.HOST/'cerf.exe';host_hash=digest(host_binary)
share=ROOT/'analysis/prototypes/usb-startup/gmarket-speech-vad-test/share';share.mkdir(parents=True,exist_ok=True)
shutil.copyfile(binary,share/'AzeraUsbStartupProbe.exe')
(share/'GM-VAD-EMULATOR-ONLY.marker').write_text('Private original-ROM disposable RAM VAD storage fixture. Never deploy to a headunit.\n')
result_file=share/'vad-result.txt'
if result_file.exists():result_file.rename(share/f'vad-result.previous-{time.time_ns()}.txt')
result=boot.run(tag='gmarket-speech-vad-worker',guest_additions=True,application=False,seconds=70,
 micom_preview=False,usb_startup_test_root=share,usb_startup_positive_control=True,
 private_completion_marker=(result_file,'VAD native store'))
console=ROOT/'analysis/emulator-tools/azera-gmarket-speech-vad-worker-console.txt';text=console.read_text(errors='replace')
exceptions=[l for l in text.splitlines() if "Exception '" in l and "'AzeraUsbStartupProbe.exe'" in l]
outcome=result_file.read_text(encoding='utf-16') if result_file.exists() else 'NO COMPLETION'
completion=bool(re.fullmatch(r'PASS VAD native store T41 S0 E[0-9]+ K[0-9]+',outcome))
stable=(digest(Path(__file__))==producer and digest(binary)==expected and digest(share/'AzeraUsbStartupProbe.exe')==expected
 and digest(host_binary)==host_hash and all(digest(HERE/n)==v for n,v in hashes.items()))
passed=completion and stable and result['stoppedOnPrivateCompletion'] and not result['fatalReported'] and not exceptions
report={'passed':passed,'outcome':outcome,'caseCount':41 if passed else None,'nativeHost':host,'emulatorSHA256':host_hash,
 'scope':'Actual original CE allocation and file IO through maintained VAD table/private tag provider: append/reset/revision adoption, borrowed-buffer lifetime, normalized number copy/session denial, revocation, fresh owner tag reload, interrupted stage skip and corrupt latest refusal. Disposable RAM only; no real SDK invocation, controller dialing, power-loss durability or physical readiness.',
 'callbackTableNativeTested':passed,'tagPersistenceEvidence':completion,'numberDeliveryEvidence':completion,
 'physicalHardwareTested':False,'controllerIntegrated':False,'speechEngineInitialized':False,'powerLossDurabilityTested':False,
 'sourceFilesSHA256':hashes,'producerSHA256':producer,'probeSHA256':expected,'stableBytesVerified':stable,'privateExceptions':exceptions,'boot':result}
shutil.copyfile(console,console_file);report_file.write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','outcome','scope')},indent=2))
if not passed:raise SystemExit(1)
