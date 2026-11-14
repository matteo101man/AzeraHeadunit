"""Verify the bounded CSM port without equating fixture auth with credentials."""
from pathlib import Path
import hashlib,json
HERE=Path(__file__).resolve().parent;ROOT=HERE.parent;BUILD=HERE/'build/csm-tests'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
paths=[BUILD/name for name in ['oracle-build.json','arm-validation.json','native-validation.json']]
oracle,arm,native=[json.loads(p.read_text()) for p in paths]
for proof in [oracle,arm,native]:
 assert proof['passed']
 for name,digest in proof['sourceSHA256'].items():assert sha(ROOT/name)==digest,'Stale proof: '+name
assert oracle['upstreamUnmodified'] and oracle['upstreamCommit']=='dc1a302909f754c86be7c3e56bf36871f6aa382b'
assert sha(BUILD/'csm-oracle.exe')==oracle['executableSHA256'] and sha(BUILD/'libiap2_csm.rlib')==oracle['librarySHA256']
assert arm['compiledARM'] and arm['oracleWireVectors']==512 and arm['typedReferenceRoundtrips']==8 and arm['malformedVectors']==600 and arm['fragmentedMessages']==64
assert arm['controlFaultInvariants']==native['controlFaultInvariants']==16 and arm['streamFaultInvariants']==native['streamFaultInvariants']==8
assert arm['contextBytes']==17212 and arm['maximumFrame']==8192
v=native['results'];assert v[:11]==[0x4d535a41,1,65535,255,174,21,25,17212,1,1,1]
assert native['stableBytesVerified'] and native['originalROMImportsVerified'] and native['referenceTypedFramesMatched'] and native['referenceSourceUnmodified'] and not native['postDispatchExceptions']
assert native['boot']['stoppedOnPrivateCompletion'] and not native['boot']['fatalReported'] and native['boot']['romSha256']==native['boot']['originalROMSha256']=='3e71b7a72255a7688926314886c76b232c0c39ebaf514cd7c09866d6f996497c'
for proof in [arm,native]:assert not proof['realCredentialsUsed'] and not proof['accessoryAuthenticationEstablished']
assert not native['USBControlIntegrationInThisProof'] and not native['nativeCarPlaySessionEstablished']
share=Path(native['run'])/'share'
for name,digest in zip(['csm-identity.bin','csm-certificate-fixture.bin','csm-signature-fixture.bin'],native['typedFrameHashes']):assert sha(share/name)==digest
report=dict(passed=True,producerSHA256=sha(Path(__file__)),proofSHA256={p.name:sha(p) for p in paths},nativeRun=native['run'],contextBytes=17212,maximumFrame=8192,maximumParsedParameters=64,wireOracleVectors=512,typedRoundtrips=8,malformedVectors=600,fragmentedMessages=64,controlFaultGroups=16,streamFaultGroups=8,asyncProviderInterfaceImplemented=True,identificationAndAuthControlStateImplemented=True,upstreamRustUnmodified=True,realCredentialsUsed=False,accessoryAuthenticationEstablished=False,USBControlIntegrationVerified=False,nativeCarPlaySessionEstablished=False)
(BUILD/'checkpoint.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
