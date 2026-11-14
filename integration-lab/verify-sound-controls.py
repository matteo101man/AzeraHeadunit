"""Pin integrated ARM UI and original-ROM worker/amp-fixture evidence."""
from pathlib import Path
import hashlib,json,subprocess,sys
ROOT=Path(__file__).resolve().parents[1];SRC=ROOT/'usb-sky-menu/source-replacement';OUT=SRC.parent/'GMarket-replacement-v1-candidate'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
subprocess.run([sys.executable,str(ROOT/'integration-lab/verify-sound-foundation.py')],check=True,stdout=subprocess.DEVNULL)
arm_path=SRC/'build/sound-ui-tests/ui-validation.json';arm=json.loads(arm_path.read_text())
assert arm['passed'] and arm['compiledARM'] and len(arm['cases'])==6
assert arm['producerSHA256']==sha(SRC/'validate-sound-ui.py')
for path,value in arm['source_sha256'].items():assert sha(SRC/path)==value,path
native_path=ROOT/'integration-lab/sound-ui-native-validation.json';native=json.loads(native_path.read_text())
assert native['passed'] and native['syntheticAmplifierPeer'] and not native['privateExceptions']
assert native['results'][:2]==[0x44535a41,1] and all(n==1 for n in native['results'][2:21])
expected=['d003a11201','d002a200','d002a201','d003a11301']
assert native['mutations']==native['expectedMutations']==expected
assert [p for p in native['soundPackets'] if p.startswith(('d003a1','d002a2'))]==expected
assert native['soundPackets'].count('d00149')>=3
for field in ['sourceSHA256','pinnedSHA256']:
 for path,value in native[field].items():assert sha(ROOT/path)==value,(field,path)
assert not native['physicalAudioTested'] and not native['normalStartupTransportEnabled']
assert native['boot']['stoppedOnPrivateCompletion'] and not native['boot']['fatalReported']
assert native['boot']['romSha256']==sha(ROOT/'analysis/firmware/original-os.nb0')
assert native['bootLogSHA256']==sha(Path(native['run'])/'boot.log')
assert native['probeSHA256']==sha(Path(native['run'])/'share/AzeraUsbStartupProbe.exe')
private=json.loads((SRC/'build/vehicle-ui-app/build-validation.json').read_text());public=json.loads((OUT/'build-validation.json').read_text())
assert private['privateFixture'] and private['transportMarkerRequired']
assert private['normalApplicationSHA256']==public['sha256']==native['normalExecutableSHA256']==sha(OUT/'GMarket.exe')
assert private['sha256']==native['privateExecutableSHA256']==sha(SRC/'build/vehicle-ui-app/GMarket.exe')
for path,value in public['sourceFilesSHA256'].items():assert private['sourceFilesSHA256'][path]==value and sha(SRC/path)==value,path
visual=json.loads((ROOT/'integration-lab/sound-ui/visual-validation.json').read_text())
assert visual['privateExecutableSHA256']==native['privateExecutableSHA256'] and visual['normalExecutableSHA256']==public['sha256']
assert visual['proofSHA256']==sha(native_path) and visual['nativeROM'] and visual['syntheticAmplifierPeer']
for path,value in visual['images'].items():assert sha(ROOT/'integration-lab/sound-ui'/path)==value,path
report=dict(passed=True,producerSHA256=sha(Path(__file__)),foundationProofSHA256=sha(ROOT/'integration-lab/sound-foundation-checkpoint.json'),armUIProofSHA256=sha(arm_path),nativeProofSHA256=sha(native_path),visualProofSHA256=sha(ROOT/'integration-lab/sound-ui/visual-validation.json'),normalExecutableSHA256=public['sha256'],radioOwnedVolumeMuteTouchOriginalROMVerified=True,syntheticAmplifierPeer=True,physicalAudioTested=False,fullAudioArbitrationVerified=False,normalStartupTransportEnabled=False,fullSoundFeatureGroupComplete=False,fullFactoryReplacementComplete=False)
(ROOT/'integration-lab/sound-controls-checkpoint.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
