"""Pin original-ROM capability, current IPv6 backend and native/ARM evidence."""
from pathlib import Path
import hashlib,json
HERE=Path(__file__).resolve().parent;ROOT=HERE.parent
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
cap_path=HERE/'build/ipv6-capability/validation.json';build_path=HERE/'build/ip6/build.json';native_path=HERE/'build/ip6-tests/native-validation.json';arm_path=HERE/'build/ip6-tests/arm-validation.json'
cap=json.loads(cap_path.read_text());build=json.loads(build_path.read_text());native=json.loads(native_path.read_text());arm=json.loads(arm_path.read_text())
for proof in [cap,build,native]:
 assert proof['passed']
 for name,digest in proof['sourceSHA256'].items():assert sha(ROOT/name)==digest,'Stale proof: '+name
assert cap['ipv4UDPSocket'] and not cap['ipv6UDPSocket'] and not cap['ipv6TCPSocket'] and cap['results'][7]==cap['results'][9]==10047
assert not cap['registryModified'] and not cap['postDispatchExceptions']
assert build['upstreamCommit']==native['lwipCommit']=='77dcd25a72509eb83f72b033d219b1d40cd8eb95' and build['lwipVersion']=='2.2.1'
assert build['archiveSHA256']==sha(Path(build['archive']))
assert build['compiledARM'] and build['IPv6'] and build['TCP'] and build['UDP'] and build['NO_SYS'] and not build['OSSocketShim']
assert native['realLinuxIPv6Stack'] and native['realLinuxTCPPeer'] and not native['CEWinsockIPv6Enabled'] and not native['USBTransportInThisProof']
assert native['stableBytesVerified'] and not native['postDispatchExceptions'] and native['originalROMImportsVerified']
assert native['boot']['stoppedOnPrivateCompletion'] and not native['boot']['fatalReported']
assert native['boot']['romSha256']==native['boot']['originalROMSha256']=='3e71b7a72255a7688926314886c76b232c0c39ebaf514cd7c09866d6f996497c'
v=native['results'];assert v[6]==v[17]==3 and v[10]==v[11]==20000 and v[19]==v[20]==7777 and v[26]==0 and v[27]>0
linux=native['linuxPeer'];assert linux['error'] is None and linux['udpEchoes']==6 and linux['tcpConnections']==linux['tcpClosed']==2 and linux['tcpReceived']==linux['tcpEchoed']==27777 and linux['neighborSolicitations']>=2
assert [i['ifname'] for i in linux['interfacesAfterStop']]==['lo']
assert arm['passed'] and arm['compiledARM'] and len(arm['cases'])==4 and arm['nativeProofSHA256']==sha(native_path) and arm['producerSHA256']==sha(HERE/'tests/validate_ip6.py')
elf=Path(native['run'])/'build/collector.elf';assert arm['ELFSHA256']==sha(elf)
report=dict(passed=True,producerSHA256=sha(Path(__file__)),capabilityProofSHA256=sha(cap_path),backendBuildSHA256=sha(build_path),nativeProofSHA256=sha(native_path),armProofSHA256=sha(arm_path),nativeRun=native['run'],ROMWinsockIPv6Supported=False,receiverIPv6TCPUDPBackendImplemented=True,nativeCEAgainstLinuxIPv6Verified=True,UDPExchanges=6,TCPSessions=2,TCPPayloadBytes=27777,EUI64AndDADVerified=True,restartAndCleanupVerified=True,probeBytes=native['probeBytes'],probeDataVirtualBytes=native['probeDataVirtualBytes'],USBIPv6TransportIntegrated=False,iAP2SessionEstablished=False,nativeCarPlaySessionEstablished=False,physicalPhoneTested=False)
(HERE/'build/ip6-tests/checkpoint.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
