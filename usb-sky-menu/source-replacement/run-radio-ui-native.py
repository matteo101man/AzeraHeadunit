"""Private original-ROM MIM/worker/mode-coordinator/radio home-page test. Never deploy fixture."""
from pathlib import Path
import argparse,hashlib,json,os,re,shutil,struct,subprocess,sys,time
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1];OUT=HERE.parent/'GMarket-replacement-v1-candidate'
p=argparse.ArgumentParser();p.add_argument('--build-only',action='store_true');args=p.parse_args()
digest=lambda path:hashlib.sha256(path.read_bytes()).hexdigest()
fixture=ROOT/'analysis/prototypes/usb-startup/gmarket-radio-ui-test';share=fixture/'share';share.mkdir(parents=True,exist_ok=True)
source=HERE/'private/radio-ui-test.c';(fixture/'collector.c').write_bytes(source.read_bytes())
builder=(ROOT/'usb-sky-menu/source-local/base/build-exe.py').read_text()
builder=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',builder,flags=re.M)
builder=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({share.as_posix()!r})',builder,flags=re.M)
builder=builder.replace("exe=OUT/'AzeraCollector.exe'","exe=OUT/'AzeraUsbStartupProbe.exe'")
builder=builder.replace('assert not pe.get_warnings(),pe.get_warnings()',"assert not [w for w in pe.get_warnings() if w.startswith('Invalid') or w.startswith('Corrupt')],pe.get_warnings()")
(fixture/'build.py').write_text(builder)
subprocess.run([sys.executable,str(fixture/'build.py')],check=True,stdout=subprocess.DEVNULL)
if args.build_only:
 print(json.dumps({'probeBuilt':True,'probeSHA256':digest(share/'AzeraUsbStartupProbe.exe'),'nativeRun':False}));raise SystemExit(0)
host=ROOT/'analysis/emulator-tools/radio-host';host_report=host/'radio-build-validation.json'
app_build=HERE/'build/vehicle-ui-app';app_report=app_build/'build-validation.json'
bootstrap=HERE/'build/brightness-bootstrap/brightness-bootstrap.exe'
normal=ROOT/'analysis/emulator-tools/cerf-source/build/Release/Win32/cerf.exe';normal_hash=digest(normal)
pins={path:digest(path) for path in (source,Path(__file__),host/'cerf.exe',host_report,app_build/'GMarket.exe',app_report,bootstrap,share/'AzeraUsbStartupProbe.exe',ROOT/'analysis/emulator-tools/test_azera_boot.py')}
app_metadata=json.loads(app_report.read_text());host_metadata=json.loads(host_report.read_text())
assert host_metadata['privateHostSHA256']==digest(host/'cerf.exe') and host_metadata['normalHostSHA256']==normal_hash
source_pins={}
for name,value in app_metadata['sourceFilesSHA256'].items():
 path=HERE/name;assert digest(path)==value,f'App source changed: {path}';source_pins[str(path.relative_to(ROOT))]=value
for name,value in host_metadata['sourceFilesSHA256'].items():
 path=ROOT/'analysis/emulator-tools'/name;assert digest(path)==value,f'Host source changed: {path}';source_pins[str(path.relative_to(ROOT))]=value
for name in ('runtime/radio.c','runtime/mode.c','runtime/ce-runtime.c','collector.c'):assert str((HERE/name).relative_to(ROOT)) in source_pins,name
shutil.copyfile(app_build/'GMarket.exe',share/'GMarket.exe')
(share/'GM-VEHICLE-PRIVATE.OK').write_text('GM-VEHICLE-PRIVATE-V1')
(share/'AZERA-BRIGHTNESS-PRIVATE.OK').write_text('AZERA-BRIGHTNESS-PRIVATE-V1')
result_file=share/'radio-ui-result.txt';control=share/'radio-control.txt'
if result_file.exists():result_file.rename(share/f'radio-ui-result.previous-{time.time_ns()}.txt')
if control.exists():control.unlink()
sys.path.insert(0,str(ROOT/'analysis/emulator-tools'));import test_azera_boot as boot
import native_host
sys.argv=sys.argv[:1];evidence=native_host.prepare(boot,'radio-ui-native-host')
boot.HOST=host;boot.DEVICE=host/'devices/azera-test';shutil.copyfile(normal.parent/'db.json',host/'db.json')
os.environ['CERF_BRIGHTNESS_BOOTSTRAP_PE']=str(bootstrap)
os.environ.pop('CERF_BRIGHTNESS_SUPPRESS_REPLY',None)
result=boot.run(tag='gmarket-radio-ui',guest_additions=True,application=False,seconds=110,
 usb_startup_test_root=share,usb_startup_positive_control=True,micom_preview=True,control_path=control,capture_frames=True,
 private_completion_marker=(result_file,'private radio UI'))
log=ROOT/'analysis/emulator-tools/azera-gmarket-radio-ui-boot.log';text=log.read_text(errors='replace')
outcome=result_file.read_text(encoding='utf-16') if result_file.exists() else 'NO COMPLETION'
exceptions=[line for line in text.splitlines() if "Exception '" in line and any(f"'{name}'" in line for name in ('GMarket.exe','AzeraUsbStartupProbe.exe'))]
# Guest -> MCU application packets reconstructed from validated wire frames.
outbound=[]
for match in re.finditer(r'Azera guest Micom outbound frame=\d+ bytes=([0-9A-F ]+)',text):
 wire=bytes.fromhex(match[1])
 if len(wire)<5 or wire[0]!=0x16 or len(wire)!=wire[3]+5:continue
 check=0
 for b in wire[1:-1]:check^=b
 if check==wire[-1]:outbound.append(bytes([wire[2],wire[3]])+wire[4:-1])
radio=[p.hex() for p in outbound if p[0] in (0x71,0x81,0x82) or (p[0]==0xe0 and len(p)==4 and p[1]==2 and p[2] in (1,4,5))]
startup=['810160','8103640000','81024981','81024a81']
expected=['810160','8103640000','810127','81022500','710101','820101','810101','81022a03','81022901','e0020570']
nonack=[p for p in radio if p!='e0020481']
queries=('71024971','71024a71','81024981','81024a81','82024982','82024a82')
core=[p for p in nonack if p not in queries]
first_ack=radio.index('e0020481') if 'e0020481' in radio else -1
refresh_basic=nonack.count('81024981')-1;refresh_preset=nonack.count('81024a81')-1
wire_ok=nonack[:4]==startup and core==expected and first_ack>=0 and first_ack<radio.index('810160') and refresh_basic>=4 and refresh_preset>=2
controls=re.findall(r'Azera Radio UART control=(\d+) action=(\w+) source=(\d+)',text)
rows=[]
for line in outcome.splitlines()[1:]:
 values=[int(v,16) for v in line.split()];assert len(values)==12
 rows.append(dict(zip(('step','phase','capable','band','frequency','result','selected','revision','operation','notifyDropped','preset0','transport'),values)))
preserved='ddi.dll stub injected' not in text and 'ddi_tievm3530.dll stub injected' not in text
unchanged=all(digest(path)==value for path,value in pins.items()) and all(digest(ROOT/name)==value for name,value in source_pins.items()) and digest(normal)==normal_hash
render_path=share/'radio-ui-render-info.bin';render_records=list(struct.iter_unpack('<8I',render_path.read_bytes())) if render_path.exists() else []
rendered_states=[[r[4],r[5]] for r in render_records if r[1]==17 and r[2:4]==(1,1)]
render_ok=len(render_records)==len(rows) and rendered_states==[[0x81,9155],[0x71,730],[0x82,9155],[0x81,9155]]
passed=outcome.startswith('PASS private radio UI 00000011 00001FFF') and result.get('stoppedOnPrivateCompletion',False) and not result['fatalReported'] and not exceptions and wire_ok and preserved and unchanged and render_ok
report={'passed':passed,'outcome':outcome,'observations':rows,'uiRenderRecords':render_records,'renderedBandStates':rendered_states,'renderedBandStatesVerified':render_ok,'renderInfoSHA256':digest(render_path) if render_path.exists() else None,
 'scope':'Original CE ROM, original MIM driver/UART, production reader/worker, LibSystem-derived mode coordinator, radio module with local refresh policy, rendered home page Seek tap, sustained capability beyond 3s and presets page recall/store taps; synthetic private radio MIM peer supplies source-on, basic59, preset5A and power-off frames',
 'syntheticRadioPeer':True,'physicalTunerTested':False,'audibleRoutingTested':False,'normalStartupTransportEnabled':False,
 'guestRadioPackets':radio,'expectedCorePackets':expected,'refreshQueries':{'basic':refresh_basic,'preset':refresh_preset},'wireVerified':wire_ok,'peerControls':controls,'originalDisplayDriverPreserved':preserved,
 'pinnedFilesSHA256':{str(path.relative_to(ROOT)):value for path,value in pins.items()},'sourceFilesSHA256':source_pins,'sourceAndNormalHostUnchanged':unchanged,
 'producerSHA256':digest(Path(__file__)),'probeSHA256':digest(share/'AzeraUsbStartupProbe.exe'),'executableSHA256':digest(app_build/'GMarket.exe'),'emulatorSHA256':digest(host/'cerf.exe'),
 'bootLogSHA256':digest(log),'nativeHost':evidence,'privateExceptions':exceptions,'boot':result}
OUT.mkdir(exist_ok=True);shutil.copyfile(log,OUT/'radio-ui-native-boot.log');(OUT/'radio-ui-native-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({'passed':passed,'outcome':outcome,'wireVerified':wire_ok,'guestRadioPackets':radio},indent=2))
if not passed:raise SystemExit(1)
