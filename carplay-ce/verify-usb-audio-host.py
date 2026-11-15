"""Retain the full independent USB audit while verifying the combined host inputs."""
from pathlib import Path

HERE = Path(__file__).resolve().parent
parent = HERE / 'verify-usb-admission.py'
text = parent.read_text()
exec(compile(text[:text.rindex('exec(compile(source')], str(parent), 'exec'))
source = source.replace('build/usb-admission-tests', 'build/usb-audio-host-tests')
source = source.replace("'screen_before_stop();cp_channel_ip6_stop(&rtsp);screen_after_stop();'", "'screen_before_stop();cp_audio_resource_gate_stop(&usb_audio_gate);cp_channel_ip6_stop(&rtsp);screen_after_stop();usb_audio_idle_after_stop();'")
source = source.replace("'cp_session_setup_bind(&session,&rtsp.protocol,epoch,&media_cfg)'", "'cp_audio_receiver_bind(&usb_audio_receiver,&usb_audio_session,&session,&rtsp.protocol,epoch,&media_cfg,&audio_cfg,&receiver_cfg)'")
anchor = 'report=dict(passed=True,'
assert source.count(anchor) == 1
source = source.replace(anchor, """
combined=json.loads((HERE/'build/usb-audio-host/build-validation.json').read_text());assert combined['passed']
for n,h in combined['sourceSHA256'].items():assert sha(ROOT/n)==h,n
assert combined['simultaneousIAP2AndNCMModel'] and combined['originalDriverHalfFramesModeled'] and combined['readOnlyCaptureOptIn']
assert combined['compositeBaselineChecks']==4410 and combined['compositeChecks']>=1002
assert not combined['syntheticCompletionAdded'] and combined['otherHostsUnchanged']
assert sha(Path(combined['privateHost']))==combined['privateHostSHA256']==proof['combinedHostSHA256']
assert sha(HERE/'build/usb-audio-host/build-validation.json')==proof['combinedHostBuildSHA256']
for n,h in combined['generatedSHA256'].items():assert sha(Path(combined['sourceRoot'])/n)==h,n
for n,h in combined['otherHostSHA256'].items():assert sha(Path(n))==h,n
assert proof['combinedUSBAudioHostTested'] and not proof['audioExercisedInUSBRun']
assert proof['productionAudioReceiverBound'] and proof['zeroFactoryGrantPreserved']
for e in [1,2,3]:
 audio=list(struct.unpack('<32I',(share/f'usb-audio-idle-{e}.bin').read_bytes()))
 assert audio==proof['audioIdleRecords'][e-1] and audio[:5]==[0x49415a41,1,e,1,1] and not any(audio[5:])
assert 'cp_audio_receiver_bind(&usb_audio_receiver,&usb_audio_session,&session,&rtsp.protocol,epoch,&media_cfg,&audio_cfg,&receiver_cfg)' in guest_source
assert 'cp_channel_ip6_step_gated(&rtsp,GetTickCount(),cp_audio_receiver_output_ready,&usb_audio_receiver)' in guest_source
assert 'cp_media_resources_request(&usb_media_resources,&usb_event_parser,p,v)' in guest_source
assert 'cp_audio_resource_gate_begin(&usb_audio_gate,&usb_media_resources.audio,&usb_audio_factory_lease)' in guest_source
""" + anchor)
anchor = "(BUILD/'checkpoint.json').write_text"
assert source.count(anchor) == 1
source = source.replace(anchor, "report.update(combinedUSBAudioHostTested=True,combinedHostSHA256=combined['privateHostSHA256'],audioExercisedInUSBRun=False,productionAudioReceiverBound=True,zeroFactoryGrantPreserved=True)\n" + anchor)
exec(compile(source, str(Path(__file__)), 'exec'))
