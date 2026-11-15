"""Preserve the complete USB/video/UI regression on the combined USB/audio host."""
from pathlib import Path

parent = Path(__file__).with_name('run_usb_admission_native.py')
text = parent.read_text()
exec(compile(text[:text.rindex('exec(compile(source')], str(parent), 'exec'))

admission_driver = migrate_driver

def change(s, a, b):
 assert s.count(a) == 1, (a, s.count(a))
 return s.replace(a, b)

def migrate_driver(here, expand, pin, helpers):
 s = admission_driver(here, expand, pin, helpers)
 production = '\n'.join(expand(here/n) for n in ['audio-stream.c','audio-offer.c','audio-ip6.c','audio-playback.c','ce-audio-playback.c','audio-session.c','audio-jitter.c','audio-receiver.c','audio-resource.c','media-resources.c','audio-resource-gate.c'])
 s = change(s, 'typedef uint32_t U32;', production+'\ntypedef uint32_t U32;')
 s = change(s, 'static CP_SCREEN_RESOURCE screen_resource;', '')
 helper = here/'tests/ce-usb-audio-idle-helper.c';pin(helper)
 s = change(s, 'static CP_SESSION_SETUP session;', 'static CP_MEDIA_RESOURCES usb_media_resources;\n#define screen_resource usb_media_resources.screen\nstatic CP_AUDIO_RESOURCE_GATE usb_audio_gate;static U32 usb_audio_factory_lease,usb_audio_input_lease;\nstatic CP_SESSION_SETUP session;\n'+helper.read_text())
 s = change(s, 'screen_record[3]=session_record[3]=cp_session_setup_bind(&session,&rtsp.protocol,epoch,&media_cfg)==0;', 'CP_AUDIO_SESSION_CONFIG audio_cfg={1,3,45500,45501,&usb_audio_input_lease,usb_audio_plain,sizeof usb_audio_plain};CP_AUDIO_RECEIVER_CONFIG receiver_cfg={&cp_audio_ce_wave_api,&usb_audio_gate.output_lease,1};screen_record[3]=session_record[3]=cp_audio_receiver_bind(&usb_audio_receiver,&usb_audio_session,&session,&rtsp.protocol,epoch,&media_cfg,&audio_cfg,&receiver_cfg)==0;')
 s = change(s, 'cp_screen_resource_begin(&screen_resource,&event_service)', 'cp_media_resources_begin(&usb_media_resources,&event_service)||cp_audio_resource_gate_begin(&usb_audio_gate,&usb_media_resources.audio,&usb_audio_factory_lease)')
 s = change(s, 'cp_screen_resource_request(&screen_resource,&usb_event_parser,p,v)', 'cp_media_resources_request(&usb_media_resources,&usb_event_parser,p,v)')
 # An audio-only notification must not be logged as another screen transition.
 s = change(s, 'U32 status=cp_media_resources_request(', 'U32 screen_before=screen_resource.accepted;U32 status=cp_media_resources_request(')
 s = change(s, 'if(e!=epoch||screen_resource.accepted>4)return 400;', 'if(e!=epoch||screen_resource.accepted>4)return 400;if(screen_resource.accepted==screen_before)return 200;')
 s = change(s, 'cp_screen_resource_stop(&screen_resource);', 'cp_audio_resource_gate_stop(&usb_audio_gate);cp_media_resources_stop(&usb_media_resources);')
 s = change(s, 'r=cp_channel_ip6_step(&rtsp,GetTickCount());', 'if(!usb_audio_idle_pump())return CP_CSM_DEAD;r=cp_channel_ip6_step_gated(&rtsp,GetTickCount(),cp_audio_receiver_output_ready,&usb_audio_receiver);')
 s = change(s, 'r=cp_session_setup_step(&session,GetTickCount());', 'r=cp_audio_receiver_step(&usb_audio_receiver,GetTickCount());')
 s = change(s, 'screen_before_stop();cp_channel_ip6_stop(&rtsp);screen_after_stop();', 'screen_before_stop();cp_audio_resource_gate_stop(&usb_audio_gate);cp_channel_ip6_stop(&rtsp);screen_after_stop();usb_audio_idle_after_stop();')
 return s

source = source.replace('usb-admission-tests', 'usb-audio-host-tests').replace("('usb-admission-'+str(time.time_ns()))", "('usb-audio-host-'+str(time.time_ns()))").replace("tag='usb-admission'", "tag='usb-audio-host'").replace('azera-usb-admission-boot.log', 'azera-usb-audio-host-boot.log').replace("'usb-admission-native-host'", "'usb-audio-composite-native-host'")
source = source.replace("HOST=TOOLS/'carplay-composite-host'", "HOST=Path('D:/AzeraEmulators/carplay-usb-audio-host')")
source = source.replace('def pin(p):pins[str(p.relative_to(ROOT))]=sha(p)', 'def pin(p):pins[str(p.relative_to(ROOT)) if p.is_relative_to(ROOT) else str(p)]=sha(p)')
old = "host_meta=json.loads((HOST/'build-validation.json').read_text());assert host_meta['passed'] and sha(HOST/'cerf.exe')==host_meta['privateHostSHA256']\nassert all(sha(TOOLS/name)==digest for name,digest in host_meta['inputSHA256'].items())"
new = """host_path=HERE/'build/usb-audio-host/build-validation.json';host_meta=checked(host_path)
assert host_meta['simultaneousIAP2AndNCMModel'] and host_meta['originalDriverHalfFramesModeled'] and host_meta['readOnlyCaptureOptIn'] and not host_meta['syntheticCompletionAdded']
assert sha(HOST/'cerf.exe')==host_meta['privateHostSHA256']
for n,h in host_meta['generatedSHA256'].items():assert sha(Path(host_meta['sourceRoot'])/n)==h,n
for n,h in host_meta['otherHostSHA256'].items():assert sha(Path(n))==h,n
"""
assert source.count(old) == 1
source = source.replace(old, new)
source = source.replace("HOST/'build-validation.json'", 'host_path')
anchor = "shutil.copyfile(log,fixture/'boot.log');"
assert source.count(anchor) == 1
source = source.replace(anchor, """audio_idle_records=[words(f'usb-audio-idle-{e}.bin') for e in [1,2,3]]
for e,r in enumerate(audio_idle_records,1):assert r[:5]==[0x49415a41,1,e,1,1] and not any(r[5:])
report.update(combinedUSBAudioHostTested=True,combinedHostSHA256=host_meta['privateHostSHA256'],combinedHostBuildSHA256=sha(host_path),audioExercisedInUSBRun=False,productionAudioReceiverBound=True,zeroFactoryGrantPreserved=True,audioIdleRecords=audio_idle_records)
""" + anchor)
exec(compile(source, str(Path(__file__)), 'exec'))
