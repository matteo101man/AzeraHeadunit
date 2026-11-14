"""Original ROM MIM writes: no-grant control and explicitly injected VUI replies."""
from pathlib import Path
import hashlib,json,re,shutil,sys,time
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
OUT=HERE.parent/'GMarket-replacement-v1-candidate'
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
report_file=OUT/'vui-route-native-validation.json';console_file=OUT/'vui-route-native-console.txt'
archive=OUT/'vui-route-native-runs'/str(time.time_ns());archive.mkdir(parents=True,exist_ok=True)
for p in (report_file,console_file):
 if p.exists():shutil.copyfile(p,archive/p.name)
SHARE=ROOT/'analysis/prototypes/usb-startup/gmarket-vui-route-test/share';SHARE.mkdir(parents=True,exist_ok=True)
binary=OUT/'GMarketVuiRouteTest.exe';expected=digest(binary)
build=json.loads((OUT/'vui-route-test-build-validation.json').read_text());assert build['sha256']==expected
source_hashes=build['sourceFilesSHA256'];assert all(digest(HERE/name)==value for name,value in source_hashes.items())
shutil.copyfile(binary,SHARE/'AzeraUsbStartupProbe.exe')
(SHARE/'GM-VUI-EMULATOR-ONLY.marker').write_text('Private MIM transport probe. VUI replies/display are injected. Never deploy.\n')
result_file=SHARE/'vui-route-result.txt'
if result_file.exists():result_file.rename(SHARE/f'vui-route-result.previous-{time.time_ns()}.txt')
sys.path.insert(0,str(ROOT/'analysis/emulator-tools'));import test_azera_boot as boot
import native_host
host_evidence=native_host.prepare(boot,'vui-route-native-host')
emulator_hash=digest(boot.HOST/'cerf.exe');harness_hash=digest(Path(boot.__file__))
result=boot.run(tag='gmarket-vui-route',guest_additions=True,application=False,seconds=100,
 micom_preview=True,usb_startup_test_root=SHARE,usb_startup_positive_control=True,
 private_completion_marker=(result_file,'VUI route MIM timeout fixture release close'))
console=ROOT/'analysis/emulator-tools/azera-gmarket-vui-route-console.txt'
log=ROOT/'analysis/emulator-tools/azera-gmarket-vui-route-boot.log'
text=log.read_text(errors='replace');exceptions=[l for l in text.splitlines() if "Exception '" in l and "'AzeraUsbStartupProbe.exe'" in l]
outcome=result_file.read_text(encoding='utf-16') if result_file.exists() else 'NO COMPLETION'
passed=result.get('stoppedOnPrivateCompletion',False) and outcome=='PASS VUI route MIM timeout fixture release close 10' and not result['fatalReported'] and not exceptions
passed=passed and digest(binary)==expected and digest(SHARE/'AzeraUsbStartupProbe.exe')==expected
passed=passed and all(digest(HERE/name)==value for name,value in source_hashes.items())
frames=[bytes.fromhex(v) for v in re.findall(r'Azera guest Micom outbound frame=\d+ bytes=([0-9A-F ]+)',text)]
packets=[];wire_valid=True
for frame in frames:
 wire_valid=wire_valid and len(frame)>=6 and frame[0]==0x16 and len(frame)==frame[3]+5
 if len(frame)<6:continue
 checksum=0
 for value in frame[1:-1]:checksum^=value
 wire_valid=wire_valid and checksum==frame[-1]
 packets.append(bytes((frame[2],frame[3]))+frame[4:-1])
expected_packets=[b'\xeb\x02\xfe\x64',b'\xeb\x02\xfe\x64',b'\xd0\x04\xfd\x04\x05\x03',b'\xd0\x02\xfd\x05']
passed=passed and wire_valid and packets==expected_packets
report={'passed':passed,'outcome':outcome,'nativeHost':host_evidence,
 'scope':'Original CE ROM MIM driver open/read/write/close/reopen and maintained VUI route: absent-info timeout after one completed four-byte write, then explicit display/info/grant/release injection around completed MIM writes. Synthetic peer wire acknowledgments; VUI function replies are not received through MIM.',
 'nativeMimVuiWritesTested':passed,'noGrantTimeoutControlTested':passed,'injectedVuiReplySequenceTested':passed,
 'vuiRepliesThroughMimTested':False,'physicalHardwareTested':False,'mainAppBound':False,'syntheticMCUPeer':True,
 'sourceFilesSHA256':source_hashes,'producerSHA256':digest(Path(__file__)),
 'probeSHA256':expected,'emulatorSHA256':emulator_hash,'bootHarnessSHA256':harness_hash,
 'wireFramesVerified':wire_valid and packets==expected_packets,'applicationPackets':[p.hex() for p in packets],'consoleSHA256':digest(console),'bootLogSHA256':digest(log),
 'privateExceptions':exceptions,'boot':result}
shutil.copyfile(console,console_file);shutil.copyfile(log,OUT/'vui-route-native-boot.log');report_file.write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','outcome','scope')},indent=2))
if not passed:raise SystemExit(1)
