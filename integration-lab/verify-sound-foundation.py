"""Verify maintained sound contracts against original and replacement ARM proofs."""
from pathlib import Path
import hashlib,json
ROOT=Path(__file__).resolve().parents[1];SRC=ROOT/'usb-sky-menu/source-replacement';OUT=SRC.parent/'GMarket-replacement-v1-candidate'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
original_path=ROOT/'analysis/radio-re/original-sound-arm-validation.json';original=json.loads(original_path.read_text())
assert original['passed'] and original['originalLibSoundARMExecuted'] and original['caseCount']==1110
for path,value in original['sourceSHA256'].items():assert sha(ROOT/path)==value,path
replacement_path=OUT/'sound-arm-validation.json';replacement=json.loads(replacement_path.read_text())
assert replacement['passed'] and replacement['compiledARM'] and replacement['caseCount']==1261 and replacement['originalProofSHA256']==sha(original_path)
for path,value in replacement['sourceSHA256'].items():assert sha(ROOT/path)==value,path
assert sha(SRC/'build/sound-tests/harness.elf')==replacement['fixtureELFSHA256']
assert replacement['standaloneFoundationOnly'] and not replacement['nativeWorkerTested'] and not replacement['physicalAudioTested']
assert not original['nativeRun'] and not original['physicalAudioTested']
report=dict(passed=True,producerSHA256=sha(Path(__file__)),originalProofSHA256=sha(original_path),replacementProofSHA256=sha(replacement_path),originalARMChecks=1110,replacementARMChecks=1261,volumeMuteContractImplemented=True,standaloneFoundationOnly=True,nativeWorkerTested=False,physicalAudioTested=False,fullSoundFeatureGroupComplete=False,fullFactoryReplacementComplete=False)
(ROOT/'integration-lab/sound-foundation-checkpoint.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
