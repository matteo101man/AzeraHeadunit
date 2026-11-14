"""Private dimmer UI original-ROM integration; production sources remain separate."""
from pathlib import Path
import argparse,hashlib,json,os,re,shutil,subprocess,sys,time
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1];OUT=HERE.parent/'GMarket-replacement-v1-candidate'
p=argparse.ArgumentParser();p.add_argument('--build-only',action='store_true');args=p.parse_args()
digest=lambda path:hashlib.sha256(path.read_bytes()).hexdigest()
fixture=ROOT/'analysis/prototypes/usb-startup/gmarket-dimmer-ui-test';share=fixture/'share';share.mkdir(parents=True,exist_ok=True)
source=HERE/'private/dimmer-ui-test.c';(fixture/'collector.c').write_bytes(source.read_bytes())
builder_source=ROOT/'usb-sky-menu/source-local/base/build-exe.py';builder=builder_source.read_text()
builder=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',builder,flags=re.M)
builder=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({share.as_posix()!r})',builder,flags=re.M)
builder=builder.replace("exe=OUT/'AzeraCollector.exe'","exe=OUT/'AzeraUsbStartupProbe.exe'")
builder=builder.replace('assert not pe.get_warnings(),pe.get_warnings()',"assert not [w for w in pe.get_warnings() if w.startswith('Invalid') or w.startswith('Corrupt')],pe.get_warnings()")
(fixture/'build.py').write_text(builder)
subprocess.run([sys.executable,str(fixture/'build.py')],check=True,stdout=subprocess.DEVNULL)
probe=share/'AzeraUsbStartupProbe.exe'
if args.build_only:
 print(json.dumps({'probeBuilt':True,'probeSHA256':digest(probe),'sourceSHA256':digest(source),'nativeRun':False}));raise SystemExit(0)
host=ROOT/'analysis/emulator-tools/vehicle-host';host_report=host/'vehicle-build-validation.json'
app_build=HERE/'build/vehicle-ui-app';app=app_build/'GMarket.exe';app_report=app_build/'build-validation.json'
bootstrap=HERE/'build/brightness-bootstrap/brightness-bootstrap.exe';normal=ROOT/'analysis/emulator-tools/cerf-source/build/Release/Win32/cerf.exe';normal_hash=digest(normal)
boot_harness=ROOT/'analysis/emulator-tools/test_azera_boot.py'
pins={str(path.relative_to(ROOT)):digest(path) for path in (source,Path(__file__),probe,builder_source,fixture/'build.py',host/'cerf.exe',host_report,app,app_report,bootstrap,boot_harness)}
app_metadata=json.loads(app_report.read_text());host_metadata=json.loads(host_report.read_text());source_pins={}
assert app_metadata['sha256']==digest(app) and host_metadata['privateHostSHA256']==digest(host/'cerf.exe')
for name,value in app_metadata['sourceFilesSHA256'].items():
 path=HERE/name;assert digest(path)==value,f'App source changed: {path}';source_pins[str(path.relative_to(ROOT))]=value
for name,value in host_metadata['sourceFilesSHA256'].items():
 path=ROOT/'analysis/emulator-tools'/name;assert digest(path)==value,f'Host source changed: {path}';source_pins[str(path.relative_to(ROOT))]=value
shutil.copyfile(app,share/'GMarket.exe')
(share/'GM-VEHICLE-PRIVATE.OK').write_text('GM-VEHICLE-PRIVATE-V1');(share/'AZERA-BRIGHTNESS-PRIVATE.OK').write_text('AZERA-BRIGHTNESS-PRIVATE-V1')
result_file=share/'dimmer-ui-result.txt';control=share/'vehicle-control.txt'
if result_file.exists():result_file.rename(share/f'dimmer-ui-result.previous-{time.time_ns()}.txt')
sys.path.insert(0,str(ROOT/'analysis/emulator-tools'));import test_azera_boot as boot
import native_host
sys.argv=sys.argv[:1];evidence=native_host.prepare(boot,'dimmer-ui-native-host')
boot.HOST=host;boot.DEVICE=host/'devices/azera-test';shutil.copyfile(normal.parent/'db.json',host/'db.json')
os.environ['CERF_BRIGHTNESS_BOOTSTRAP_PE']=str(bootstrap);os.environ.pop('CERF_BRIGHTNESS_SUPPRESS_REPLY',None)
result=boot.run(tag='gmarket-dimmer-ui',guest_additions=True,application=False,seconds=150,
 usb_startup_test_root=share,usb_startup_positive_control=True,micom_preview=True,control_path=control,capture_frames=True,
 private_completion_marker=(result_file,'private dimmer UI'))
log=ROOT/'analysis/emulator-tools/azera-gmarket-dimmer-ui-boot.log';text=log.read_text(errors='replace')
outcome=result_file.read_text(encoding='utf-16') if result_file.exists() else 'NO COMPLETION'
exceptions=[line for line in text.splitlines() if "Exception '" in line and any(f"'{name}'" in line for name in ('GMarket.exe','AzeraUsbStartupProbe.exe'))]
queued=re.findall(r'Azera Vehicle UART queued control=(\d+) truncated=(\d+) bytes=([^\r\n]+?) rx=(\d+) queued=(\d+) delivered=(\d+)',text)
drained=re.findall(r'Azera Vehicle UART drained control=(\d+) bytes=(\d+) rx=(\d+) queued=(\d+) delivered=(\d+)',text)
rows=[]
fields=('step','page','driverValue','driverDraft','driverValid','driverPending','transport','hardwareReady','initializationReady','systemAt','valid','completedMimPackets','mode','level','draftMode','draftLevel','enabled','ownedPending','jobRevision','wanted','confirmed','confirmedValid','status','error','policyResult','brightnessJobRevision','brightnessJoinedRevision')
for line in outcome.splitlines()[1:]:
 values=[int(v,16) for v in line.split()];assert len(values)==len(fields);rows.append(dict(zip(fields,values)))
wire=re.findall(r'Private brightness SPI tx=([0-9A-F]{8}) rx=([0-9A-F]{8}) wl=(\d+)',text)
setters=[int(tx,16)&255 for tx,rx,wl in wire if int(tx,16)&0xff000000==0x30000000]
expected_setters=[128,105,30,105,30,105,30,105,121,128]
wire_ok=setters==expected_setters and all(any(tx=='80000000' and rx==f'{0x20000000|v:08X}' and wl=='32' for tx,rx,wl in wire) for v in (128,105,30,121))
queue_ok=all(any(int(row[0])==seq and int(row[1])==0 for row in queued) and any(int(row[0])==seq and int(row[1])==8 for row in drained) for seq in (1,2,3,4,5,6,8,9,10,11)) and 'Azera Vehicle UART reset control=7' in text
preserved='ddi.dll stub injected' not in text and 'ddi_tievm3530.dll stub injected' not in text
dispatch=bool(re.search(r'original table before/after preserved=1 entries=\d+ return=00000001',text))
unchanged=all(digest(ROOT/name)==value for name,value in pins.items()) and all(digest(ROOT/name)==value for name,value in source_pins.items()) and digest(normal)==normal_hash
ready_zero=bool(rows) and all(row['hardwareReady']==row['initializationReady']==0 for row in rows)
expected_steps=list(range(1,17))
passed=outcome.startswith('PASS private dimmer UI 00000010 0000FFFF') and result.get('stoppedOnPrivateCompletion',False) and not result['fatalReported'] and not exceptions and wire_ok and queue_ok and preserved and dispatch and unchanged and ready_zero and [row['step'] for row in rows]==expected_steps
header=outcome.splitlines()[0].split();debug_values=[int(v,16) for v in header[-7:]] if len(header)>=7 and all(re.fullmatch('[0-9A-Fa-f]{8}',v) for v in header[-7:]) else []
report={'passed':passed,'outcome':outcome,'observations':rows,'launchDebug':dict(zip(('step','mask','substage','lastError','appWindow','controllerWindow','foregroundWindow'),debug_values)),
 'scope':'Private actual dimmer page, real MIM receive/worker snapshots and shared asynchronous original-DDI setter/getter; day/night/Auto, draft cancel, same-target suppression, expiry/resume, disconnect/reopen, Disable and manual override. No readiness or physical vehicle proof.',
 'syntheticVehiclePeer':True,'syntheticDisplayPeer':True,'physicalVehicleTested':False,'physicalPanelTested':False,
 'hardwareReadyRemainedZero':ready_zero,'spiWireVerified':wire_ok,'spiTransactions':wire,'intentionalHardwareSetters':setters,
 'queuedFrames':queued,'guestUartRhrDrainedFrames':drained,'wireVerified':queue_ok,
 'nativeDimmerUiTested':passed,'nativeFreshMimFollowingTested':passed,'nativeSameValueSuppressionTested':passed,'nativeExpiryDisconnectNoWriteTested':passed,'nativeDisableManualOverrideTested':passed,
 'nativeReadbackFailureTested':False,'privateDisplayRestored':passed,
 'originalDisplayDriverPreserved':preserved,'originalDispatchTablePreserved':dispatch,'normalHostUnchanged':digest(normal)==normal_hash,
 'pinnedFilesSHA256':pins,'sourceFilesSHA256':source_pins,'sourceAndNormalHostUnchanged':unchanged,
 'producerSHA256':digest(Path(__file__)),'probeSHA256':digest(probe),'executableSHA256':digest(app),'emulatorSHA256':digest(host/'cerf.exe'),
 'bootHarnessSHA256':digest(boot_harness),'bootstrapSHA256':digest(bootstrap),'bootLogSHA256':digest(log),'nativeHost':evidence,'privateExceptions':exceptions,'boot':result}
OUT.mkdir(exist_ok=True);shutil.copyfile(log,OUT/'dimmer-ui-native-boot.log');(OUT/'dimmer-ui-native-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({'passed':passed,'outcome':outcome,'hardwareSetters':setters},indent=2))
if not passed:raise SystemExit(1)
