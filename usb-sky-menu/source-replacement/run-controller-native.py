"""Original-ROM production controller worker integration with a synthetic MCU peer."""
from pathlib import Path
import hashlib,json,re,shutil,sys,time
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
OUT=HERE.parent/'GMarket-replacement-v1-candidate'
report_file=OUT/'controller-native-validation.json';console_file=OUT/'controller-native-console.txt'
archive=OUT/'controller-native-runs'/str(time.time_ns());archive.mkdir(parents=True,exist_ok=True)
for p in (report_file,console_file):
 if p.exists():shutil.copyfile(p,archive/p.name)
SHARE=ROOT/'analysis/prototypes/usb-startup/gmarket-controller-test/share';SHARE.mkdir(parents=True,exist_ok=True)
binary=OUT/'GMarketControllerTest.exe';expected=hashlib.sha256(binary.read_bytes()).hexdigest()
build=json.loads((OUT/'controller-test-build-validation.json').read_text());assert build['sha256']==expected
source_hashes=build['sourceFilesSHA256']
assert all(hashlib.sha256((HERE/name).read_bytes()).hexdigest()==digest for name,digest in source_hashes.items())
shutil.copyfile(binary,SHARE/'AzeraUsbStartupProbe.exe')
(SHARE/'GM-CONTROLLER-EMULATOR-ONLY.marker').write_text('Synthetic MCU fixture. Do not deploy to the headunit.\n')
result_file=SHARE/'controller-result.txt'
if result_file.exists():result_file.rename(SHARE/f'controller-result.previous-{time.time_ns()}.txt')
sys.path.insert(0,str(ROOT/'analysis/emulator-tools'));import test_azera_boot as boot
import native_host
host_evidence=native_host.prepare(boot,'controller-native-host')
result=boot.run(tag='gmarket-controller-worker',guest_additions=True,application=False,seconds=100,
 micom_preview=True,usb_startup_test_root=SHARE,usb_startup_positive_control=True,
 private_completion_marker=(result_file,'controller worker MIM handshake queues close'))
console=ROOT/'analysis/emulator-tools/azera-gmarket-controller-worker-console.txt'
log=ROOT/'analysis/emulator-tools/azera-gmarket-controller-worker-boot.log'
text=log.read_text(errors='replace');exceptions=[l for l in text.splitlines() if "Exception '" in l and "'AzeraUsbStartupProbe.exe'" in l]
outcome=result_file.read_text(encoding='utf-16') if result_file.exists() else 'NO COMPLETION'
passed=result.get('stoppedOnPrivateCompletion',False) and outcome.startswith('PASS') and not result['fatalReported'] and not exceptions
passed=passed and hashlib.sha256(binary.read_bytes()).hexdigest()==expected and hashlib.sha256((SHARE/'AzeraUsbStartupProbe.exe').read_bytes()).hexdigest()==expected
passed=passed and all(hashlib.sha256((HERE/name).read_bytes()).hexdigest()==digest for name,digest in source_hashes.items())
vui_packets=[];valid_wire=True
for raw in re.findall(r'Azera guest Micom outbound frame=\d+ bytes=([0-9A-F ]+)',text):
 frame=bytes.fromhex(raw);checksum=0
 for value in frame[1:-1]:checksum^=value
 valid_wire=valid_wire and len(frame)>=6 and frame[0]==0x16 and len(frame)==frame[3]+5 and checksum==frame[-1]
 if len(frame)<6:continue
 packet=bytes((frame[2],frame[3]))+frame[4:-1]
 if packet[:3] in (b'\xeb\x02\xfe',b'\xd0\x04\xfd',b'\xd0\x02\xfd'):vui_packets.append(packet.hex())
expected_vui=['eb02fe64','d004fd040503','d002fd05','eb02fe64']
passed=passed and valid_wire and vui_packets==expected_vui
report={'passed':passed,'outcome':outcome,'nativeHost':host_evidence,'scope':'Original CE ROM production controller worker: MIM handoff/status queries, active VUI acquisition/release with injected receive-ring replies and owned display seed, later real missing-info timeout, vehicle snapshot injection, close/reopen. VUI function replies bypass ReadFile; synthetic MCU peer.',
 'vehicleCoreInjectionTested':passed,'vehiclePacketsThroughMimTested':False,
 'nativeVuiIdleRouteAttachDetachTested':passed,'nativeActiveVuiWorkerTested':passed,
 'nativeVuiReplyRingFixture':True,'vuiRepliesThroughMimTested':False,'vuiWireFramesVerified':valid_wire and vui_packets==expected_vui,'vuiApplicationPackets':vui_packets,
 'nativeVuiInfoWorkerTimeoutTested':passed,'nativeVuiDisplaySeedFixture':True,
 'physicalHardwareTested':False,'syntheticMCUPeer':True,'fullHardwareInitializationTested':False,
 'sourceFilesSHA256':source_hashes,'productionRuntimeSHA256':hashlib.sha256((HERE/'runtime/ce-runtime.c').read_bytes()).hexdigest(),'ownershipGuardSHA256':hashlib.sha256((HERE/'runtime/owners.c').read_bytes()).hexdigest(),
 'lifecycleHandoffTested':True,'productionCoreSHA256':hashlib.sha256((HERE/'runtime/core.c').read_bytes()).hexdigest(),
 'probeSHA256':expected,'productionMimSHA256':hashlib.sha256((HERE/'runtime/mim.c').read_bytes()).hexdigest(),
 'producerSHA256':hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),'bootLogSHA256':hashlib.sha256(log.read_bytes()).hexdigest(),
 'privateExceptions':exceptions,'boot':result}
shutil.copyfile(console,console_file);shutil.copyfile(log,OUT/'controller-native-boot.log');report_file.write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','outcome','scope','physicalHardwareTested')},indent=2))
if not passed:raise SystemExit(1)
