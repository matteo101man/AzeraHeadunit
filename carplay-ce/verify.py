"""Verify current identities for the portable framing port's exact scope."""
from pathlib import Path
import hashlib,json
HERE=Path(__file__).resolve().parent;ROOT=HERE.parent
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
arm=json.loads((HERE/'build/ntb-tests/validation.json').read_text());native=json.loads((HERE/'build/ntb-tests/native-validation.json').read_text())
assert arm['passed'] and arm['compiledARM'] and arm['upstreamRustTests']==5 and arm['referenceVectors']==76 and arm['mutationCases']==500
assert native['passed'] and native['stableBytesVerified'] and not native['privateExceptions']
assert all(native['results'][i]==1 for i in range(2,12))
for record in (arm,native):
 for path,value in record['sourceSHA256'].items():assert sha(ROOT/path)==value,path
notice='Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI)'
assert notice in (HERE/'README.md').read_text() and notice in (HERE/'ntb.c').read_text()
for name in ('LICENSE','NOTICE'):assert (HERE/name).read_bytes()==(ROOT/'analysis/carplay-research/livi'/name).read_bytes()
report=dict(passed=True,portableNTB16PortTested=True,compiledARM=True,originalCEROMCodecProbe=True,
 nativeCarPlaySessionEstablished=False,normalAppIntegrated=False,USBBackendImplemented=False,NCMIPAttachmentImplemented=False,
 iAP2SessionImplemented=False,accessoryAuthenticationIntegrated=False,videoDecoderIntegrated=False,physicalReadiness=False,
 armProofSHA256=sha(HERE/'build/ntb-tests/validation.json'),nativeProofSHA256=sha(HERE/'build/ntb-tests/native-validation.json'),
 producerSHA256=sha(Path(__file__)),attribution=notice)
(HERE/'build/ntb-tests/checkpoint.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
