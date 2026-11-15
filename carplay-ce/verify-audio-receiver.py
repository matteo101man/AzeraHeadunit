"""Audit native warmup gating/coordinator and preserve all session/PCM checks."""
from pathlib import Path
HERE=Path(__file__).resolve().parent;parent=HERE/'verify-audio-session-native.py';source=parent.read_text().split('report=dict(passed=True,',1)[0]
source=source.replace('build/audio-session-native-tests','build/audio-receiver-native-tests').replace('build/audio-session-native-support','build/audio-receiver-native-support')
source=source.replace('and not any(session_state[17:])','and session_state[17:21]==[0,3,36,1] and not any(session_state[21:])')
anchor="assert 'cp_ip6_input(wire,n+98)||cp_audio_session_step(&audio_session,GetTickCount())||cp_audio_ip6_output(&network_audio,71,' in entry";assert source.count(anchor)==1
source=source.replace(anchor,"assert 'cp_ip6_input(wire,n+98)' in entry and 'receiver.submitted==before+1' in entry and 'cp_audio_receiver_step(&receiver,GetTickCount())' in collector")
anchor="assert 'cp_channel_advance(&channel,71,token,n-1,GetTickCount())||!session_gate(kind)' in collector and 'cp_channel_advance(&channel,71,token,1,GetTickCount())' in collector";assert source.count(anchor)==1
source=source.replace(anchor,"assert 'control_budget=header[2]-1;' in collector and 'control_budget=1;r=cp_channel_ip6_step_gated(' in collector and 'control_budget=(kind>=10&&kind<=12)?header[2]:0' in collector")
exec(compile(source,str(parent),'exec'))
assert proof['nativeReceiverCoordinationTested'] and proof['playbackWarmupBeforeSetupReply'] and proof['productionGatedTCPUsed']
model=checked(HERE/'build/audio-receiver-tests/validation.json');assert model['groups']==13 and model['jitterIntegrated'] and model['nonblockingReplyGate'] and model['nativeWaveBoundaryMocked'] and model['TCPBoundaryMocked']
assert sha(HERE/'build/audio-receiver-tests/harness.elf')==model['armSHA256']
tcp=checked(HERE/'build/control-channel-ip6-tests/validation.json')
assert 'cp_channel_ip6_step_gated(&connection,GetTickCount(),cp_audio_receiver_output_ready,&receiver)' in collector
assert 'if(control_out_bytes||cp_audio_receiver_output_ready(&receiver))return 0;held=1;' in collector
assert 'cp_audio_receiver_bind(&receiver,&audio_session,&session,&channel,71,&sc,&ac,&rc)' in collector
assert 'cp_audio_play_submit(' not in entry and 'cp_audio_play_begin(' not in entry.replace('if(cp_audio_play_begin(&playback,&cp_audio_ce_wave_api,&lease,1,1,44100,2,GetTickCount())!=CP_AUDIO_INVALID)goto failed;','')
coordinator=(HERE/'audio-receiver.c').read_text();assert 'Sleep(' not in coordinator and 'WaitForSingleObject(' not in coordinator
usb_path=HERE/'build/usb-admission-tests/native-validation.json';usb=checked(usb_path);usb_checkpoint_path=usb_path.parent/'checkpoint.json';usb_checkpoint=json.loads(usb_checkpoint_path.read_text())
assert usb_checkpoint['passed'] and usb_checkpoint['nativeProofSHA256']==sha(usb_path) and usb_checkpoint['completeUSBProtocolEpochs']==3
assert usb_checkpoint['typedCommandsVerified']==35 and usb_checkpoint['permanentTransfersVerified']==9 and usb_checkpoint['initialUIUntakeRequestsVerified']==3
report=dict(passed=True,producerSHA256=sha(Path(__file__)),nativeProofSHA256=sha(BUILD/'native-validation.json'),coordinatorARMProofSHA256=sha(HERE/'build/audio-receiver-tests/validation.json'),defaultTCPRegressionSHA256=sha(HERE/'build/control-channel-ip6-tests/validation.json'),screenUSBRegressionSHA256=sha(usb_checkpoint_path),screenUSBProtocolEpochs=3,screenTypedCommandsVerified=35,originalROMUnchanged=True,otherHostsUnchanged=True,productionGatedTCPUsed=True,nonblockingCoordinator=True,nativeWarmupsBeforeAnySetupByte=session_state[18],nativePartialReplyGates=6,nativeNegotiatedStreamIDs=audio_ids,coordinatorSubmittedPCM=36,encryptedEthernetPacketsVerified=36,signedSamplesVerified=sample_count,nativeDriverCompletions=state[6],normalDrainRounds=state[7],inFlightBuffersRevoked=state[8],revocationRetiredStreamAndDriver=session_state[20]==1,dmaReads=capture['dmaReads'],nativeRenders=capture['nativeRenders'],nativeHandlesRetired=True,UDPPortsReleased=True,productionDeadlinesChanged=False,TCPBoundaryMocked=True,physicalPhoneTested=False,physicalCarTested=False,installedReceiverIntegrated=False,audioFullFeatureComplete=False,scope='One original-ROM run verifies real native warmup holding all audio SETUP bytes despite available TCP write budget, final-byte commit, production receiver PCM delivery and grant revocation/cleanup. Pairing, negotiated keys, UDP, samples and DMA remain independently audited. Synthetic phone/TCP queues and explicit output lease remain boundaries. No physical USB/MFi/iPhone, factory acquisition, microphone or shipping advertisement.')
(BUILD/'checkpoint.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
