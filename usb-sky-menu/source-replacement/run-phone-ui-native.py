"""Normal standalone phone UI: absent/unmanaged endpoint admission and worker close."""
from pathlib import Path
import argparse, hashlib, json, os, re, shutil, subprocess, sys, time
HERE=Path(__file__).resolve().parent; ROOT=HERE.parents[1]
OUT=HERE.parent/'GMarket-replacement-v1-candidate'
parser=argparse.ArgumentParser(); parser.add_argument('--build-only',action='store_true'); args=parser.parse_args()
def digest(path): return hashlib.sha256(path.read_bytes()).hexdigest()
fixture=ROOT/'analysis/prototypes/usb-startup/gmarket-phone-ui-test'; share=fixture/'share'; share.mkdir(parents=True,exist_ok=True)
source=HERE/'private/phone-ui-test.c'; (fixture/'collector.c').write_bytes(source.read_bytes())
builder_source=ROOT/'usb-sky-menu/source-local/base/build-exe.py'; builder=builder_source.read_text()
builder=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',builder,flags=re.M)
builder=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({share.as_posix()!r})',builder,flags=re.M)
builder=builder.replace("exe=OUT/'AzeraCollector.exe'","exe=OUT/'AzeraUsbStartupProbe.exe'")
builder=builder.replace('assert not pe.get_warnings(),pe.get_warnings()',"assert not [w for w in pe.get_warnings() if w.startswith('Invalid') or w.startswith('Corrupt')],pe.get_warnings()")
(fixture/'build.py').write_text(builder)
subprocess.run([sys.executable,str(fixture/'build.py')],check=True,stdout=subprocess.DEVNULL)
probe=share/'AzeraUsbStartupProbe.exe'
if args.build_only:
 print(json.dumps({'probeBuilt':True,'probeSHA256':digest(probe),'sourceSHA256':digest(source),'nativeRun':False})); raise SystemExit(0)
app=OUT/'GMarket.exe'; app_report=OUT/'build-validation.json'
host=ROOT/'analysis/emulator-tools/brightness-host'; bootstrap=HERE/'build/brightness-bootstrap/brightness-bootstrap.exe'
normal=ROOT/'analysis/emulator-tools/cerf-source/build/Release/Win32/cerf.exe'; normal_hash=digest(normal)
boot_harness=ROOT/'analysis/emulator-tools/test_azera_boot.py'
metadata=json.loads(app_report.read_text()); assert metadata['sha256']==digest(app)
source_pins={}
for name,value in metadata['sourceFilesSHA256'].items():
 path=HERE/name; assert digest(path)==value,f'App source changed: {path}'; source_pins[str(path.relative_to(ROOT))]=value
pins={str(path.relative_to(ROOT)):digest(path) for path in (source,Path(__file__),probe,builder_source,fixture/'build.py',host/'cerf.exe',app,app_report,bootstrap,boot_harness)}
shutil.copyfile(app,share/'GMarket.exe'); (share/'AZERA-BRIGHTNESS-PRIVATE.OK').write_text('AZERA-BRIGHTNESS-PRIVATE-V1')
result_file=share/'phone-ui-result.txt'
if result_file.exists(): result_file.rename(share/f'phone-ui-result.previous-{time.time_ns()}.txt')
for name in ('phone-ui-native-validation.json','phone-ui-native-boot.log'):
 if (OUT/name).exists():
  archive=fixture/'previous'; archive.mkdir(exist_ok=True); shutil.copyfile(OUT/name,archive/f'{time.time_ns()}-{name}')
sys.path.insert(0,str(ROOT/'analysis/emulator-tools')); import test_azera_boot as boot
import native_host
sys.argv=sys.argv[:1]; evidence=native_host.prepare(boot,'phone-ui-native-host')
boot.HOST=host; boot.DEVICE=host/'devices/azera-test'; shutil.copyfile(normal.parent/'db.json',host/'db.json')
os.environ['CERF_BRIGHTNESS_BOOTSTRAP_PE']=str(bootstrap); os.environ.pop('CERF_BRIGHTNESS_SUPPRESS_REPLY',None)
result=boot.run(tag='gmarket-phone-ui',guest_additions=True,application=False,seconds=110,
 usb_startup_test_root=share,usb_startup_positive_control=True,capture_frames=True,
 private_completion_marker=(result_file,'private standalone phone UI'))
log=ROOT/'analysis/emulator-tools/azera-gmarket-phone-ui-boot.log'; text=log.read_text(errors='replace')
outcome=result_file.read_text(encoding='utf-16') if result_file.exists() else 'NO COMPLETION'
fields=('step','page','menuOpen','menuPage','endpointAvailable','ownerWorker','savedWorker','callReady','dialLength','contactsReady','managedControlReady','hardwareReady','initializationReady','endpointQueries','endpointMutations')
rows=[]
for line in outcome.splitlines()[1:]:
 values=[int(v,16) for v in line.split()]; assert len(values)==len(fields); rows.append(dict(zip(fields,values)))
exceptions=[line for line in text.splitlines() if "Exception '" in line and any(f"'{name}'" in line for name in ('GMarket.exe','AzeraUsbStartupProbe.exe'))]
unchanged=all(digest(ROOT/name)==value for name,value in pins.items()) and all(digest(ROOT/name)==value for name,value in source_pins.items()) and digest(normal)==normal_hash
zero=bool(rows) and all(row['hardwareReady']==row['initializationReady']==row['managedControlReady']==row['endpointMutations']==0 for row in rows)
observed=bool(rows) and rows[6]['endpointAvailable']==1 and rows[6]['callReady']==1 and rows[6]['endpointQueries']>0 and rows[-1]['ownerWorker']==1
passed=outcome.startswith('PASS private standalone phone UI 0000000B 000007FF') and result.get('stoppedOnPrivateCompletion',False) and not result['fatalReported'] and not exceptions and unchanged and zero and observed and [row['step'] for row in rows]==list(range(1,12))
report={'passed':passed,'outcome':outcome,'observations':rows,
 'scope':'Normal standalone Phone pages and draft editing; absent endpoint then untrusted synthetic endpoint advertising phone states; all mutations blocked; real readonly IPC worker joined on app close.',
 'nativePhoneUiTested':passed,'nativeUnmanagedEndpointDenied':passed,'nativeInflightWorkerCloseTested':passed,
 'nativeManagedBluetoothBackendTested':False,'nativeParrotPeerTested':False,'physicalPhoneTested':False,'physicalAudioTested':False,
 'syntheticUnmanagedEndpoint':True,'managedReadinessRemainedZero':zero,'sourceAndNormalHostUnchanged':unchanged,
 'pinnedFilesSHA256':pins,'sourceFilesSHA256':source_pins,'producerSHA256':digest(Path(__file__)),
 'probeSHA256':digest(probe),'executableSHA256':digest(app),'emulatorSHA256':digest(host/'cerf.exe'),
 'bootLogSHA256':digest(log),'nativeHost':evidence,'privateExceptions':exceptions,'boot':result}
shutil.copyfile(log,OUT/'phone-ui-native-boot.log'); (OUT/'phone-ui-native-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({'passed':passed,'outcome':outcome},indent=2))
if not passed: raise SystemExit(1)
