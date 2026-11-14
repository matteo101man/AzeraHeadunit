"""Verify native USB enrollment, CE trust reloads and encrypted control."""
from pathlib import Path
import hashlib,ipaddress,json,plistlib,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parent;BUILD=HERE/'build/enrollment-owner-tests'
sys.path.insert(0,str(HERE/'tests'))
from info_native_vectors import PROFILE
from pair_setup_vectors import vectors,decode,public,hkdf
from cryptography.hazmat.primitives.asymmetric import ed25519,x25519
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
path=BUILD/'native-validation.json';proof=json.loads(path.read_text());assert proof['passed']
for name,digest in proof['sourceSHA256'].items():assert sha(ROOT/name)==digest,'Stale native evidence: '+name
assert proof['stableBytesVerified'] and proof['originalROMImportsVerified'] and not proof['postDispatchExceptions']
assert proof['productionOwnerAndReceiverCombined'] and proof['USBProtocolEpochs']==3 and proof['providerEthernetOverUSB']
assert proof['nativeStartMessageAndAdvertisedEndpointVerified'] and proof['projectionEthernetOverUSB'] and not proof['guestDirectEthernetFileIO']
arm_proofs={}
for name,groups,key in [('session-listener-tests',14,'groups'),('session-route-tests',18,'groups'),('session-control-tests',14,'groups'),('csm-iap-arm',16,'invariants'),('receiver-control-arm',17,'invariants'),('ip6-net-arm',19,'invariants'),('net-ncm-arm',18,'invariants'),('control-channel-tests',14,'groups'),('control-channel-ip6-tests',11,'groups'),('pair-verify-tests',8,'groups'),('control-cipher-tests',14,'groups'),('receiver-info-tests',128,'receiverInfoComparisons')]:
 p=HERE/'build'/name/'validation.json';j=json.loads(p.read_text());assert j['passed'] and j['compiledARM'] and j[key]==groups
 for n,h in j['sourceSHA256'].items():assert sha(ROOT/n)==h,n
 arm_proofs[name]=sha(p)
subprocess.run([sys.executable,str(HERE/'verify-enrollment-channel.py')],check=True,stdout=subprocess.DEVNULL)
for flag in ['accessoryAuthenticationEstablished','nativeCarPlaySessionEstablished','normalAppIntegrated','physicalPhoneTested']:assert not proof[flag]
fixture=Path(proof['run']);share=fixture/'share'
assert len(proof['ready'])==len(proof['closed'])==len(proof['networkRecords'])==3
assert proof['nativeRTSPRequests']==24 and proof['receiverInfoResponses']==3 and not proof['unimplementedMediaAdvertised']
assert proof['nativePairVerifyHandshakes']==3 and proof['encryptedRTSPRequests']==9 and proof['nativeUSBEncryptedControlTested']
assert proof['nativeUSBEnrollmentTested'] and proof['nativeEnrollments']==1 and proof['storeReloadsOnReconnect']==2 and proof['storeExpectedBytesMatched']
assert proof['receiverAppPolicyIntegrated'] and proof['appEnrollmentCommandAcknowledged'] and not proof['normalAppUIAndUSBTogetherTested']
app_path=HERE/'build/app-channel-tests/validation.json';app=json.loads(app_path.read_text())
assert app['passed'] and app['compiledARM'] and app['groups']==9 and app['policyEnrollmentHookIntegrated'] and app['trustedReconnectWithoutPair']
for name,digest in app['sourceSHA256'].items():assert sha(ROOT/name)==digest,'Stale app hook evidence: '+name
assert sha(app_path.parent/'harness.elf')==app['armSHA256']
assert sha(app_path.parent/'wire.bin')==app['wireSHA256'] and (app_path.parent/'wire.bin').read_bytes()==(HERE/'build/enrollment-channel-tests/wire.bin').read_bytes()
assert proof['malformedAppCommandDidNotStopUSB'] and proof['results'][20]==1
assert proof['results'][19]==1 and len(proof['appPolicyRecords'])==3
for epoch,record in enumerate(proof['appPolicyRecords'],1):
 assert record==list(struct.unpack('<32I',(share/f'app-policy-{epoch}.bin').read_bytes()))
 mask=28 if epoch==1 else 24
 assert record[:4]==[0x50415a41,1,epoch,1] and record[4]&mask==mask
 assert record[5:12]==[1,2 if epoch==1 else 0,0,1,1,1,1] and not any(record[12:])

vm=json.loads((share/'enrollment-vectors.json').read_text());assert vm==proof['vectors'] and vm['requests']==24 and vm['requestBytes']==2369 and vm['responseBytes']==3928 and vm['setupMessages']==3 and vm['encryptedRequests']==9
expected_body=(share/'info-expected-body.bin').read_bytes()
assert len(expected_body)==281 and plistlib.loads(expected_body)==PROFILE
assert PROFILE['features']==0 and PROFILE['displays']==PROFILE['hidDevices']==PROFILE['bluetoothIDs']==[]
assert 'audioFormats' not in PROFILE and 'supportsHEVC' not in PROFILE
def raw(name,count=32):return list(struct.unpack('<'+'I'*count,(share/name).read_bytes()))
assert raw('receiver-owner-info.bin')==proof['results'] and raw('receiver-final.bin')==proof['final']
assert proof['results'][:2]==[0x4e575a41,1] and all(v==1 for v in proof['results'][2:15]) and not any(proof['results'][15:19]) and proof['results'][19:21]==[1,1] and not any(proof['results'][21:])
assert proof['final'][:7]==[0x46575a41,1,3,1,1,1,1]
for epoch,(ready,closed) in enumerate(zip(proof['ready'],proof['closed']),1):
 assert raw(f'receiver-ready-{epoch}.bin')==ready and raw(f'receiver-closed-{epoch}.bin')==closed
 record=raw(f'composite-network-{epoch}.bin');assert record==proof['networkRecords'][epoch-1]
 assert record[:10]==[0x4e535a41,1,epoch,7,1,1,0x86,5,0x87,3] and all(record[i]>0 for i in [10,11,12,13]) and record[14:19]==[1,1,0,0,2]
 n=10 if epoch==1 else 7;enrolled=int(epoch==1);assert record[19:26]==[n,n,1,1,1,1,1] and record[26:]==[enrolled,2,1,2 if enrolled else 0,enrolled,enrolled]
 assert ready[:14]==[0x52575a41,1,epoch,1,2,1,1,1,3,1090,7,4,6420,5]
 assert ready[14]>=1 and ready[15]>=1 and ready[16:19]==[0,131,131] and ready[19]>0 and ready[20:23]==[1,1,1]
 assert ready[23:]==[1,1,1,1301 if epoch==1 else 534,1912 if epoch==1 else 1008,1,1,1,epoch]
 assert closed[:7]==[0x43575a41,1,epoch,6,1,2,1] and all(v==1 for v in closed[7:20]) and closed[20:]==[0,6,1,1,0,1,1,1,1,1,1,1]
 assert raw(f'receiver-peer-ready-{epoch}.bin',3)==[0x50575a41,1,epoch]
 assert raw(f'projection-client-done-{epoch}.bin',3)==[0x53435a41,1,epoch]
 endpoint=json.loads((share/f'session-endpoint-{epoch}.json').read_text());assert endpoint['epoch']==epoch and endpoint['port']==7000 and endpoint['requestBytes']==98 and ipaddress.IPv6Address(endpoint['address'])==ipaddress.IPv6Address('fe80::a0:b0ff:fec0:d0e0')
 responses=(share/f'channel-wire-{epoch}.bin').read_bytes()
 assert responses==(share/f'channel-wire-expected-{epoch}.bin').read_bytes() and len(responses)==(1912 if epoch==1 else 1008)
 plain=(share/f'channel-plaintext-{epoch}.bin').read_bytes()
 assert plain==b''.join((share/f'channel-expected-{epoch}-{i}.bin').read_bytes() for i in range(1,n+1))
 body=(share/f'info-body-{epoch}.bin').read_bytes()
 assert body==expected_body and plistlib.loads(body)==PROFILE
 info_seq=8 if epoch==1 else 5;info_response=(share/f'channel-expected-{epoch}-{info_seq}.bin').read_bytes()
 header,wire_body=info_response.split(b'\r\n\r\n',1)
 assert wire_body==body and b'Content-Type: application/x-apple-binary-plist' in header and ('CSeq: '+str(info_seq)).encode() in header
peer=json.loads((share/'receiver-peers-result.json').read_text());assert peer==proof['peers'] and peer['passed'] and peer['error'] is None and peer['processesClosed'] and peer['fixtureOnly'] and peer['upstreamProtocolEnginesUnmodified']
assert len(peer['sessions'])==3 and len(peer['cutovers'])==2
for epoch,session in enumerate(peer['sessions'],1):
 assert session==json.loads((share/f'receiver-reference-session-{epoch}.json').read_text())
 assert session['state']==3 and all(session[k]==1 for k in ['deliberatelyDroppedAck','deliberatelyDroppedData','identifications','certificates','responses','sessionStarts']) and session['certificateBytes']==6000 and session['otherEchoes']==3 and session['fixtureAuthenticationOnly']
 if epoch<3:
  cutover=peer['cutovers'][epoch-1];assert cutover['epoch']==epoch+1 and cutover['txStart']==session['txPacketsFromCE'] and cutover['rxStart']==session['rxFragmentsToCE'] and cutover['oldTxDiscarded']==cutover['oldRxDiscarded']==0
provider=peer['provider'];linux=peer['linux']
assert provider['requests']==6 and provider['certificates']==provider['signatures']==3 and provider['failures']==provider['protocolQueries']==0 and provider['requestBytes']==396 and provider['responseBytes']==18402 and provider['fixtureOnly']
assert linux['error'] is None and linux['tcpConnections']==linux['tcpClosed']==linux['requests']==6 and linux['tcpReceived']==396 and linux['tcpSent']==18402 and linux['providerHandlerInRust']
assert [i['ifname'] for i in linux['interfacesAfterStop']]==['lo']
assert linux['endpointThreadClosed'] and not linux['endpointErrors'] and linux['endpointClients']==dict(connections=3,closed=3,sent=2369,received=3928,epochs=[1,2,3],requests=24,options=6,unauthorized=3,statuses=[200,470,200,200,200,200,200,200,500,200]+[200,470,200,200,200,500,200]*2,receiverInfo=3,pairMessages=6,pairVerified=3,encryptedRequests=9,unavailableMedia=3,setupMessages=3,enrollments=1,setupSRPVerified=1,setupSignaturesVerified=1)
lines=(fixture/'boot.log').read_text(errors='replace').splitlines();start=next(i for i,s in enumerate(lines) if 'Azera legacy autorun queued entry=0' in s)
assert not any("Exception '" in s for s in lines[start:])
assert any('control seq=1 verb=11' in s for s in lines) and any('Ethernet to Linux bytes=' in s for s in lines) and any('Ethernet from Linux bytes=' in s for s in lines)
guest_source=(fixture/'dll/collector.c').read_text();assert 'v6-tx-' not in guest_source and 'v6-rx-' not in guest_source and 'channel-controller-key.bin' not in guest_source
boot=proof['boot'];rom=json.loads((HERE/'build/hcd-abort-fix/build.json').read_text());assert boot['stoppedOnPrivateCompletion'] and not boot['fatalReported'] and boot['romSha256']==rom['privateROM_SHA256']
assert boot['originalROMSha256']==sha(ROOT/'analysis/firmware/original-os.nb0')
tools=ROOT/'analysis/emulator-tools';host=json.loads((tools/'carplay-composite-host/build-validation.json').read_text())
for name,p in {'normal':'cerf-source/build/Release/Win32/cerf.exe','microphone':'microphone-host/cerf.exe','radio':'radio-host/cerf.exe','brightness':'brightness-host/cerf.exe','vehicle':'vehicle-host/cerf.exe','carplay':'carplay-host/cerf.exe'}.items():assert sha(tools/p)==host['otherHostSHA256'][name]
# Check actual CE trust files, complete retirement and reload on each epoch.
v=vectors();phone_key=public(v['phone'])
for slot in ['a','b']:
 p=(share/('carplay-'+slot+'.db')).read_bytes();assert p==(share/('enrollment-'+slot+'.expected')).read_bytes() and len(p)==1280 and p[1216:]==hashlib.sha512(p[:1216]).digest()
 assert p[24:60]==v['identifier'] and p[120:152]==v['seed']
 if slot=='a':assert struct.unpack_from('<4I',p,8)==(1,1,0,36) and p[152:1216]==bytes(1064)
 else:assert struct.unpack_from('<4I',p,8)==(1,2,1,36) and struct.unpack_from('<I',p,152)==(5,) and p[156:161]==b'phone' and p[252:284]==phone_key
for epoch in [1,2,3]:
 enrolled=int(epoch==1);record=raw(f'enrollment-store-{epoch}.bin');assert record==proof['storeRecords'][epoch-1]
 expected=[0x45535a41,1,epoch,enrolled,2 if enrolled else 0,1 if enrolled else 2,0 if enrolled else 1,enrolled,0,enrolled,enrolled,0,2,1,1,1,1,1,1,1,1,2 if enrolled else 0,enrolled,enrolled,0,0,0,0,0,0,0,0];assert record==expected
 assert (share/f'enrollment-trusted-{epoch}.bin').read_bytes()==phone_key
 # Independently decrypt each actual captured control record and signatures.
 def parse_rtsp(p):
  head,body=p.split(b'\r\n\r\n',1);fields={k.lower():value.strip() for k,value in (line.split(b':',1) for line in head.split(b'\r\n')[1:])};assert int(fields[b'content-length'])==len(body);return body
 pv_start=6 if epoch==1 else 3;info_seq=pv_start+2
 pv2=decode(parse_rtsp((share/f'channel-expected-{epoch}-{pv_start}.bin').read_bytes()));client=x25519.X25519PrivateKey.from_private_bytes(bytes(101+i+epoch for i in range(32)));shared=client.exchange(x25519.X25519PublicKey.from_public_bytes(pv2[3]));enc=hkdf(shared,b'Pair-Verify-Encrypt-Salt',b'Pair-Verify-Encrypt-Info');sub=decode(ChaCha20Poly1305(enc).decrypt(bytes(4)+b'PV-Msg02',pv2[5],b''));assert sub[1]==v['identifier'];ed25519.Ed25519PublicKey.from_public_bytes(public(ed25519.Ed25519PrivateKey.from_private_bytes(v['seed']))).verify(sub[10],pv2[3]+sub[1]+public(client))
 wire=(share/f'channel-wire-{epoch}.bin').read_bytes();offset=sum(len((share/f'channel-expected-{epoch}-{i}.bin').read_bytes()) for i in range(1,info_seq));write=hkdf(shared,b'Control-Salt',b'Control-Read-Encryption-Key')
 for nonce in range(3):
  header=wire[offset:offset+2];size=int.from_bytes(header,'little');sealed=wire[offset+2:offset+size+18];plain=ChaCha20Poly1305(write).decrypt(bytes(4)+struct.pack('<Q',nonce),sealed,header);assert plain==(share/f'channel-expected-{epoch}-{info_seq+nonce}.bin').read_bytes();offset+=size+18
 assert offset==len(wire)
 if epoch==1:
  for seq,phase in [(3,'M2'),(4,'M4'),(5,'M6')]:assert parse_rtsp((share/f'channel-expected-1-{seq}.bin').read_bytes())==v[phase]
  m6=decode(parse_rtsp((share/'channel-expected-1-5.bin').read_bytes()));sub=decode(ChaCha20Poly1305(v['encrypt']).decrypt(bytes(4)+b'PS-Msg06',m6[5],b''));assert sub[1]==v['identifier'] and sub[3]==public(ed25519.Ed25519PrivateKey.from_private_bytes(v['seed']));ed25519.Ed25519PublicKey.from_public_bytes(sub[3]).verify(sub[10],hkdf(v['key'],b'Pair-Setup-Accessory-Sign-Salt',b'Pair-Setup-Accessory-Sign-Info')+sub[1]+sub[3])
report=dict(passed=True,producerSHA256=sha(Path(__file__)),nativeProofSHA256=sha(path),nativeRun=proof['run'],ARMProofSHA256=arm_proofs,enrollmentChannelCheckpointSHA256=sha(HERE/'build/enrollment-channel-tests/checkpoint.json'),appChannelARMProofSHA256=sha(app_path),receiverAppPolicyIntegrated=True,appEnrollmentCommandAcknowledged=True,malformedAppCommandDidNotStopUSB=True,rateBudgetPreservedAcrossReconnects=True,normalAppUIAndUSBTogetherTested=False,completeUSBProtocolEpochs=3,nativeEnrollments=1,storeReloadsOnReconnect=2,initialControllerUnknown=True,noControllerPreseedFile=True,CETrustFilesVerified=True,CETrustStoreRetiredEachEpoch=True,nativeUSBEnrollmentTested=True,nativePairVerifyHandshakes=3,encryptedRTSPRequests=9,RTSPRequests=24,RTSPRequestBytes=2369,RTSPResponseBytes=3928,independentSRPAndAccessorySignatureVerified=True,referenceResponseBytesVerified=True,nativeUSBEncryptedControlTested=True,USBChannelsPerOwner=3,NCMFramesTransmitted=sum(v[10] for v in proof['networkRecords']),NCMFramesReceived=sum(v[11] for v in proof['networkRecords']),providerJobs=6,providerTCPConnectionsClosed=6,nonControlEchoes=9,secretAndHandleRetirementVerified=True,originalROMUnchanged=True,normalHostsUnchanged=6,realCredentialsUsed=False,accessoryAuthenticationEstablished=False,nativeCarPlaySessionEstablished=False,normalAppIntegrated=False,physicalPhoneTested=False,powerLossTested=False,providerOperationsInFlightAtUnplugTested=False)
(BUILD/'checkpoint.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
