"""Check actual ARM page/queue and original-ROM private tuner-peer evidence."""
from pathlib import Path
import hashlib,json
ROOT=Path(__file__).resolve().parents[1];SRC=ROOT/'usb-sky-menu/source-replacement';OUT=SRC.parent/'GMarket-replacement-v1-candidate'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
arm=json.loads((SRC/'build/radio-controls-tests/ui-validation.json').read_text());assert arm['passed'] and arm['compiledARM'] and len(arm['cases'])==7
for path,value in arm['source_sha256'].items():assert sha(SRC/path)==value,path
assert arm['producerSHA256']==sha(SRC/'validate-radio-controls-ui.py')
radio=json.loads((OUT/'radio-ui-native-validation.json').read_text());assert radio['passed'] and radio['wireVerified'] and radio['syntheticRadioPeer']
assert radio['outcome'].startswith('PASS private radio UI 00000011 00001FFF')
assert radio['renderedBandStatesVerified'] and radio['renderedBandStates']==[[0x81,9155],[0x71,730],[0x82,9155],[0x81,9155]]
assert radio['renderInfoSHA256']==sha(ROOT/'analysis/prototypes/usb-startup/gmarket-radio-ui-test/share/radio-ui-render-info.bin')
assert radio['expectedCorePackets']==['810160','8103640000','810127','81022500','710101','820101','810101','81022a03','81022901','e0020570']
for field in ['pinnedFilesSHA256','sourceFilesSHA256']:
 for path,value in radio[field].items():assert sha(ROOT/path)==value,(field,path)
assert radio['producerSHA256']==sha(SRC/'run-radio-ui-native.py') and radio['sourceAndNormalHostUnchanged'] and not radio['privateExceptions']
assert radio['boot']['stoppedOnPrivateCompletion'] and not radio['boot']['fatalReported'] and radio['boot']['romSha256']==sha(ROOT/'analysis/firmware/original-os.nb0')
assert radio['bootLogSHA256']==sha(OUT/'radio-ui-native-boot.log')
assert not radio['physicalTunerTested'] and not radio['audibleRoutingTested'] and not radio['normalStartupTransportEnabled']
private=json.loads((SRC/'build/vehicle-ui-app/build-validation.json').read_text());public=json.loads((OUT/'build-validation.json').read_text())
assert private['privateFixture'] and private['transportMarkerRequired'] and private['normalApplicationSHA256']==public['sha256']==sha(OUT/'GMarket.exe')
for path,value in public['sourceFilesSHA256'].items():assert private['sourceFilesSHA256'][path]==value and sha(SRC/path)==value,path
visual=json.loads((ROOT/'integration-lab/radio-controls-ui/visual-validation.json').read_text())
assert visual['privateExecutableSHA256']==radio['executableSHA256'] and visual['normalExecutableSHA256']==public['sha256']
assert visual['proofSHA256']==sha(OUT/'radio-ui-native-validation.json')
for path,value in visual['images'].items():assert sha(ROOT/'integration-lab/radio-controls-ui'/path)==value,path
report=dict(passed=True,producerSHA256=sha(Path(__file__)),armProofSHA256=sha(SRC/'build/radio-controls-tests/ui-validation.json'),nativeProofSHA256=sha(OUT/'radio-ui-native-validation.json'),normalExecutableSHA256=public['sha256'],radioBandTuneSeekTouchOriginalROMVerified=True,syntheticRadioPeer=True,physicalTunerTested=False,audibleRoutingTested=False,normalStartupTransportEnabled=False,fullFactoryReplacementComplete=False)
(ROOT/'integration-lab/radio-controls-checkpoint.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
