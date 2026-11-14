"""Verify current CE IO evidence while preserving its USB fixture boundary."""
from pathlib import Path
import hashlib,json
HERE=Path(__file__).resolve().parent;ROOT=HERE.parent
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
arm_path=HERE/'build/io-tests/validation.json';native_path=HERE/'build/io-tests/native-validation.json'
arm=json.loads(arm_path.read_text());native=json.loads(native_path.read_text())
assert arm['passed'] and arm['compiledARM'] and len(arm['cases'])==17 and len(arm['writeVectors'])==40
assert native['passed'] and native['stableBytesVerified'] and not native['privateExceptions']
assert native['originalROMImportsVerified'] and native['boot']['stoppedOnPrivateCompletion'] and not native['boot']['fatalReported']
assert all(native['results'][i]==1 for i in range(2,17)) and native['results'][17]==arm['contextBytes']==69884
for record in (arm,native):
 assert record['USBAPIsAreExplicitFixtures'] and not record['actualHCDEnumerationTested'] and not record['nativeCarPlaySessionEstablished'] and not record['normalAppIntegrated']
 for path,value in record['sourceSHA256'].items():assert sha(ROOT/path)==value,path
assert (HERE/'LICENSE').read_bytes()==(ROOT/'analysis/carplay-research/livi/LICENSE').read_bytes()
# Retain the entire upstream notice while allowing the project's appended
# lwIP attribution; requiring byte equality incorrectly rejects that addition.
assert (HERE/'NOTICE').read_bytes().startswith((ROOT/'analysis/carplay-research/livi/NOTICE').read_bytes())
notice='Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI)'
assert notice in (HERE/'README.md').read_text() and notice in (HERE/'ce-io.c').read_text()
report=dict(passed=True,ownedCETransferLayerImplemented=True,compiledARM=True,nativeCERuntimePassed=True,
 USBAPIsAreExplicitFixtures=True,wholeDeviceBackendImplemented=False,actualHCDEnumerationTested=False,deviceResetImplemented=False,
 nativeDetachOwnershipTested=False,nativeCarPlaySessionEstablished=False,normalAppIntegrated=False,
 contextBytes=arm['contextBytes'],armProofSHA256=sha(arm_path),nativeProofSHA256=sha(native_path),producerSHA256=sha(Path(__file__)))
(HERE/'build/io-tests/checkpoint.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
