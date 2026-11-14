"""Verify configuration preference evidence without claiming USB enumeration."""
from pathlib import Path
import hashlib,json
HERE=Path(__file__).resolve().parent;ROOT=HERE.parent
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
arm_path=HERE/'build/config-tests/validation.json';native_path=HERE/'build/config-tests/native-validation.json'
arm=json.loads(arm_path.read_text());native=json.loads(native_path.read_text())
assert arm['passed'] and arm['originalSelectorExecuted'] and len(arm['faultCases'])==25
assert native['passed'] and native['stableBytesVerified'] and not native['privateExceptions']
assert native['boot']['stoppedOnPrivateCompletion'] and not native['boot']['fatalReported']
assert all(native['results'][n]==1 for n in native['adapterCheckFields'])
for record in (arm,native):
 for path,value in record['sourceSHA256'].items():assert sha(ROOT/path)==value,path
for name in ('LICENSE','NOTICE'):assert (HERE/name).read_bytes()==(ROOT/'analysis/carplay-research/livi'/name).read_bytes()
report=dict(passed=True,enumerationPreferenceImplemented=True,originalSelectorARMFixturePassed=True,realCERegistryAdapterPassed=True,
 originalSelectorNativeTested=native['originalSelectorNativeTested'],originalDriverLoadError=native['originalDriverLoadError'],
 fullUSBEnumerationTested=False,USBResetImplemented=False,bulkTransportImplemented=False,normalAppIntegrated=False,nativeCarPlaySessionEstablished=False,
 armProofSHA256=sha(arm_path),nativeProofSHA256=sha(native_path),producerSHA256=sha(Path(__file__)))
(HERE/'build/config-tests/checkpoint.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
