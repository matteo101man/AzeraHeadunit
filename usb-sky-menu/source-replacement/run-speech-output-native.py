"""Original-ROM production output callback table with synthetic sound authority."""
from pathlib import Path
import hashlib,json,re,shutil,sys,time
import native_host
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
OUT=HERE.parent/'GMarket-replacement-v1-candidate'
def digest(path):return hashlib.sha256(path.read_bytes()).hexdigest()
producer=digest(Path(__file__))
report_file=OUT/'speech-output-native-validation.json';console_file=OUT/'speech-output-native-console.txt'
archive=OUT/'speech-output-native-runs'/str(time.time_ns());archive.mkdir(parents=True,exist_ok=True)
for path in (report_file,console_file):
 if path.exists():shutil.copyfile(path,archive/path.name)
binary=OUT/'GMarketSpeechOutputTest.exe';expected=digest(binary)
build=json.loads((OUT/'speech-output-test-build-validation.json').read_text())
assert build['sha256']==expected
source_hashes=build['sourceFilesSHA256']
assert all(digest(HERE/name)==value for name,value in source_hashes.items())
sys.path.insert(0,str(ROOT/'analysis/emulator-tools'));import test_azera_boot as boot
host=native_host.prepare(boot,'speech-output-native-host')
host_binary=boot.HOST/'cerf.exe';host_hash=digest(host_binary)
SHARE=ROOT/'analysis/prototypes/usb-startup/gmarket-speech-output-test/share';SHARE.mkdir(parents=True,exist_ok=True)
shutil.copyfile(binary,SHARE/'AzeraUsbStartupProbe.exe')
(SHARE/'GM-OUTPUT-EMULATOR-ONLY.marker').write_text('Synthetic sound authority; emulator only. Never deploy to a headunit.\n')
result_file=SHARE/'speech-output-result.txt'
if result_file.exists():result_file.rename(SHARE/f'speech-output-result.previous-{time.time_ns()}.txt')
result=boot.run(tag='gmarket-speech-output-worker',guest_additions=True,application=False,seconds=100,
 micom_preview=False,usb_startup_test_root=SHARE,usb_startup_positive_control=True,
 private_completion_marker=(result_file,'output native table'))
console=ROOT/'analysis/emulator-tools/azera-gmarket-speech-output-worker-console.txt'
text=console.read_text(errors='replace')
exceptions=[line for line in text.splitlines() if "Exception '" in line and "'AzeraUsbStartupProbe.exe'" in line]
outcome=result_file.read_text(encoding='utf-16') if result_file.exists() else 'NO COMPLETION'
completion=bool(re.fullmatch(r'PASS output native table T64 R3 C27 S0 E5 A5 P0 W0 L1',outcome))
stable=(digest(Path(__file__))==producer and digest(binary)==expected and digest(SHARE/'AzeraUsbStartupProbe.exe')==expected
 and digest(host_binary)==host_hash and all(digest(HERE/name)==value for name,value in source_hashes.items()))
passed=completion and stable and result['stoppedOnPrivateCompletion'] and not result['fatalReported'] and not exceptions
report={'passed':passed,'outcome':outcome,'nativeHost':host,'emulatorSHA256':host_hash,
 'scope':'Original CE ROM output callbacks: nine submissions across the eight-slot queue, copied PCM, actual completed wave buffers, drain/close and three reopen rounds; 512-sample partial tail; revocation refuses further output and cleans pending playback; synthetic grant and zero samples',
 'callbackTableNativeTested':passed,'driverCompletionEvidence':completion,'stableBytesVerified':stable,
 'partialTailDrainingVerified':completion,
 'syntheticSoundUseGrant':True,'physicalHardwareTested':False,'speechEngineInitialized':False,
 'controllerIntegrated':False,'fullArbitrationTested':False,
 'probeSHA256':expected,'producerSHA256':producer,'sourceFilesSHA256':source_hashes,
 'privateExceptions':exceptions,'boot':result}
shutil.copyfile(console,console_file);report_file.write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({key:report[key] for key in ('passed','outcome','scope','physicalHardwareTested')},indent=2))
if not passed:raise SystemExit(1)
