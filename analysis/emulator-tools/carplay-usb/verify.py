"""Verify the native enumeration/exposure evidence without claiming CarPlay."""
from pathlib import Path
import hashlib,json,re
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[2];TOOLS=HERE.parent
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
model_path=HERE/'build/validation.json';host_path=TOOLS/'carplay-host/build-validation.json'
model=json.loads(model_path.read_text());host=json.loads(host_path.read_text());assert model['passed'] and model['checks']==4410 and host['passed'] and host['otherHostsUnchanged']
for path,value in model['sourceSHA256'].items():assert sha(ROOT/path)==value,path
assert sha(TOOLS/'carplay-host/cerf.exe')==host['privateHostSHA256']
for path,value in host['inputSHA256'].items():assert sha(TOOLS/path)==value,path
proofs=[]
for name,reset,bulk in [('native-validation.json',False,False),('native-reset-validation.json',True,False),('native-bulk-exact-validation.json',False,True)]:
 path=HERE/'build'/name;p=json.loads(path.read_text());proofs.append(dict(path=str(path.relative_to(ROOT)),sha256=sha(path)))
 assert p['passed'] and p['exposeAndResetRequested']==reset and p['originalHCDDriverUsed'] and p['syntheticUSBDevice']
 assert p['bulkLoopbackRequested']==bulk and p['exactLengthBulkRequests']==bulk
 assert not p['shortFixCandidateHCDUsed'] and p['ROMBytesVerified'] and p['boot']['privateROMImage'] is None
 assert p['stableBytesVerified'] and p['normalHostsUnchanged'] and not p['privateExceptions'] and not p['postConnectExceptions']
 assert p['boot']['stoppedOnPrivateCompletion'] and not p['boot']['fatalReported'] and not p['nativeCarPlaySessionEstablished']
 for file,value in p['sourceSHA256'].items():assert sha(ROOT/file)==value,file
 assert all(p['results'][i]==1 for i in range(2,10)) and p['results'][14]==1
 a=p['attachResults'];assert a[3:10]==[1452,4783,32766,172,0,6,32766] and a[10:19]==[6,4,5,1,0,2,255,254,2]
 log='\n'.join(p['modelTrace']);assert 'synthetic SET_CONFIGURATION=6' in log
 if reset:
  assert a[2]>=2 and a[23:26]==[1,1,1] and a[26]>=1 and a[27]==1 and a[28]==1
  assert 'EP0 setup type=192 request=82 value=0 index=4 length=1' in log
  assert log.index('synthetic SET_CONFIGURATION=1')<log.index('synthetic CarPlay configs exposed')<log.index('synthetic SET_CONFIGURATION=6')
 if bulk:
  b=p['bulkResults'];assert b[:6]==[0x42555a41,1,0,0,0,12] and b[6:10]==[4096,0,0,4096]
  assert b[12]==0 and b[14]==20 and b[16:21]==[1,5,1,0,3] and b[22:]==[1,1]
  assert p['results'][15]==1 and 'loopback OUT' in log and 'loopback IN' in log and 'DMA complete' in log
# Keep the original-HCD defect visible; an expected diagnostic failure is not
# converted into a passing bulk feature claim.
negative_path=HERE/'build/native-bulk-validation.json';negative=json.loads(negative_path.read_text())
assert not negative['passed'] and negative['bulkLoopbackRequested'] and not negative['exactLengthBulkRequests']
assert negative['originalHCDDriverUsed'] and negative['stableBytesVerified'] and negative['normalHostsUnchanged']
assert negative['ROMBytesVerified'] and not negative['shortFixCandidateHCDUsed']
assert negative['boot']['stoppedOnPrivateCompletion'] and not negative['boot']['fatalReported']
assert not negative['privateExceptions'] and not negative['postConnectExceptions']
assert all(negative['results'][i]==1 for i in range(2,10)) and negative['results'][15]==0
b=negative['bulkResults'];assert b[2:10]==[0,0,0,0,1,0,5,0] and b[10:13]==[257,1,0] and b[16]==1 and b[23]==0
for file,value in negative['sourceSHA256'].items():assert sha(ROOT/file)==value,file
short_path=ROOT/'carplay-ce/build/hcd-short-fix/validation.json';short=json.loads(short_path.read_text())
assert short['passed'] and short['ARMInstructionCases']==1225 and short['originalOneByteContinuation']==1 and short['candidateOneByteContinuation']==0
assert short['RXDMAPolicyCases']==90 and short['RXDMAMode0PerPacket']
assert not short['nativeSessionTested'] and not short['physicalDeviceTested']
for file,value in short['sourceSHA256'].items():assert sha(ROOT/file)==value,file
fixed_path=HERE/'build/native-short-fix-validation.json';fixed=json.loads(fixed_path.read_text())
assert fixed['passed'] and fixed['shortFixCandidateHCDUsed'] and not fixed['originalHCDDriverUsed'] and fixed['ROMBytesVerified']
assert fixed['bulkLoopbackRequested'] and not fixed['exactLengthBulkRequests'] and fixed['boot']['privateROMImage']
assert fixed['boot']['romSha256']!=fixed['boot']['originalROMSha256'] and fixed['boot']['stoppedOnPrivateCompletion']
assert fixed['stableBytesVerified'] and fixed['normalHostsUnchanged'] and not fixed['boot']['fatalReported']
assert not fixed['privateExceptions'] and not fixed['postConnectExceptions'] and not fixed['nativeCarPlaySessionEstablished']
assert all(fixed['results'][i]==1 for i in range(2,10)) and fixed['results'][15]==1
b=fixed['bulkResults'];assert b[:6]==[0x42555a41,1,0,0,0,12] and b[6:10]==[4096,0,0,4096]
assert b[12]==0 and b[14]==20 and b[16:21]==[1,5,1,0,0] and b[22:]==[1,0]
for file,value in fixed['sourceSHA256'].items():assert sha(ROOT/file)==value,file
proofs.append(dict(path=str(fixed_path.relative_to(ROOT)),sha256=sha(fixed_path)))
ncm_arm_path=ROOT/'carplay-ce/build/ncm-tests/validation.json';ncm_arm=json.loads(ncm_arm_path.read_text())
assert ncm_arm['passed'] and ncm_arm['compiledARM'] and ncm_arm['layoutOracleCases']==600 and ncm_arm['oracleWireBytes']==625353 and ncm_arm['setupFailureStages']==7
for file,value in ncm_arm['sourceSHA256'].items():assert sha(ROOT/file)==value,file
ncm_path=HERE/'build/native-ncm-validation.json';ncm=json.loads(ncm_path.read_text())
assert ncm['passed'] and ncm['ncmRequested'] and ncm['shortFixCandidateHCDUsed'] and not ncm['originalHCDDriverUsed']
assert ncm['ROMBytesVerified'] and ncm['stableBytesVerified'] and ncm['normalHostsUnchanged']
assert ncm['boot']['stoppedOnPrivateCompletion'] and not ncm['boot']['fatalReported']
assert not ncm['privateExceptions'] and not ncm['postConnectExceptions'] and not ncm['nativeCarPlaySessionEstablished']
assert ncm['ncmResults']==[0x4e435a41,1,0,8,0,1,16384,32768,1514,2,3,1,0x86,5,1,11]
assert ncm['discoveryResults']==[0x44435a41,1,0,5,6,7,1,2,3,1,17,1514,4,0x87,0x86,5]
assert ncm['linkResults']==[0x4c4e5a41,1,0,0x0409,2,2,160,176,192,208,224,0,0,1,1,480000000,12000000,1,0,5,1,0,0,3,1,5,1,0,0,0,0,0]
b=ncm['bulkResults'];assert b[:10]==[0x42555a41,1,0,0,0,12,1514,0,0,1544]
assert b[12:]==[0,8,20,1,1,5,1,0,0,1,1,0]
assert all(ncm['results'][i]==1 for i in range(2,10)) and ncm['results'][15]==1
for file,value in ncm['sourceSHA256'].items():assert sha(ROOT/file)==value,file
log='\n'.join(ncm['modelTrace']);pos=log.index('synthetic SET_CONFIGURATION=6')
for event in [f'EP0 setup type=128 request=6 value={512+i} index=0 length=9' for i in range(6)]+['EP0 setup type=128 request=6 value=517 index=0 length=139']:
 pos=log.index(event,pos)+len(event)
for event in ['EP0 setup type=128 request=6 value=768 index=0 length=254','EP0 setup type=128 request=6 value=772 index=1033 length=254',
 'EP0 setup type=1 request=11 value=0 index=3 length=0','EP0 setup type=161 request=128 value=0 index=2 length=28',
 'EP0 setup type=33 request=138 value=0 index=2 length=0','EP0 setup type=33 request=132 value=0 index=2 length=0',
 'EP0 setup type=33 request=134 value=0 index=2 length=4','NCM input-size OUT data=16384',
 'NCM committed request=134 input=16384','EP0 setup type=1 request=11 value=1 index=3 length=0',
 'EP0 setup type=33 request=67 value=14 index=2 length=0','NCM synthetic link up']:
 pos=log.index(event,pos)+len(event)
assert re.search(r'loopback OUT local=[1-7] remote=5 bytes=',log[pos:]) and re.search(r'loopback IN local=[1-7] remote=6 bytes=',log[pos:])
assert len(re.findall(r'NCM interrupt IN local=[1-7] remote=7 bytes=8',log))==4
assert log.index('NCM synthetic link up')<log.index('NCM interrupt IN')<log.index('loopback OUT')<log.index('NCM synthetic link down')
proofs.append(dict(path=str(ncm_path.relative_to(ROOT)),sha256=sha(ncm_path)))
discovery_arm_path=ROOT/'carplay-ce/build/ncm-discovery-tests/validation.json';discovery_arm=json.loads(discovery_arm_path.read_text())
assert discovery_arm['passed'] and discovery_arm['compiledARM'] and discovery_arm['renumberedLayoutCases']==300 and discovery_arm['mutationCases']==600
for file,value in discovery_arm['sourceSHA256'].items():assert sha(ROOT/file)==value,file
link_arm_path=ROOT/'carplay-ce/build/ncm-link-tests/validation.json';link_arm=json.loads(link_arm_path.read_text())
irq_arm_path=ROOT/'carplay-ce/build/interrupt-tests/validation.json';irq_arm=json.loads(irq_arm_path.read_text())
assert link_arm['passed'] and link_arm['compiledARM'] and link_arm['macVectors']==400 and link_arm['notificationMutations']==600
assert irq_arm['passed'] and irq_arm['compiledARM'] and irq_arm['originalInterruptAPI']=='0xc0632a28' and irq_arm['contextBytes']==69884
for proof in [link_arm,irq_arm]:
 for file,value in proof['sourceSHA256'].items():assert sha(ROOT/file)==value,file
net_path=HERE/'build/native-ncm-ip-validation.json';net=json.loads(net_path.read_text())
net_arm_path=ROOT/'carplay-ce/build/net-ncm-arm/validation.json';net_arm=json.loads(net_arm_path.read_text())
assert net['passed'] and net['ncmIPRequested'] and net['shortFixCandidateHCDUsed'] and net['ROMBytesVerified']
assert net['stableBytesVerified'] and net['normalHostsUnchanged'] and net['boot']['stoppedOnPrivateCompletion'] and not net['boot']['fatalReported']
assert not net['privateExceptions'] and not net['postConnectExceptions'] and not net['nativeCarPlaySessionEstablished']
for proof in [net,net_arm]:
 for file,value in proof['sourceSHA256'].items():assert sha(ROOT/file)==value,file
assert net_arm['passed'] and net_arm['compiledARM'] and net_arm['invariants']==18 and net_arm['resultMask']==262143
v=net['netResults'];t=net['networkTransportResults'];assert v[:2]==[0x4e4e5a41,1] and all(v[i]==1 for i in [2,4,6,9,14,15,16,18,23,24,25,26,27,28,29,30,31])
assert v[10]==1472 and v[12:14]==[0,0] and v[20]==13 and t[:6]==[0x49505a41,1,0,0,16,13] and t[8:13]==[1,0,0,0,5]
trace='\n'.join(net['modelTrace']);assert 'synthetic USB connected' in trace and 'NCM network ARP reply' in trace
for size in [17,440,441,952,1000,1472]:assert len(re.findall('NCM network UDP reply bytes='+str(size)+r'\b',trace))==2
assert trace.count('NCM synthetic link up')==2 and trace.count('NCM synthetic link down')==1
proofs.append(dict(path=str(net_path.relative_to(ROOT)),sha256=sha(net_path)))
ip6_path=HERE/'build/native-ncm-ip6-validation.json';ip6=json.loads(ip6_path.read_text())
ip6_arm_path=ROOT/'carplay-ce/build/ip6-net-arm/validation.json';ip6_arm=json.loads(ip6_arm_path.read_text())
assert ip6['passed'] and ip6['ncmIPv6Requested'] and ip6['shortFixCandidateHCDUsed'] and ip6['ROMBytesVerified']
assert ip6['stableBytesVerified'] and ip6['normalHostsUnchanged'] and ip6['boot']['stoppedOnPrivateCompletion'] and not ip6['boot']['fatalReported']
assert not ip6['privateExceptions'] and not ip6['postConnectExceptions'] and not ip6['nativeCarPlaySessionEstablished']
for proof in [ip6,ip6_arm]:
 for file,value in proof['sourceSHA256'].items():assert sha(ROOT/file)==value,file
assert ip6_arm['passed'] and ip6_arm['compiledARM'] and ip6_arm['invariants']==19 and ip6_arm['resultMask']==524287
v=ip6['ipv6Results'];u=ip6['ipv6USBResults'];t=ip6['networkTransportResults'];linux=ip6['linuxPeer']
assert all(v[i]==1 for i in [2,3,4,5,7,8,9,12,13,14,15,16,18,21,22,23]) and v[6]==v[17]==3 and v[10]==v[11]==20000 and v[19]==v[20]==7777 and not v[26] and v[27]>0
assert all(u[i]==1 for i in [2,3,4,5,10,11,28,29,30,31]) and u[6]==2 and not u[9] and u[7]==t[4] and u[8]==t[5]
assert t[:4]==[0x49505a41,1,0,0] and t[8:13]==[1,0,0,0,5]
assert linux['error'] is None and linux['udpEchoes']==6 and linux['tcpConnections']==linux['tcpClosed']==2 and linux['tcpReceived']==linux['tcpEchoed']==27777 and linux['neighborSolicitations']>=2
assert [i['ifname'] for i in linux['interfacesAfterStop']]==['lo']
trace='\n'.join(ip6['modelTrace']);assert 'Ethernet to Linux' in trace and 'Ethernet from Linux' in trace and 'loopback OUT' in trace and 'loopback IN' in trace
assert trace.count('NCM synthetic link up')==2 and trace.count('NCM synthetic link down')==1
proofs.append(dict(path=str(ip6_path.relative_to(ROOT)),sha256=sha(ip6_path)))
iap_arm_path=ROOT/'carplay-ce/build/iap-usb-arm/validation.json';iap_arm=json.loads(iap_arm_path.read_text())
assert iap_arm['passed'] and iap_arm['compiledARM'] and iap_arm['invariants']==16 and iap_arm['resultMask']==65535
for file,value in iap_arm['sourceSHA256'].items():assert sha(ROOT/file)==value,file
iap_path=HERE/'build/native-iap-validation.json';iap=json.loads(iap_path.read_text())
assert iap['passed'] and iap['iAP2USBRequested'] and iap['USBTransportInThisProof'] and not iap['bulkLoopbackRequested']
assert iap['shortFixCandidateHCDUsed'] and iap['ROMBytesVerified'] and iap['stableBytesVerified'] and iap['normalHostsUnchanged']
assert iap['boot']['stoppedOnPrivateCompletion'] and not iap['boot']['fatalReported'] and not iap['privateExceptions'] and not iap['postConnectExceptions']
assert not iap['nativeCarPlaySessionEstablished'] and not iap['accessoryAuthenticationEstablished'] and not iap['controlSessionMessagesImplemented']
for file,value in iap['sourceSHA256'].items():assert sha(ROOT/file)==value,file
v=iap['iAP2USBResults'];peer=iap['referencePeer']
assert v[:2]==[0x32555a41,1] and all(v[i]==1 for i in [2,3,4,10,11,12,22]) and v[5:7]==[10,7414] and v[7]>=1 and v[8]==0 and v[9]==168492
assert v[13]==v[14]==v[21]==v[24]==v[25]==v[26]==v[31]==0 and v[15]==1 and v[18:21]==[6,3,1] and v[23]>=1
assert peer['state']==3 and peer['deliberatelyDroppedData']==peer['deliberatelyDroppedAck']==1 and peer['echoedSessions']==10
assert all(iap['results'][i]==1 for i in range(2,10)) and iap['results'][15]==1
trace='\n'.join(iap['modelTrace']);assert 'iAP2 to reference bytes=' in trace and 'iAP2 from reference bytes=' in trace and 'DMA complete' in trace
proofs.append(dict(path=str(iap_path.relative_to(ROOT)),sha256=sha(iap_path)))
csm_arm_path=ROOT/'carplay-ce/build/csm-iap-arm/validation.json';csm_arm=json.loads(csm_arm_path.read_text())
assert csm_arm['passed'] and csm_arm['compiledARM'] and csm_arm['invariants']==16 and csm_arm['resultMask']==65535
for file,value in csm_arm['sourceSHA256'].items():assert sha(ROOT/file)==value,file
csm_path=HERE/'build/native-csm-validation.json';csm=json.loads(csm_path.read_text())
assert csm['passed'] and csm['csmUSBRequested'] and csm['USBTransportInThisProof'] and csm['controlSessionMessagesImplemented']
assert csm['shortFixCandidateHCDUsed'] and csm['ROMBytesVerified'] and csm['stableBytesVerified'] and csm['normalHostsUnchanged'] and not csm['bulkLoopbackRequested']
assert csm['boot']['stoppedOnPrivateCompletion'] and not csm['boot']['fatalReported'] and not csm['privateExceptions'] and not csm['postConnectExceptions']
assert csm['fixtureAuthenticationOnly'] and not csm['realCredentialsUsed'] and not csm['accessoryAuthenticationEstablished'] and not csm['nativeCarPlaySessionEstablished']
for file,value in csm['sourceSHA256'].items():assert sha(ROOT/file)==value,file
v=csm['csmUSBResults'];peer=csm['referencePeer']
assert v[:4]==[0x33555a41,1,0,0] and all(v[i]==1 for i in [4,5,6,7,8,9,10,21,22,23,30,31]) and v[11:18]==[2,6,3,6322,4,3,1090]
assert v[18]>=1 and v[19]>=1 and v[20]==v[24]==v[25]==v[26]==v[27]==0 and v[28:30]==[1,28772]
assert peer['state']==3 and all(peer[name]==1 for name in ['deliberatelyDroppedData','deliberatelyDroppedAck','identifications','certificates','responses']) and peer['certificateBytes']==6000 and peer['otherEchoes']==3 and peer['fixtureAuthenticationOnly']
assert all(csm['results'][i]==1 for i in range(2,10)) and csm['results'][15]==1
trace='\n'.join(csm['modelTrace']);assert 'iAP2 to reference bytes=512' in trace and 'iAP2 from reference bytes=' in trace and 'DMA complete' in trace
proofs.append(dict(path=str(csm_path.relative_to(ROOT)),sha256=sha(csm_path)))
receiver_arm_path=ROOT/'carplay-ce/build/receiver-control-arm/validation.json';receiver_arm=json.loads(receiver_arm_path.read_text())
assert receiver_arm['passed'] and receiver_arm['compiledARM'] and receiver_arm['invariants']==17 and receiver_arm['resultMask']==131071
for file,value in receiver_arm['sourceSHA256'].items():assert sha(ROOT/file)==value,file
receiver_proofs=[]
for variant,name in enumerate(['native-receiver-validation.json','native-receiver-provider-fail-validation.json','native-receiver-network-fail-validation.json']):
 path=HERE/'build'/name;p=json.loads(path.read_text())
 assert p['passed'] and p['combinedReceiverRequested'] and p['expectedTerminalFailure']==variant and p['USBAndProviderCombined'] and not p['providerEthernetOverUSB']
 assert p['shortFixCandidateHCDUsed'] and p['ROMBytesVerified'] and p['stableBytesVerified'] and p['normalHostsUnchanged'] and not p['bulkLoopbackRequested']
 assert p['boot']['stoppedOnPrivateCompletion'] and not p['boot']['fatalReported'] and not p['privateExceptions'] and not p['postConnectExceptions']
 assert not p['realCredentialsUsed'] and not p['accessoryAuthenticationEstablished'] and not p['nativeCarPlaySessionEstablished']
 for file,value in p['sourceSHA256'].items():assert sha(ROOT/file)==value,file
 v=p['receiverResults'];cs=p['receiverCSMResults'];phone=p['referencePeer'];mf=p['providerReference'];net=p['providerTCPPeer']
 assert v[:3]==[0x52555a41,1,variant] and v[3:9]==[1,1,0,0,0,0] and v[10]>0 and all(v[i]==1 for i in [15,16,17,18,19,22,30,31]) and v[20]==v[21]==v[27]==0
 assert cs[20]==cs[24]==cs[25]==cs[26]==0 and not net['error'] and [i['ifname'] for i in net['interfacesAfterStop']]==['lo']
 assert phone['state']==3 and phone['deliberatelyDroppedAck']==1 and phone['fixtureAuthenticationOnly'] and mf['fixtureOnly']
 assert all(p['results'][i]==1 for i in range(2,10)) and p['results'][15]==1
 if variant==0:
  assert p['fixtureAuthenticationSucceeded'] and v[9]==0 and v[11:13]==[2,2] and v[23:27]==[1,1,3,1090] and v[28]==0 and cs[11:18]==[2,6,3,6322,4,3,1090] and cs[18]>=1 and cs[19]>=1
  assert net['tcpConnections']==net['tcpClosed']==net['requests']==2 and net['tcpReceived']==132 and net['tcpSent']==6134
  assert mf['requests']==2 and mf['certificates']==mf['signatures']==1 and mf['failures']==mf['protocolQueries']==0 and mf['requestBytes']==132 and mf['responseBytes']==6134
  assert phone['identifications']==phone['certificates']==phone['responses']==1 and phone['otherEchoes']==3 and phone['deliberatelyDroppedData']==1
 else:
  assert not p['fixtureAuthenticationSucceeded'] and v[9]==4 and v[11:13]==[1,0] and v[24]==v[25]==0
  count=1 if variant==1 else 0
  assert net['tcpConnections']==net['tcpClosed']==net['requests']==count and net['tcpReceived']==count and net['tcpSent']==3*count
  assert mf['requests']==mf['certificates']==mf['failures']==count and mf['signatures']==0 and mf['requestBytes']==count and mf['responseBytes']==3*count
  assert phone['certificates']==phone['responses']==phone['otherEchoes']==0
  assert v[13]==5 if variant==1 else v[29]==1
 receiver_proofs.append(dict(path=str(path.relative_to(ROOT)),sha256=sha(path)))
proofs.extend(receiver_proofs)
report=dict(passed=True,originalCEROMHCDEnumerationTested=True,syntheticUSBPeer=True,actualCEExposureControlTransferTested=True,
 controlledResetAndReattachTested=True,activeConfiguration6NativeCacheVerified=True,disconnectNotificationTested=True,
 unexpectedDetachWithPendingTransfersTested=False,bulkHCDTransferTested=True,bulkScope='Original HCD: known-length synthetic transfers. Candidate HCD: same 12 payloads with 32768-byte receive capacity and natural short/ZLP termination, plus timeout/recovery.',
 originalShortReadFailureReproduced=True,originalShortReadFailureProofSHA256=sha(negative_path),
 shortReadFixARMFragmentTested=True,shortReadFixNativeBootTested=True,candidateRXDMAPolicy='Mode0 per packet',physicalThroughputMeasured=False,mode1ShortDMAAcceptanceTested=False,
 NCMClassNegotiationTested=True,NCMNTB16NativeLoopbackTested=True,NCMNegotiatedLayoutARMOracleTested=True,ncmARMProofSHA256=sha(ncm_arm_path),
 NCMIPBridgeImplemented=True,nativeNCMIPOverUSBTested=True,NCMIPWithActualPhoneTested=False,phoneIPConfigurationImplemented=False,
 NCMIPUDPExchanges=12,NCMIPARMProofSHA256=sha(net_arm_path),NCMIPProofSHA256=sha(net_path),
 NCMIPv6OverUSBVerified=True,NCMIPv6AgainstRealLinuxTCP=True,NCMIPv6UDPExchanges=6,NCMIPv6TCPSessions=2,NCMIPv6TCPPayloadBytes=27777,
 NCMIPv6LinkRecoveryVerified=True,NCMIPv6ProofSHA256=sha(ip6_path),NCMIPv6MailboxARMProofSHA256=sha(ip6_arm_path),
 productionNCMDescriptorDiscoveryImplemented=True,NCMDescriptorDiscoveryNativeTested=True,NCMUnionRelationshipValidated=True,
 ambiguousNCMFunctionsAutoSelected=False,wholeDeviceOwnershipImplemented=False,ncmDiscoveryARMProofSHA256=sha(discovery_arm_path),iAP2SessionEstablished=False,iAP2LinkOverUSBVerified=True,iAP2ReferenceEngineUnmodified=True,iAP2USBEchoes=10,iAP2USBPayloadBytes=7414,iAP2USBProofSHA256=sha(iap_path),iAP2USBARMProofSHA256=sha(iap_arm_path),
 MACAddressRetrievalNativeTested=True,NCMInterruptNotificationsNativeTested=True,fragmentedNotificationsNativeTested=True,notificationSilenceMeansDisconnected=False,
 reportedSpeedsAreSynthetic=True,notificationARMProofSHA256=sha(link_arm_path),interruptARMProofSHA256=sha(irq_arm_path),
 combinedReceiverUSBProviderVerified=True,combinedReceiverExpectedFailuresVerified=2,combinedReceiverProviderEthernetOverUSB=False,receiverCoordinatorARMProofSHA256=sha(receiver_arm_path),combinedReceiverProofs=receiver_proofs,CSMControlOverUSBVerified=True,CSMReferenceEnginesUnmodified=True,CSMOtherSessionsPreserved=True,CSMFixtureCertificateBytes=6000,CSMUSBProofSHA256=sha(csm_path),CSMAdapterARMProofSHA256=sha(csm_arm_path),realCredentialsUsed=False,accessoryAuthenticationEstablished=False,nativeCarPlaySessionEstablished=False,normalAppIntegrated=False,physicalPhoneTested=False,proofs=proofs,
 modelProofSHA256=sha(model_path),hostProofSHA256=sha(host_path),shortFixProofSHA256=sha(short_path),producerSHA256=sha(Path(__file__)))
(HERE/'build/checkpoint.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
