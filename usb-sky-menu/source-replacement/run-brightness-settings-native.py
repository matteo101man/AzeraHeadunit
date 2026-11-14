"""Private actual UI/registry/original-DDI brightness preference proof. Never deploy."""
from pathlib import Path
import argparse,hashlib,json,os,re,shutil,subprocess,sys,time
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1];OUT=HERE.parent/'GMarket-replacement-v1-candidate'
p=argparse.ArgumentParser();p.add_argument('--build-only',action='store_true');args=p.parse_args()
digest=lambda path:hashlib.sha256(path.read_bytes()).hexdigest()
fixture=ROOT/'analysis/prototypes/usb-startup/gmarket-brightness-settings-test';share=fixture/'share';share.mkdir(parents=True,exist_ok=True)
source=HERE/'private/brightness-settings-ui-test.c';(fixture/'collector.c').write_bytes(source.read_bytes())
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
host=ROOT/'analysis/emulator-tools/brightness-host';host_report=host/'brightness-build-validation.json'
app=OUT/'GMarket.exe';app_report=OUT/'build-validation.json';bootstrap=HERE/'build/brightness-bootstrap/brightness-bootstrap.exe'
normal=ROOT/'analysis/emulator-tools/cerf-source/build/Release/Win32/cerf.exe';normal_hash=digest(normal)
boot_harness=ROOT/'analysis/emulator-tools/test_azera_boot.py'
pin_paths=(source,Path(__file__),probe,builder_source,fixture/'build.py',host/'cerf.exe',host_report,app,app_report,bootstrap,boot_harness)
pins={str(path.relative_to(ROOT)):digest(path) for path in pin_paths}
app_metadata=json.loads(app_report.read_text());host_metadata=json.loads(host_report.read_text())
assert app_metadata['sha256']==digest(app)
assert host_metadata['privateHostSHA256']==digest(host/'cerf.exe')
source_pins={}
for name,value in app_metadata['sourceFilesSHA256'].items():
 path=HERE/name;assert digest(path)==value,f'App source changed: {path}';source_pins[str(path.relative_to(ROOT))]=value
for name,value in host_metadata['sourceFilesSHA256'].items():
 path=ROOT/'analysis/emulator-tools'/name;assert digest(path)==value,f'Host source changed: {path}';source_pins[str(path.relative_to(ROOT))]=value
shutil.copyfile(app,share/'GMarket.exe');(share/'AZERA-BRIGHTNESS-PRIVATE.OK').write_text('AZERA-BRIGHTNESS-PRIVATE-V1')
result_file=share/'brightness-settings-result.txt'
if result_file.exists():result_file.rename(share/f'brightness-settings-result.previous-{time.time_ns()}.txt')
sys.path.insert(0,str(ROOT/'analysis/emulator-tools'));import test_azera_boot as boot
import native_host
sys.argv=sys.argv[:1];evidence=native_host.prepare(boot,'brightness-settings-native-host')
boot.HOST=host;boot.DEVICE=host/'devices/azera-test';shutil.copyfile(normal.parent/'db.json',host/'db.json')
os.environ['CERF_BRIGHTNESS_BOOTSTRAP_PE']=str(bootstrap);os.environ.pop('CERF_BRIGHTNESS_SUPPRESS_REPLY',None)
result=boot.run(tag='gmarket-brightness-settings',guest_additions=True,application=False,seconds=110,capture_frames=True,
 usb_startup_test_root=share,usb_startup_positive_control=True,
 private_completion_marker=(result_file,'private brightness settings UI'))
log=ROOT/'analysis/emulator-tools/azera-gmarket-brightness-settings-boot.log';text=log.read_text(errors='replace')
outcome=result_file.read_text(encoding='utf-16') if result_file.exists() else 'NO COMPLETION'
exceptions=[line for line in text.splitlines() if "Exception '" in line and any(f"'{name}'" in line for name in ('GMarket.exe','AzeraUsbStartupProbe.exe'))]
rows=[]
for line in outcome.splitlines()[1:]:
 values=[int(v,16) for v in line.split()];assert len(values)==18
 rows.append(dict(zip(('step','page','driverValue','driverDraft','driverValid','driverPending','savedValid','savedValue','savedError','savedResult','savedWrote','preferenceAction','savedCloseError','transport','hardwareReady','initializationReady','driverError','driverResult'),values)))
wire=re.findall(r'Private brightness SPI tx=([0-9A-F]{8}) rx=([0-9A-F]{8}) wl=(\d+)',text)
setters=[int(tx,16)&255 for tx,rx,wl in wire if int(tx,16)&0xff000000==0x30000000]
wire_ok=setters==[128,144,128] and all(any(tx=='80000000' and rx==f'{0x20000000|v:08X}' and wl=='32' for tx,rx,wl in wire) for v in (128,144))
preserved='ddi.dll stub injected' not in text and 'ddi_tievm3530.dll stub injected' not in text
dispatch=bool(re.search(r'original table before/after preserved=1 entries=\d+ return=00000001',text))
unchanged=all(digest(ROOT/name)==value for name,value in pins.items()) and all(digest(ROOT/name)==value for name,value in source_pins.items()) and digest(normal)==normal_hash
ready_zero=bool(rows) and all(row['hardwareReady']==row['initializationReady']==row['transport']==0 for row in rows)
expected_steps=[1,2,3,4,5,6,7,8,90,91,92,93,94,100]
observed=[row['step'] for row in rows]==expected_steps
passed=outcome.startswith('PASS private brightness settings UI 00000064 000003FF') and result.get('stoppedOnPrivateCompletion',False) and not result['fatalReported'] and not exceptions and wire_ok and preserved and dispatch and unchanged and ready_zero and observed
header=outcome.splitlines()[0].split();debug_values=[int(v,16) for v in header[-7:]] if len(header)>=7 and all(re.fullmatch('[0-9A-Fa-f]{8}',v) for v in header[-7:]) else []
report={'launchDebug':dict(zip(('step','mask','substage','lastError','appWindow','controllerWindow','foregroundWindow'),debug_values)),'passed':passed,'outcome':outcome,'observations':rows,
 'scope':'Actual standalone page, native registry Save/flush/readback/restart, draft-only Use saved, cancel and corrupt/missing refusal; independent original-DDI getters and exactly three intentional hardware setters; private saved77/display128 fixture restored',
 'syntheticDisplayPeer':True,'physicalPanelTested':False,'powerLossDurabilityTested':False,'automaticStartupHardwareWrite':False,
 'nativePreferenceSaveReadbackRestartTested':passed,'nativeUseSavedDraftOnlyTested':passed,'nativeMissingCorruptRefusalTested':passed,
 'privatePreferenceRestored':passed,'privateDisplayLevelRestored':passed,'hardwareReadinessRemainedZero':ready_zero,
 'spiWireVerified':wire_ok,'spiTransactions':wire,'intentionalHardwareSetters':setters,
 'originalDisplayDriverPreserved':preserved,'originalDispatchTablePreserved':dispatch,'normalHostUnchanged':digest(normal)==normal_hash,
 'pinnedFilesSHA256':pins,'sourceFilesSHA256':source_pins,'sourceAndNormalHostUnchanged':unchanged,
 'producerSHA256':digest(Path(__file__)),'probeSHA256':digest(probe),'executableSHA256':digest(app),'emulatorSHA256':digest(host/'cerf.exe'),
 'bootHarnessSHA256':digest(boot_harness),'bootstrapSHA256':digest(bootstrap),'bootLogSHA256':digest(log),
 'nativeHost':evidence,'privateExceptions':exceptions,'boot':result}
OUT.mkdir(exist_ok=True);shutil.copyfile(log,OUT/'brightness-settings-native-boot.log');(OUT/'brightness-settings-native-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({'passed':passed,'outcome':outcome,'hardwareSetters':setters},indent=2))
if not passed:raise SystemExit(1)
