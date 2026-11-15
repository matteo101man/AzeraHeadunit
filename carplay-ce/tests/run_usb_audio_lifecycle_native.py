"""Paired audio withdrawal and real queued waveOut buffers during USB detach."""
from pathlib import Path
parent=Path(__file__).with_name('run_usb_audio_native.py');text=parent.read_text()
exec(compile(text[:text.rindex('exec(compile(source')],str(parent),'exec'))
live_driver,live_probe=migrate_driver,migrate_probe

def migrate_driver(here,expand,pin,helpers):
 s=live_driver(here,expand,pin,helpers);old=here/'tests/ce-usb-audio-live-helper.c';new=here/'tests/ce-usb-audio-lifecycle-helper.c';pin(new)
 s=change(s,old.read_text(),new.read_text())
 s=change(s,'U32 status=cp_media_resources_request(&usb_media_resources,&usb_event_parser,p,v);','U32 status=usb_audio_lifecycle_request(&usb_event_parser,p,v);')
 s=change(s,'screen_before_stop();cp_audio_resource_gate_stop(&usb_audio_gate);','usb_audio_lifecycle_before_stop();screen_before_stop();cp_audio_resource_gate_stop(&usb_audio_gate);')
 s=change(s,'r=cp_audio_receiver_step(&usb_audio_receiver,GetTickCount());if(r!=CP_CHANNEL_OK','if(!usb_audio_idle_pump())return 0;r=CP_CHANNEL_OK;if(r!=CP_CHANNEL_OK')
 # Keep this fixture's USB owner responsive while the probe coordinates detach.
 s=change(s,'exchange_ready=1;read_timeout=1000;','exchange_ready=1;read_timeout=epoch==3?10:1000;')
 return s

def migrate_probe(s,here,expand):
 s=live_probe(s,here,expand)
 anchor='if(!info[4+epoch*2-1])goto finish;Sleep(100);'
 return change(s,anchor,'if(!info[4+epoch*2-1])goto finish;if(epoch==3){if(!wait(L("\\\\DiskB\\\\usb-audio-queued-"),epoch,values,15000)||!values[21]||values[7]!=16)goto finish;}else Sleep(100);')

source=source.replace('usb-audio-live-tests','usb-audio-lifecycle-tests').replace("('usb-audio-live-'+str(time.time_ns()))","('usb-audio-lifecycle-'+str(time.time_ns()))").replace("tag='usb-audio-live'","tag='usb-audio-lifecycle'").replace('azera-usb-audio-live-boot.log','azera-usb-audio-lifecycle-boot.log').replace("'usb-audio-live-native-host'","'usb-audio-lifecycle-native-host'")
source=source.replace('import usb_audio_native_vectors as vectors','import usb_audio_lifecycle_preview_vectors as vectors')
source=change(source,"pin(Path(vectors.__file__));vector_meta=vectors.create(share,oracle,plist_oracle)","pin(Path(vectors.__file__));vector_meta=vectors.create(share,oracle,plist_oracle)\nfor name in ['draw_phone_preview.py','phone_preview_vectors.py','usb_audio_lifecycle_vectors.py']:pin(HERE/'tests'/name)\nfor n,h in vector_meta['video']['artwork']['sourceSHA256'].items():assert sha(ROOT/n)==h;pins[n]=h")
source=source.replace('r[8]==96586',"r[8]==sum(vector_meta['video']['frameBytes'])").replace('(23872 if live else 0)',"(vector_meta['video']['frameBytes'][0] if live else 0)")
source=change(source,'linux_text=usb_audio_peer(admission_peer(', 'linux_text=audio_lifecycle_peer(usb_audio_peer(admission_peer(')
source=change(source,'compose(linux_source.read_text())))))));','compose(linux_source.read_text()))))))));')
source=change(source,'from usb_audio_peer import peer as usb_audio_peer','from usb_audio_peer import peer as usb_audio_peer\nfrom usb_audio_lifecycle_peer import peer as audio_lifecycle_peer\npin(HERE/\'tests/usb_audio_lifecycle_peer.py\');pin(HERE/\'tests/run_usb_audio_native.py\');pin(HERE/\'tests/usb_audio_native_vectors.py\')')
# One extra authenticated incoming event record in the first two epochs. Native
# command sequence numbers and the final partial-event scenario stay intact.
source=source.replace('r[10]==13+2*live','r[10]==14+live')
source=source.replace("words(f'usb-audio-live-{e}.bin')","words(f'usb-audio-lifecycle-{e}.bin')")
source=change(source,'r[:8]==[0x4c415a41,1,e,1,1,1,4,12] and r[8]>=4 and r[9:14]==[12,0,0,1,1] and not any(r[21:])', 'r[:7]==[0x4c415a41,1,e,1,1,1,4] and 14<=r[7]<=16 and r[8]>=4 and r[9]==r[7] and r[10]==(3 if e<3 else 0) and r[11:14]==[0,1,1] and r[21]>=1 and r[22:25]==[1,1,1] and r[26]==1 and (e<3 or r[25]>=1) and r[29]==int(e==3) and not any(r[30:])')
source=change(source,"hostAudioPreopenOptIn=True,scope=", "hostAudioPreopenOptIn=True,pairedAudioWithdrawalOverUSB=True,inFlightAudioAtUnplugTested=audio_live_ok,phoneDashboardPreviewTested=audio_live_ok,syntheticPhoneVisibleLabel=True,diagnosticBarsUsed=False,scope=")
source=source.replace('negotiated stereo PCM','negotiated 16k mono PCM with an ending four-packet burst').replace('Thirty-six encrypted UDP packets reach','Forty-eight encrypted UDP packets exercise').replace('No microphone, jitter/RTCP','Audio-only ownership loss in the first two epochs preserves screen and RECORD; the final detach observes genuinely pending native buffers. No microphone, jitter/RTCP')
exec(compile(source,str(Path(__file__)),'exec'))
