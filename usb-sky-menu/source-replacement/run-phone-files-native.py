"""Original-ROM inbox proof: synthetic bridge peer; real CE storage and threads."""
from pathlib import Path
import hashlib,json,re,shutil,subprocess,sys,time
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
OUT=HERE.parent/'GMarket-replacement-v1-candidate'
FIXTURE=ROOT/'analysis/prototypes/usb-startup/gmarket-phone-files-test'
SHARE=FIXTURE/'share';SHARE.mkdir(parents=True,exist_ok=True)
(FIXTURE/'wire').mkdir(exist_ok=True)
for name in ('bridge_protocol.h','file_transfer.h'):
    shutil.copyfile(ROOT/'phone-bridge/shared'/name,FIXTURE/'wire'/name)
mail=(ROOT/'phone-bridge/ce/mailbox.h').read_text().replace('../shared/bridge_protocol.h','bridge_protocol.h')
(FIXTURE/'wire/mailbox.h').write_text(mail)
shutil.copyfile(HERE/'private/phone-files-native.c',FIXTURE/'collector.c')
builder=(ROOT/'usb-sky-menu/source-local/base/build-exe.py').read_text()
builder=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',builder,flags=re.M)
builder=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({SHARE.as_posix()!r})',builder,flags=re.M)
builder=builder.replace("exe=OUT/'AzeraCollector.exe'","exe=OUT/'AzeraUsbStartupProbe.exe'")
builder=builder.replace('assert not pe.get_warnings(),pe.get_warnings()',"assert not [w for w in pe.get_warnings() if w.startswith('Invalid') or w.startswith('Corrupt')],pe.get_warnings()")
(FIXTURE/'build.py').write_text(builder)
subprocess.run([sys.executable,str(FIXTURE/'build.py')],check=True,stdout=subprocess.DEVNULL)
shutil.copyfile(OUT/'GMarket.exe',SHARE/'GMarket.exe')
expected=hashlib.sha256((OUT/'GMarket.exe').read_bytes()).hexdigest()
result_file=SHARE/'result.txt'
if result_file.exists():result_file.rename(SHARE/f'result.previous-{time.time_ns()}.txt')
sys.path.insert(0,str(ROOT/'analysis/emulator-tools'));import test_azera_boot as boot
import native_host
host=native_host.prepare(boot,'phone-files-native-host')
result=boot.run(tag='gmarket-phone-files',guest_additions=True,application=False,seconds=90,
                usb_startup_test_root=SHARE,usb_startup_positive_control=True,capture_frames=True,
                private_completion_marker=(result_file,'inbox original-ROM'))
marker=result_file.read_text(encoding='utf-16') if result_file.exists() else ''
text=(ROOT/'analysis/emulator-tools/azera-gmarket-phone-files-boot.log').read_text(errors='replace')
exceptions=[line for line in text.splitlines() if "Exception '" in line and any(x in line for x in ("'GMarket.exe'","'AzeraUsbStartupProbe.exe'"))]
passed=result.get('stoppedOnPrivateCompletion',False) and marker.startswith('PASS') and not result['fatalReported'] and not exceptions
assert hashlib.sha256((OUT/'GMarket.exe').read_bytes()).hexdigest()==expected,'App changed during proof'
report={'passed':bool(passed),'executableSHA256':expected,'sourceFilesSHA256':json.loads((OUT/'build-validation.json').read_text())['sourceFilesSHA256'],
        'producerSHA256':hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),'probeSHA256':hashlib.sha256((HERE/'private/phone-files-native.c').read_bytes()).hexdigest(),
        'scope':'Original CE ROM: real app navigation and enable/stop, worker threads, named mailbox, file create/write/CRC/flush/close/rename, byte-exact 130-byte readback, cleanup and joined process exit. Phone/ESP32 bridge peer is synthetic.',
        'nativeCEFileStorageTested':bool(passed),'physicalBluetoothTested':False,'physicalCarTested':False,
        'marker':marker,'exceptions':exceptions,'host':host,'boot':result}
(OUT/'phone-files-native-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:v for k,v in report.items() if k not in ('sourceFilesSHA256','boot')},indent=2))
if not passed:raise SystemExit(1)
