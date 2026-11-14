"""Verify native provider transport/control integration without claiming MFi keys."""
from pathlib import Path
import hashlib,json
HERE=Path(__file__).resolve().parent;ROOT=HERE.parent;BUILD=HERE/'build/mfi-tests'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
paths=[BUILD/'reference-build.json',BUILD/'arm-validation.json',HERE/'build/mfi-control-arm/validation.json',BUILD/'native-validation.json']
reference,arm,control,native=[json.loads(p.read_text()) for p in paths]
for proof in [reference,arm,control,native]:
 assert proof['passed']
 for name,digest in proof['sourceSHA256'].items():assert sha(ROOT/name)==digest,'Stale proof: '+name
assert reference['upstreamCommit']=='dc1a302909f754c86be7c3e56bf36871f6aa382b' and reference['upstreamHandlerUnmodified'] and reference['fixtureCoprocessor']
assert sha(BUILD/'mfi-reference.exe')==reference['executableSHA256']
assert arm['compiledARM'] and arm['invariants']==16 and arm['resultMask']==65535 and arm['referenceExchanges']==258 and arm['upstreamHandlerUnmodified']
assert control['compiledARM'] and control['invariants']==16 and control['resultMask']==65535
v=native['results'];assert v[:12]==[0x464d5a41,1,1,1,0,0,4,1,6000,128,5,5] and all(v[i]==1 for i in [12,13,16,17,18,21,22,27,28,29,30])
assert v[14:16]==[269,12275] and v[19]==0 and v[20]==7 and v[23]==2 and v[26]>0 and v[31]==8408
linux=native['linuxPeer'];rust=native['referencePeer']
assert linux['error'] is None and linux['tcpConnections']==linux['tcpClosed']==linux['requests']==6 and linux['tcpReceived']==269 and linux['tcpSent']==12275
assert [i['ifname'] for i in linux['interfacesAfterStop']]==['lo'] and linux['providerHandlerInRust']
assert rust['requests']==6 and rust['certificates']==rust['signatures']==2 and rust['failures']==rust['protocolQueries']==1 and rust['requestBytes']==269 and rust['responseBytes']==12275 and rust['fixtureOnly']
assert native['stableBytesVerified'] and not native['postDispatchExceptions'] and native['originalROMImportsVerified'] and native['realLinuxTCPPeer'] and native['referenceProviderHandlerUnmodified'] and native['CSMProviderIntegrationInThisProof']
assert native['boot']['stoppedOnPrivateCompletion'] and not native['boot']['fatalReported'] and native['boot']['romSha256']==native['boot']['originalROMSha256']=='3e71b7a72255a7688926314886c76b232c0c39ebaf514cd7c09866d6f996497c'
for proof in [reference,arm,native]:assert not proof['realCredentialsUsed']
assert native['fixtureCoprocessor'] and not native['accessoryAuthenticationEstablished'] and not native['USBTransportInThisProof'] and not native['nativeCarPlaySessionEstablished']
report=dict(passed=True,producerSHA256=sha(Path(__file__)),proofSHA256={str(p.relative_to(HERE)):sha(p) for p in paths},nativeRun=native['run'],clientContextBytes=8408,maximumProviderBody=8182,requestResponseOracleCases=258,clientFaultGroups=16,controlAdapterFaultGroups=16,nativeTCPConnections=6,nativeTCPConnectionsClosed=6,nativeRequestBytes=269,nativeResponseBytes=12275,nativeCSMProviderJobs=2,providerBackendOverNativeTCPVerified=True,CSMProviderIntegrationVerified=True,remoteFailureWithoutRetryVerified=True,upstreamHandlerUnmodified=True,fixtureCoprocessor=True,realCredentialsUsed=False,USBProviderIntegrationVerified=False,accessoryAuthenticationEstablished=False,nativeCarPlaySessionEstablished=False)
(BUILD/'checkpoint.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
