"""Independent paired-event/resource and original-ROM playback audit."""
from pathlib import Path
HERE=Path(__file__).resolve().parent;parent=HERE/'verify-audio-receiver.py';code=parent.read_text();code=code[:code.rindex('\nreport=dict(passed=True,')]
code=code.replace('build/audio-receiver-native-tests','build/audio-resource-native-tests').replace('build/audio-receiver-native-support','build/audio-resource-native-support')
code=code.replace('and not any(session_state[21:])','and session_state[21:30]==[1,1,1,1,2,1,2,3,1] and not any(session_state[30:])')
exec(compile(code,str(parent),'exec'))
assert proof['nativeAudioResourcePolicyTested'] and proof['factoryAuthoritySeparateFromPhone'] and proof['phoneLossPreservedScreen']
model=checked(HERE/'build/audio-resource-tests/validation.json');assert model['groups']==10 and model['pairedEventRequestsTested'] and model['atomicScreenAudioSnapshots'] and model['independentFactoryAuthorityRequired'] and model['ACKsGrantNothing']
assert sha(HERE/'build/audio-resource-tests/harness.elf')==model['armSHA256']
read=hkdf(shared,b'Events-Salt',b'Events-Read-Encryption-Key');write=hkdf(shared,b'Events-Salt',b'Events-Write-Encryption-Key')
wire=(share/'audio-resource-events.bin').read_bytes();at=0;events=[]
while at<len(wire):
 assert len(wire)-at>=12;kind,qn,rn=struct.unpack_from('<3I',wire,at);at+=12;assert qn+rn<=len(wire)-at;events.append((kind,wire[at:at+qn],wire[at+qn:at+qn+rn]));at+=qn+rn
assert [e[0] for e in events]==[1,2]
actual=(share/'audio-resource-replies.bin').read_bytes();assert actual==b''.join(r for _,_,r in events) and sha(share/'audio-resource-replies.bin')==proof['resourceRepliesSHA256']
for index,(kind,q,r) in enumerate(events):
 request=opened(read,q,index);reply=opened(write,r,index);method,body=rtsp(request);status,response=rtsp(reply)
 assert method==b'POST /command RTSP/1.0' and status==b'RTSP/1.0 200 OK' and not response
 assert f'CSeq: {901+index}\r\n'.encode() in request and f'CSeq: {901+index}\r\n'.encode() in reply
 assert b'Content-Type: application/x-apple-binary-plist\r\n' in request
 assert plistlib.loads(body)==dict(type='modesChanged',params=dict(resources=[dict(resourceID=1,entity=1,permanentEntity=1),dict(resourceID=2,entity=index+1,permanentEntity=1)]))
assert 'cp_audio_resource_gate_begin(&resource_gate,&resources.audio,&lease)' in collector and 'CP_AUDIO_RECEIVER_CONFIG rc={&observed_wave,&resource_gate.output_lease,1}' in collector
assert 'resource_gate.output_lease||playback.active' in collector and 'session_state[21]=1;lease=1;' in collector
assert '!resource_exchange(2)||resource_gate.output_lease||cp_audio_receiver_step(&receiver,GetTickCount())!=0||playback.active||network_audio.active||lease!=round+1' in entry
assert 'cp_screen_resource_allowed(&resources.screen)&&cp_session_setup_recorded(&session)' in entry
assert 'cp_audio_resource_gate_stop(&resource_gate)' in collector and 'cp_event_service_stop(&event_service)' in collector
report=dict(passed=True,producerSHA256=sha(Path(__file__)),nativeProofSHA256=sha(BUILD/'native-validation.json'),resourceARMProofSHA256=sha(HERE/'build/audio-resource-tests/validation.json'),originalROMUnchanged=True,otherHostsUnchanged=True,actualPairedEventNotifications=2,phoneOwnershipWithoutFactoryGrantBlocked=session_state[21]==1,nativePhoneOwnershipWithdrawalRetiredAudio=session_state[23]==1,screenAndRecordPreservedOnAudioLoss=session_state[24]==1,localFactoryGrantUnchangedDuringPhoneRevocation=True,atomicScreenAudioSnapshots=True,outputTokenLedgerRetained=True,nativeWarmupsBeforeAnySetupByte=3,negotiatedStreamIDs=audio_ids,coordinatorSubmittedPCM=36,signedSamplesVerified=sample_count,nativeDriverCompletions=state[6],normalDrainRounds=state[7],inFlightBuffersRevoked=state[8],dmaReads=capture['dmaReads'],nativeHandlesRetired=True,UDPPortsReleased=True,productionDeadlinesChanged=False,screenUSBRegressionSHA256=sha(usb_checkpoint_path),TCPBoundaryMocked=True,physicalPhoneTested=False,physicalCarTested=False,factoryAcquisitionImplemented=False,installedReceiverIntegrated=False,audioFullFeatureComplete=False,scope='One original-ROM run composes event AEAD/commands, atomic main-screen/audio ownership, separate local-authority gate and nonblocking native playback. Independent event decrypt/checks confirm phone ownership/revocation and exact replies; absence of factory authority blocks output, and phone audio loss retires queued native playback while screen/RECORD persist. TCP/phone queues and factory authority are synthetic fixtures. No physical CarPlay, MFi, factory acquisition, microphone, jitter/RTCP or shipping integration.')
(BUILD/'checkpoint.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
