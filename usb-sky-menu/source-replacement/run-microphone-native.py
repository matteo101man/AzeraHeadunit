"""Original-ROM nonzero input through actual wave capture and production DSP."""
from pathlib import Path
import hashlib,json,shutil,struct,sys,time
import native_host
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1];TOOLS=ROOT/'analysis/emulator-tools'
sys.path.insert(0,str(TOOLS))
import test_azera_boot as boot
digest=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
producer=digest(Path(__file__));BUILD=HERE/'build/microphone-native';binary=BUILD/'GMarket.exe'
build=json.loads((BUILD/'build-validation.json').read_text());expected=digest(binary)
assert expected==build['sha256']
sources=build['sourceFilesSHA256'];assert all(digest(HERE/name)==value for name,value in sources.items())
host_build=TOOLS/'microphone-host/build-validation.json';host_report=json.loads(host_build.read_text())
assert host_report['passed']
assert all(digest(TOOLS/name)==value for name,value in host_report['sourceFilesSHA256'].items())
host_evidence=native_host.prepare(boot,'microphone-native-host')
boot.HOST=TOOLS/'microphone-host';boot.DEVICE=boot.HOST/'devices/azera-test'
assert digest(boot.HOST/'cerf.exe')==host_report['privateHostSHA256']
host_evidence.update(host=str(boot.HOST),reusedExistingHost=False,isolatedNonzeroADC=True)
pins={str(host_build):digest(host_build),str(boot.HOST/'cerf.exe'):digest(boot.HOST/'cerf.exe'),str(TOOLS/'test_azera_boot.py'):digest(TOOLS/'test_azera_boot.py'),str(HERE/'native_host.py'):digest(HERE/'native_host.py')}
normal=HERE.parent/'GMarket-replacement-v1-candidate/GMarket.exe';pins[str(normal)]=digest(normal)
tag='gmarket-microphone-'+str(time.time_ns())
share=ROOT/'analysis/prototypes/usb-startup'/tag/'share';share.mkdir(parents=True)
shutil.copyfile(binary,share/'AzeraUsbStartupProbe.exe')
(share/'GM-MICROPHONE-EMULATOR-ONLY.marker').write_text('Synthetic microphone permission. Emulator only. Never install on car.\n')
result=boot.run(tag=tag,guest_additions=True,application=False,seconds=100,
 usb_startup_test_root=share,usb_startup_positive_control=True,
 private_completion_marker=(share/'microphone-complete.txt','microphone probe complete'),
 extra_logs=('PERIPH',),microphone_fixture=True)
values=struct.unpack('<20I',(share/'microphone-result.bin').read_bytes()) if (share/'microphone-result.bin').is_file() else ()
console=TOOLS/f'azera-{tag}-boot.log';text=console.read_text(errors='replace')
exceptions=[line for line in text.splitlines() if "Exception '" in line and "'AzeraUsbStartupProbe.exe'" in line]
stable=digest(Path(__file__))==producer and digest(binary)==expected and digest(share/'AzeraUsbStartupProbe.exe')==expected
stable=stable and all(digest(Path(name))==value for name,value in pins.items()) and all(digest(HERE/name)==value for name,value in sources.items())
stable=stable and all(digest(TOOLS/name)==value for name,value in host_report['sourceFilesSHA256'].items())
delivery='SYNTHETIC square ADC 8192 input enabled;' in text and 'delivered square ADC 8192 half' in text
passed=bool(len(values)==20 and values[:6]==(0x4d475a41,1,1,0,0,24) and values[6]>0 and values[7]>0 and values[8]>0 and values[9]>values[8] and values[10]>values[9] and values[12]>=24 and values[13:19]==(3,1,0,1,1,1) and values[19]==0 and stable and delivery and result.get('stoppedOnPrivateCompletion') and not result['fatalReported'] and not exceptions)
report={'passed':passed,'values':values,'nativeHost':host_evidence,'boot':result,'producerSHA256':producer,'probeSHA256':expected,'sourceFilesSHA256':sources,'pinnedFilesSHA256':pins,'stableBytesVerified':stable,'syntheticADCTraceEvidence':delivery,'privateExceptions':exceptions,
 'scope':'Isolated synthetic square ADC through original CE saf7730wav.dll and fixed-buffer owner into actual production gain/meter. Eight nonzero frames at each of 0.25x,1x,4x; three capture lifecycles; local capture-callback timestamps, freshness/stop rejection. No PCM stored.',
 'samplesStored':False,'physicalHardwareTested':False,'phoneStreamingValidated':False,'settingsIntegrated':False}
(BUILD/'native-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','values','stableBytesVerified','scope')},indent=2))
if not passed:raise SystemExit(1)
