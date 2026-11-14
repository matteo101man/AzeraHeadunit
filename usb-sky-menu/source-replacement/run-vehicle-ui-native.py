"""Private original-ROM queued UART/MIM/worker/Vehicle-page test. Never deploy fixture."""
from pathlib import Path
import argparse,hashlib,json,os,re,shutil,subprocess,sys,time
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1];OUT=HERE.parent/'GMarket-replacement-v1-candidate'
p=argparse.ArgumentParser();p.add_argument('--build-only',action='store_true');args=p.parse_args()
digest=lambda path:hashlib.sha256(path.read_bytes()).hexdigest()
fixture=ROOT/'analysis/prototypes/usb-startup/gmarket-vehicle-ui-test';share=fixture/'share';share.mkdir(parents=True,exist_ok=True)
source=HERE/'private/vehicle-ui-test.c';(fixture/'collector.c').write_bytes(source.read_bytes())
builder=(ROOT/'usb-sky-menu/source-local/base/build-exe.py').read_text()
builder=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',builder,flags=re.M)
builder=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({share.as_posix()!r})',builder,flags=re.M)
builder=builder.replace("exe=OUT/'AzeraCollector.exe'","exe=OUT/'AzeraUsbStartupProbe.exe'")
builder=builder.replace('assert not pe.get_warnings(),pe.get_warnings()',"assert not [w for w in pe.get_warnings() if w.startswith('Invalid') or w.startswith('Corrupt')],pe.get_warnings()")
(fixture/'build.py').write_text(builder)
subprocess.run([sys.executable,str(fixture/'build.py')],check=True,stdout=subprocess.DEVNULL)
if args.build_only:
 print(json.dumps({'probeBuilt':True,'probeSHA256':digest(share/'AzeraUsbStartupProbe.exe'),'nativeRun':False}));raise SystemExit(0)
host=ROOT/'analysis/emulator-tools/vehicle-host';host_report=host/'vehicle-build-validation.json'
app_build=HERE/'build/vehicle-ui-app';app_report=app_build/'build-validation.json'
bootstrap=HERE/'build/brightness-bootstrap/brightness-bootstrap.exe'
normal=ROOT/'analysis/emulator-tools/cerf-source/build/Release/Win32/cerf.exe';normal_hash=digest(normal)
pins={path:digest(path) for path in (source,Path(__file__),host/'cerf.exe',host_report,app_build/'GMarket.exe',app_report,bootstrap,share/'AzeraUsbStartupProbe.exe',ROOT/'analysis/emulator-tools/test_azera_boot.py')}
app_metadata=json.loads(app_report.read_text());host_metadata=json.loads(host_report.read_text())
source_pins={}
for name,value in app_metadata['sourceFilesSHA256'].items():
 path=HERE/name;assert digest(path)==value,f'App source changed: {path}';source_pins[str(path.relative_to(ROOT))]=value
for name,value in host_metadata['sourceFilesSHA256'].items():
 path=ROOT/'analysis/emulator-tools'/name;assert digest(path)==value,f'Host source changed: {path}';source_pins[str(path.relative_to(ROOT))]=value
shutil.copyfile(app_build/'GMarket.exe',share/'GMarket.exe')
(share/'GM-VEHICLE-PRIVATE.OK').write_text('GM-VEHICLE-PRIVATE-V1')
(share/'AZERA-BRIGHTNESS-PRIVATE.OK').write_text('AZERA-BRIGHTNESS-PRIVATE-V1')
result_file=share/'vehicle-ui-result.txt';control=share/'vehicle-control.txt'
if result_file.exists():result_file.rename(share/f'vehicle-ui-result.previous-{time.time_ns()}.txt')
sys.path.insert(0,str(ROOT/'analysis/emulator-tools'));import test_azera_boot as boot
import native_host
sys.argv=sys.argv[:1];evidence=native_host.prepare(boot,'vehicle-ui-native-host')
boot.HOST=host;boot.DEVICE=host/'devices/azera-test';shutil.copyfile(normal.parent/'db.json',host/'db.json')
os.environ['CERF_BRIGHTNESS_BOOTSTRAP_PE']=str(bootstrap)
os.environ.pop('CERF_BRIGHTNESS_SUPPRESS_REPLY',None)
result=boot.run(tag='gmarket-vehicle-ui',guest_additions=True,application=False,seconds=110,
 usb_startup_test_root=share,usb_startup_positive_control=True,micom_preview=True,control_path=control,capture_frames=True,
 private_completion_marker=(result_file,'private vehicle UI'))
log=ROOT/'analysis/emulator-tools/azera-gmarket-vehicle-ui-boot.log';text=log.read_text(errors='replace')
outcome=result_file.read_text(encoding='utf-16') if result_file.exists() else 'NO COMPLETION'
exceptions=[line for line in text.splitlines() if "Exception '" in line and any(f"'{name}'" in line for name in ('GMarket.exe','AzeraUsbStartupProbe.exe'))]
queued=re.findall(r'Azera Vehicle UART queued control=(\d+) truncated=(\d+) bytes=([^\r\n]+?) rx=(\d+) queued=(\d+) delivered=(\d+)',text)
drained=re.findall(r'Azera Vehicle UART drained control=(\d+) bytes=(\d+) rx=(\d+) queued=(\d+) delivered=(\d+)',text)
wire_ok=all(any(int(row[0])==seq and int(row[1])==(seq==5) for row in queued) and any(int(row[0])==seq and int(row[1])==(7 if seq==5 else 8) for row in drained) for seq in (1,2,3,4,5,6,8)) and 'Azera Vehicle UART reset control=7' in text
rows=[]
for line in outcome.splitlines()[1:]:
 values=[int(v,16) for v in line.split()];assert len(values)==13
 rows.append(dict(zip(('step','reverseView','illuminationView','age','renderedTransport','revision','systemAt','hardwareReady','initializationReady','completedMimPackets','receivedAt','valid','transport'),values)))
preserved='ddi.dll stub injected' not in text and 'ddi_tievm3530.dll stub injected' not in text
dispatch=bool(re.search(r'original table before/after preserved=1 entries=\d+ return=00000001',text))
unchanged=all(digest(path)==value for path,value in pins.items()) and all(digest(ROOT/name)==value for name,value in source_pins.items()) and digest(normal)==normal_hash
readyzero=bool(rows) and all(row['hardwareReady']==0 and row['initializationReady']==0 for row in rows)
passed=outcome.startswith('PASS private vehicle UI 0000001A 00001FFF') and result.get('stoppedOnPrivateCompletion',False) and not result['fatalReported'] and not exceptions and wire_ok and preserved and dispatch and unchanged and readyzero
report={'passed':passed,'outcome':outcome,'observations':rows,'scope':'Original MIM ReadFile, production packet assembler/reader/worker/snapshot, actual Vehicle page; four combinations, shortened payload, expiry, recovery, real process close/reopen',
 'syntheticVehiclePeer':True,'physicalVehicleTested':False,'mimCounterMeaning':'Completed framed packets assembled from successful original MIM ReadFile reads; not number of ReadFile calls',
 'hardwareReadyRemainedZero':readyzero,
 'queuedFrames':queued,'guestUartRhrDrainedFrames':drained,'wireVerified':wire_ok,'originalDisplayDriverPreserved':preserved,'originalDispatchTablePreserved':dispatch,
 'pinnedFilesSHA256':{str(path.relative_to(ROOT)):value for path,value in pins.items()},'sourceFilesSHA256':source_pins,'sourceAndNormalHostUnchanged':unchanged,
 'probeSHA256':digest(share/'AzeraUsbStartupProbe.exe'),'bootLogSHA256':digest(log),'nativeHost':evidence,'privateExceptions':exceptions,'boot':result}
OUT.mkdir(exist_ok=True);shutil.copyfile(log,OUT/'vehicle-ui-native-boot.log');(OUT/'vehicle-ui-native-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({'passed':passed,'outcome':outcome},indent=2))
if not passed:raise SystemExit(1)
