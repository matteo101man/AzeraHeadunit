"""Actual CE worker release-before-close; injected replies bypass ReadFile."""
from pathlib import Path
import hashlib,json,re,shutil,sys,time
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1];OUT=HERE.parent/'GMarket-replacement-v1-candidate'
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
report_file=OUT/'vui-shutdown-native-validation.json';console_file=OUT/'vui-shutdown-native-console.txt'
archive=OUT/'vui-shutdown-native-runs'/str(time.time_ns());archive.mkdir(parents=True,exist_ok=True)
for p in (report_file,console_file):
 if p.exists():shutil.copyfile(p,archive/p.name)
SHARE=ROOT/'analysis/prototypes/usb-startup/gmarket-vui-shutdown-test/share';SHARE.mkdir(parents=True,exist_ok=True)
binary=OUT/'GMarketVuiShutdownTest.exe';expected=digest(binary)
build=json.loads((OUT/'vui-shutdown-test-build-validation.json').read_text());assert build['sha256']==expected
source_hashes=build['sourceFilesSHA256'];assert all(digest(HERE/name)==value for name,value in source_hashes.items())
shutil.copyfile(binary,SHARE/'AzeraUsbStartupProbe.exe')
(SHARE/'GM-VUI-SHUTDOWN-EMULATOR-ONLY.marker').write_text('Private granted-shutdown fixture. Function replies bypass ReadFile. Never deploy.\n')
result_file=SHARE/'vui-shutdown-result.txt'
if result_file.exists():result_file.rename(SHARE/f'vui-shutdown-result.previous-{time.time_ns()}.txt')
sys.path.insert(0,str(ROOT/'analysis/emulator-tools'));import test_azera_boot as boot
import native_host
host_evidence=native_host.prepare(boot,'vui-shutdown-native-host')
emulator_hash=digest(boot.HOST/'cerf.exe');harness_hash=digest(Path(boot.__file__))
result=boot.run(tag='gmarket-vui-shutdown',guest_additions=True,application=False,seconds=100,
 micom_preview=True,usb_startup_test_root=SHARE,usb_startup_positive_control=True,
 private_completion_marker=(result_file,'VUI worker granted shutdown release close'))
console=ROOT/'analysis/emulator-tools/azera-gmarket-vui-shutdown-console.txt';log=ROOT/'analysis/emulator-tools/azera-gmarket-vui-shutdown-boot.log'
text=log.read_text(errors='replace');exceptions=[line for line in text.splitlines() if "Exception '" in line and "'AzeraUsbStartupProbe.exe'" in line]
packets=[];wire_valid=True
for raw in re.findall(r'Azera guest Micom outbound frame=\d+ bytes=([0-9A-F ]+)',text):
 frame=bytes.fromhex(raw);checksum=0
 for value in frame[1:-1]:checksum^=value
 wire_valid=wire_valid and len(frame)>=6 and frame[0]==0x16 and len(frame)==frame[3]+5 and checksum==frame[-1]
 if len(frame)<6:continue
 p=bytes((frame[2],frame[3]))+frame[4:-1]
 if p[:3] in (b'\xeb\x02\xfe',b'\xd0\x04\xfd',b'\xd0\x02\xfd'):packets.append(p.hex())
expected_packets=['eb02fe64','d004fd040503','d002fd05']
outcome=result_file.read_text(encoding='utf-16') if result_file.exists() else 'NO COMPLETION'
passed=result.get('stoppedOnPrivateCompletion',False) and outcome=='PASS VUI worker granted shutdown release close 08' and not result['fatalReported'] and not exceptions
passed=passed and wire_valid and packets==expected_packets and digest(binary)==expected and digest(SHARE/'AzeraUsbStartupProbe.exe')==expected
passed=passed and all(digest(HERE/name)==value for name,value in source_hashes.items())
report={'passed':passed,'outcome':outcome,'nativeHost':host_evidence,
 'scope':'Original CE production worker: VUI granted using owned display/receive-ring fixtures, close signals stop, worker writes release through MIM, real CE peer thread injects reply only after completed release write while port/reader remain open, terminal worker close and port reopen. No SDK/PCM or physical routing.',
 'nativeGrantedShutdownReleaseTested':passed,'nativeReleaseBeforeMimCloseTested':passed,'nativePeerThreadJoined':passed,
 'replyRingFixture':True,'vuiRepliesThroughMimTested':False,'physicalHardwareTested':False,'mainUiSpeechActivated':False,'syntheticMCUPeer':True,
 'wireFramesVerified':wire_valid and packets==expected_packets,'applicationPackets':packets,
 'sourceFilesSHA256':source_hashes,'producerSHA256':digest(Path(__file__)),'probeSHA256':expected,
 'emulatorSHA256':emulator_hash,'bootHarnessSHA256':harness_hash,'consoleSHA256':digest(console),'bootLogSHA256':digest(log),
 'privateExceptions':exceptions,'boot':result}
shutil.copyfile(console,console_file);shutil.copyfile(log,OUT/'vui-shutdown-native-boot.log');report_file.write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','outcome','scope')},indent=2))
if not passed:raise SystemExit(1)
