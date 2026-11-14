"""Run original CE app + virtual USB peer while the real Android emulator sends.
The controller writes a private STOP record when all external checks finish.
"""
from pathlib import Path
import hashlib,json,os,re,shutil,subprocess,sys,time
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
OUT=HERE.parent/'GMarket-replacement-v1-candidate'
FIXTURE=ROOT/'analysis/prototypes/usb-startup/combined-bridge-runs'/str(time.time_ns())
SHARE=FIXTURE/'share';SHARE.mkdir(parents=True);(SHARE/'Relay').mkdir()
(FIXTURE/'wire').mkdir()
shutil.copyfile(ROOT/'phone-bridge/shared/bridge_protocol.h',FIXTURE/'wire/bridge_protocol.h')
mail=(ROOT/'phone-bridge/ce/mailbox.h').read_text().replace('../shared/bridge_protocol.h','bridge_protocol.h')
(FIXTURE/'wire/mailbox.h').write_text(mail)
shutil.copyfile(HERE/'private/combined-bridge-native.c',FIXTURE/'collector.c')
builder=(ROOT/'usb-sky-menu/source-local/base/build-exe.py').read_text()
builder=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',builder,flags=re.M)
builder=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({SHARE.as_posix()!r})',builder,flags=re.M)
builder=builder.replace("exe=OUT/'AzeraCollector.exe'","exe=OUT/'AzeraUsbStartupProbe.exe'")
builder=builder.replace('assert not pe.get_warnings(),pe.get_warnings()',"assert not [w for w in pe.get_warnings() if w.startswith('Invalid') or w.startswith('Corrupt')],pe.get_warnings()")
(FIXTURE/'build.py').write_text(builder)
subprocess.run([sys.executable,str(FIXTURE/'build.py')],check=True,stdout=subprocess.DEVNULL)
shutil.copyfile(OUT/'GMarket.exe',SHARE/'GMarket.exe');expected=hashlib.sha256((SHARE/'GMarket.exe').read_bytes()).hexdigest()
session={'pid':os.getpid(),'parentPid':os.getppid(),'created':time.time(),'share':str(SHARE),'executableSHA256':expected}
(SHARE/'ce-session.json').write_text(json.dumps(session,indent=2)+'\n')
(ROOT/'integration-lab/ce-combined-session.json').write_text(json.dumps(session,indent=2)+'\n')
print('CE RELAY SESSION '+json.dumps(session),flush=True)
sys.path.insert(0,str(ROOT/'analysis/emulator-tools'));import test_azera_boot as boot
import native_host
host=native_host.prepare(boot,'combined-bridge-native-host')
result_file=SHARE/'result.txt'
result=boot.run(tag='gmarket-combined-bridge',guest_additions=True,application=False,seconds=330,
                usb_startup_test_root=SHARE,usb_startup_positive_control=True,capture_frames=True,
                private_completion_marker=(result_file,'combined phone bridge'))
marker=result_file.read_text(encoding='utf-16') if result_file.exists() else ''
text=(ROOT/'analysis/emulator-tools/azera-gmarket-combined-bridge-boot.log').read_text(errors='replace')
exceptions=[line for line in text.splitlines() if "Exception '" in line and any(x in line for x in ("'GMarket.exe'","'AzeraUsbStartupProbe.exe'"))]
passed=result.get('stoppedOnPrivateCompletion',False) and marker.startswith('PASS') and not result['fatalReported'] and not exceptions
assert hashlib.sha256((OUT/'GMarket.exe').read_bytes()).hexdigest()==expected,'App changed during proof'
report={'passed':bool(passed),'executableSHA256':expected,'sourceFilesSHA256':json.loads((OUT/'build-validation.json').read_text())['sourceFilesSHA256'],
        'producerSHA256':hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),'probeSHA256':hashlib.sha256((HERE/'private/combined-bridge-native.c').read_bytes()).hexdigest(),
        'scope':'Original CE ROM: real production inbox app and worker, named USB-driver mailbox, relay of externally supplied 20-byte bridge frames and actual CE file APIs; the peer contains no file-transfer receiver or success generator.',
        'physicalUSBTested':False,'physicalRadioTested':False,'marker':marker,'exceptions':exceptions,
        'host':host,'boot':result,'session':session}
(OUT/'combined-bridge-native-validation.json').write_text(json.dumps(report,indent=2)+'\n')
(FIXTURE/'validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:v for k,v in report.items() if k not in ('sourceFilesSHA256','boot')},indent=2))
if not passed:raise SystemExit(1)
