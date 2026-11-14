"""Verify current bounded iAP2 link port against ARM and native reference evidence."""
from pathlib import Path
import hashlib,json
HERE=Path(__file__).resolve().parent;ROOT=HERE.parent;BUILD=HERE/'build/iap-tests'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
arm_path=BUILD/'arm-validation.json';native_path=BUILD/'native-validation.json';peer_path=BUILD/'peer-build.json'
arm=json.loads(arm_path.read_text());native=json.loads(native_path.read_text());peer=json.loads(peer_path.read_text())
for proof in [arm,native,peer]:
 assert proof['passed']
 for name,digest in proof['sourceSHA256'].items():assert sha(ROOT/name)==digest,'Stale proof: '+name
assert sha(BUILD/'iap-peer.exe')==peer['executableSHA256'] and peer['upstreamCommit']=='dc1a302909f754c86be7c3e56bf36871f6aa382b'
assert arm['compiledARM'] and arm['contextBytes']==168492 and arm['oracleActions']==1570 and arm['oracleSessionExchanges']==768 and arm['corruptionCases']==600 and len(arm['cases'])==9
assert native['stableBytesVerified'] and not native['postDispatchExceptions'] and native['referenceSourceUnmodified'] and native['originalROMImportsVerified']
assert native['boot']['stoppedOnPrivateCompletion'] and not native['boot']['fatalReported']
assert native['boot']['romSha256']==native['boot']['originalROMSha256']=='3e71b7a72255a7688926314886c76b232c0c39ebaf514cd7c09866d6f996497c'
v=native['results'];p=native['referencePeer'];assert v[5:7]==[10,7414] and v[7]>=1 and v[8]==0 and v[9]==168492 and v[18:21]==[6,3,1] and v[21]==0 and v[23]>=1
assert p['state']==3 and p['deliberatelyDroppedData']==p['deliberatelyDroppedAck']==1 and p['echoedSessions']==10
assert native['iAP2LinkNegotiatedWithReferencePeer'] and not native['USBTransportInThisProof'] and not native['controlSessionMessagesImplemented'] and not native['accessoryAuthenticationEstablished'] and not native['nativeCarPlaySessionEstablished']
report=dict(passed=True,producerSHA256=sha(Path(__file__)),armProofSHA256=sha(arm_path),nativeProofSHA256=sha(native_path),referencePeerBuildSHA256=sha(peer_path),nativeRun=native['run'],contextBytes=168492,maximumWirePacket=4096,maximumUnacknowledgedPackets=8,outputPackets=16,applicationEvents=8,oracleActions=1570,oracleExchanges=768,corruptionCases=600,nativeEchoedPayloads=10,nativeEchoedBytes=7414,nativeDroppedHandshakeAckRecovered=True,nativeDroppedDataRecovered=True,nativeFragmentationVerified=True,upstreamRustUnmodified=True,USBLinkIntegration=False,iAP2ControlMessagesImplemented=False,accessoryAuthenticationEstablished=False,nativeCarPlaySessionEstablished=False,physicalPhoneTested=False)
(BUILD/'checkpoint.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
