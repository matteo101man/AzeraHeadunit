"""Original-ROM MIM driver integration with an explicitly synthetic MCU peer."""
from pathlib import Path
import hashlib,json,shutil,sys,time
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
OUT=HERE.parent/'GMarket-replacement-v1-candidate'
report_file=OUT/'mim-native-validation.json';console_file=OUT/'mim-native-console.txt'
archive=OUT/'mim-native-runs'/str(time.time_ns());archive.mkdir(parents=True,exist_ok=True)
for p in (report_file,console_file):
 if p.exists():shutil.copyfile(p,archive/p.name)
SHARE=ROOT/'analysis/prototypes/usb-startup/gmarket-mim-test/share';SHARE.mkdir(parents=True,exist_ok=True)
binary=OUT/'GMarketMimTest.exe';expected=hashlib.sha256(binary.read_bytes()).hexdigest()
shutil.copyfile(binary,SHARE/'AzeraUsbStartupProbe.exe')
(SHARE/'GM-MIM-EMULATOR-ONLY.marker').write_text('Synthetic MCU fixture. Do not deploy to the headunit.\n')
result_file=SHARE/'mim-result.txt'
if result_file.exists():result_file.rename(SHARE/f'mim-result.previous-{time.time_ns()}.txt')
sys.path.insert(0,str(ROOT/'analysis/emulator-tools'));import test_azera_boot as boot
import native_host
host_evidence=native_host.prepare(boot,'mim-native-host')
result=boot.run(tag='gmarket-mim-driver',guest_additions=True,application=False,seconds=100,
 micom_preview=True,usb_startup_test_root=SHARE,usb_startup_positive_control=True,
 private_completion_marker=(result_file,'original-ROM MIM ownership receive cancel handshake'))
console=ROOT/'analysis/emulator-tools/azera-gmarket-mim-driver-console.txt'
text=console.read_text(errors='replace');exceptions=[l for l in text.splitlines() if "Exception '" in l and "'AzeraUsbStartupProbe.exe'" in l]
outcome=result_file.read_text(encoding='utf-16') if result_file.exists() else 'NO COMPLETION'
passed=result.get('stoppedOnPrivateCompletion',False) and outcome.startswith('PASS') and not result['fatalReported'] and not exceptions
passed=passed and hashlib.sha256(binary.read_bytes()).hexdigest()==expected and hashlib.sha256((SHARE/'AzeraUsbStartupProbe.exe').read_bytes()).hexdigest()==expected
report={'passed':passed,'outcome':outcome,'nativeHost':host_evidence,'scope':'Original CE ROM MIM1 exclusive open, reader cancellation/close, reopen, ALIVE/ACC handshake; original media owners absent; synthetic MCU peer',
 'physicalHardwareTested':False,'syntheticMCUPeer':True,'fullHardwareInitializationTested':False,
 'lifecycleHandoffTested':True,'productionCoreSHA256':hashlib.sha256((HERE/'runtime/core.c').read_bytes()).hexdigest(),
 'probeSHA256':expected,'productionMimSHA256':hashlib.sha256((HERE/'runtime/mim.c').read_bytes()).hexdigest(),
 'privateExceptions':exceptions,'boot':result}
shutil.copyfile(console,console_file);report_file.write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','outcome','scope','physicalHardwareTested')},indent=2))
if not passed:raise SystemExit(1)
