"""Verify current source, ARM bounds tests and actual CE NDIS/IP proof together."""
from pathlib import Path
import hashlib,json
HERE=Path(__file__).resolve().parent;ROOT=HERE.parent
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
arm_path=HERE/'build/net-arm/validation.json';native_path=HERE/'build/net-tests/native-validation.json'
arm=json.loads(arm_path.read_text());native=json.loads(native_path.read_text())
for proof in [arm,native]:
 assert proof['passed']
 for name,digest in proof['sourceSHA256'].items():assert sha(ROOT/name)==digest,'Stale proof: '+name
assert len(arm['cases'])==4 and arm['compiledARM']
assert native['realNDIS'] and native['realTCPIP'] and native['syntheticEthernetPeer']
assert not native['USBTransportIntegrated'] and not native['nativeCarPlaySessionEstablished'] and not native['normalAppIntegrated']
assert not native['privateExceptions'] and native['stableBytesVerified']
boot=native['boot'];assert boot['stoppedOnPrivateCompletion'] and not boot['fatalReported'] and not boot['stoppedAfterDeadline']
assert boot['romSha256']==boot['originalROMSha256']=='3e71b7a72255a7688926314886c76b232c0c39ebaf514cd7c09866d6f996497c'
v=native['results'];assert all(v[i]==1 for i in [2,4,6,9,14,15,16,18,23,24,25,26]) and v[13]>=2 and v[20]>=3
normal=ROOT/'usb-sky-menu/GMarket-replacement-v1-candidate/GMarket.exe';meta=json.loads((normal.parent/'build-validation.json').read_text());assert sha(normal)==meta['sha256']
report=dict(passed=True,producerSHA256=sha(Path(__file__)),armProofSHA256=sha(arm_path),nativeProofSHA256=sha(native_path),nativeRun=native['run'],queueBytes=48728,slotsPerDirection=16,maximumEthernetFrame=1514,
 realCENDIS4=True,realCETCPIP=True,syntheticARPAndUDPPeer=True,UDPExchanges=v[13],linkDownUpAndRecoveryVerified=True,joinedHaltAndPrivateRegistryRemoval=True,
 normalExecutableSHA256=sha(normal),USBTransportIntegrated=False,physicalPhoneTested=False,nativeCarPlaySessionEstablished=False,wholeHeadunitReplacementComplete=False)
(HERE/'build/net-tests/checkpoint.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
