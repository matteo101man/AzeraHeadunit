"""Original-ROM production pcm worker integration with a synthetic sound-use grant."""
from pathlib import Path
import hashlib,json,shutil,sys,time
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
producer=hashlib.sha256(Path(__file__).read_bytes()).hexdigest()
OUT=HERE.parent/'GMarket-replacement-v1-candidate'
report_file=OUT/'pcm-native-validation.json';console_file=OUT/'pcm-native-console.txt'
archive=OUT/'pcm-native-runs'/str(time.time_ns());archive.mkdir(parents=True,exist_ok=True)
for p in (report_file,console_file):
 if p.exists():shutil.copyfile(p,archive/p.name)
SHARE=ROOT/'analysis/prototypes/usb-startup/gmarket-pcm-test/share';SHARE.mkdir(parents=True,exist_ok=True)
binary=OUT/'GMarketPcmTest.exe';expected=hashlib.sha256(binary.read_bytes()).hexdigest()
build=json.loads((OUT/'pcm-test-build-validation.json').read_text());assert build['sha256']==expected
source_hashes=build['sourceFilesSHA256']
assert all(hashlib.sha256((HERE/name).read_bytes()).hexdigest()==digest for name,digest in source_hashes.items())
shutil.copyfile(binary,SHARE/'AzeraUsbStartupProbe.exe')
(SHARE/'GM-PCM-EMULATOR-ONLY.marker').write_text('Synthetic sound-use grant fixture. Do not deploy to the headunit.\n')
result_file=SHARE/'pcm-result.txt'
if result_file.exists():result_file.rename(SHARE/f'pcm-result.previous-{time.time_ns()}.txt')
sys.path.insert(0,str(ROOT/'analysis/emulator-tools'));import test_azera_boot as boot
host=HERE/'build/pcm-native-host';host.mkdir(parents=True,exist_ok=True)
for name in ('cerf.exe','db.json'):shutil.copyfile(boot.HOST/name,host/name)
boot.HOST=host;boot.DEVICE=host/'devices/azera-test'
result=boot.run(tag='gmarket-pcm-worker',guest_additions=True,application=False,seconds=100,
 micom_preview=False,usb_startup_test_root=SHARE,usb_startup_positive_control=True,
 private_completion_marker=(result_file,'pcm native wave'),extra_logs=('PERIPH',))
console=ROOT/'analysis/emulator-tools/azera-gmarket-pcm-worker-console.txt'
text=console.read_text(errors='replace');exceptions=[l for l in text.splitlines() if "Exception '" in l and "'AzeraUsbStartupProbe.exe'" in l]
outcome=result_file.read_text(encoding='utf-16') if result_file.exists() else 'NO COMPLETION'
completion=bool(__import__('re').search(r' D[2-9][0-9]* R3 C24 T43 S0 E0 F0,0,0,0,0,0,0,0 B0,0,0,0,0,0,0,0 N0,0,0,0,0,0,0,0 K0 A0 P0,0,0 M0 Q0 Z0,0,0 H0$',outcome))
passed=result.get('stoppedOnPrivateCompletion',False) and outcome.startswith('PASS') and completion and not result['fatalReported'] and not exceptions
passed=passed and hashlib.sha256(Path(__file__).read_bytes()).hexdigest()==producer
passed=passed and hashlib.sha256(binary.read_bytes()).hexdigest()==expected and hashlib.sha256((SHARE/'AzeraUsbStartupProbe.exe').read_bytes()).hexdigest()==expected
passed=passed and all(hashlib.sha256((HERE/name).read_bytes()).hexdigest()==digest for name,digest in source_hashes.items())
report={'passed':passed,'outcome':outcome,'scope':'Original CE ROM private PCM worker using actual wave APIs and driver completions with synthetic TTS grant; three open/close rounds, copied buffers, revoke refusal and in-flight reset/cleanup; no physical audio or SpeechPAK initialization proof',
 'physicalHardwareTested':False,'syntheticSoundUseGrant':True,'nativeWaveDriverTested':passed,'fullArbitrationTested':False,'pcmInputBufferBytes':8320,'partialTailDrainingVerified':False,
 'sourceFilesSHA256':source_hashes,'producerSHA256':producer,
 'driverCompletionEvidence':completion,
 'nativeOpenAndSubmissionEvidence':bool(__import__('re').search(r' D2 R0 C[0-8] T11 S7 ',outcome)),
 'nativeTimeoutCleanupEvidence':bool(__import__('re').search(r' S7 E0 F0,0,0,0,0,0,0,0 B0,0,0,0,0,0,0,0 N0,0,0,0,0,0,0,0 K0 A1460 P[0-9]+,[0-9]+,[0-9]+ M[0-9]+ Q[0-8] Z[0-9]+,[0-9]+,[0-9]+ H[0-9]+$',outcome)),
 'postTimeoutDiagnosticOnly':True,'postTimeoutObservationLimitMs':20000,
 'probeSHA256':expected,'privateExceptions':exceptions,'boot':result}
shutil.copyfile(console,console_file);report_file.write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','outcome','scope','physicalHardwareTested')},indent=2))
if not passed:raise SystemExit(1)
