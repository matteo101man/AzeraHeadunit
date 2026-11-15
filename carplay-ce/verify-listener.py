"""Check current production listener build, native interoperability and ARM evidence."""
from pathlib import Path
import hashlib,json,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parent
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
subprocess.run([sys.executable,str(HERE/'verify-ip6.py')],check=True,stdout=subprocess.DEVNULL)
build_path=HERE/'build/ip6/build.json';native_path=HERE/'build/listener-tests/native-validation.json';arm_path=HERE/'build/listener-tests/arm-validation.json'
build=json.loads(build_path.read_text());native=json.loads(native_path.read_text());arm=json.loads(arm_path.read_text())
for proof in [build,native]:
 assert proof['passed']
 for n,h in proof['sourceSHA256'].items():assert sha(ROOT/n)==h,n
assert sha(Path(build['archive']))==build['archiveSHA256']
assert build['upstreamCommit']==native['lwipCommit']=='77dcd25a72509eb83f72b033d219b1d40cd8eb95'
assert native['realLinuxIPv6Stack'] and native['realLinuxTCPClients'] and native['stableBytesVerified'] and native['originalROMImportsVerified']
assert not native['CEWinsockIPv6Enabled'] and not native['postDispatchExceptions']
assert native['boot']['stoppedOnPrivateCompletion'] and not native['boot']['fatalReported']
assert native['boot']['romSha256']==native['boot']['originalROMSha256']==sha(ROOT/'analysis/firmware/original-os.nb0')=='3e71b7a72255a7688926314886c76b232c0c39ebaf514cd7c09866d6f996497c'
v=native['results'];assert v[:2]==[0x4c535a41,1] and all(v[i]==2 for i in [2,3,4,5,10,11,12,13,14,15])
assert all(v[i]==6 for i in [6,9,16,17]) and v[7]==v[8]==56220 and v[21]==1 and v[26]==0 and v[27]>0
linux=native['linuxPeer'];assert linux['error'] is None and not linux['clientErrors'] and linux['threadsClosed']
assert linux['connections']==linux['closed']==6 and linux['busyRejected']==linux['epochs']==2 and linux['sent']==linux['received']==56220
assert [i['ifname'] for i in linux['interfacesAfterStop']]==['lo']
assert arm['passed'] and arm['compiledARM'] and arm['cycles']==128 and arm['networkRestarts']==64 and len(arm['cases'])==4
assert arm['nativeListenerProofSHA256']==sha(native_path) and arm['nativeOutboundProofSHA256']==sha(HERE/'build/ip6-tests/native-validation.json')
assert arm['baselineARMProofSHA256']==sha(HERE/'build/ip6-tests/arm-validation.json')
assert arm['producerSHA256']==sha(HERE/'tests/validate_listener.py') and arm['baselineProducerSHA256']==sha(HERE/'tests/validate_ip6.py')
assert not native['USBTransportInThisProof'] and not native['physicalPhoneTested'] and not native['nativeCarPlaySessionEstablished']
report=dict(passed=True,producerSHA256=sha(Path(__file__)),backendBuildSHA256=sha(build_path),nativeProofSHA256=sha(native_path),armProofSHA256=sha(arm_path),nativeRun=native['run'],listeners=3,nativeConcurrentListeners=2,ARMConcurrentListeners=3,connectionSlots=4,nativeClientConnections=6,busyConnectionsRejected=2,bytesEachDirection=56220,nativeNetworkLifecycles=2,ARMPoolCycles=128,ARMNetworkRestarts=64,listenerClosePreservesAcceptedConnection=True,halfCloseEchoVerified=True,nativeCarPlaySessionEstablished=False,USBTransportInThisProof=False,physicalPhoneTested=False)
(HERE/'build/listener-tests/checkpoint.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
