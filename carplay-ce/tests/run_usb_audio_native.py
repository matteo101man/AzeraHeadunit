"""Actual paired USB transport carrying concurrent screen, touch and PCM audio."""
from pathlib import Path
parent=Path(__file__).with_name('run_usb_audio_host_native.py');text=parent.read_text()
exec(compile(text[:text.rindex('exec(compile(source')],str(parent),'exec'))
idle_driver=migrate_driver

def migrate_driver(here,expand,pin,helpers):
 s=idle_driver(here,expand,pin,helpers)
 old=here/'tests/ce-usb-audio-idle-helper.c';new=here/'tests/ce-usb-audio-live-helper.c';pin(new)
 s=change(s,old.read_text(),new.read_text())
 owners=here.parent/'usb-sky-menu/source-replacement/runtime/owners.c'
 s=change(s,'typedef uint32_t U32;','typedef uint32_t GM_U32;\n'+expand(owners)+'\ntypedef uint32_t U32;')
 s=change(s,'receiver_cfg={&cp_audio_ce_wave_api,','receiver_cfg={&usb_audio_wave,')
 return s

source=source.replace('usb-audio-host-tests','usb-audio-live-tests').replace("('usb-audio-host-'+str(time.time_ns()))","('usb-audio-live-'+str(time.time_ns()))").replace("tag='usb-audio-host'","tag='usb-audio-live'").replace('azera-usb-audio-host-boot.log','azera-usb-audio-live-boot.log').replace("'usb-audio-composite-native-host'","'usb-audio-live-native-host'")
source=source.replace('D:/AzeraEmulators/carplay-usb-audio-host','D:/AzeraEmulators/carplay-usb-audio-preopen-host').replace('build/usb-audio-host/build-validation.json','build/usb-audio-preopen-host/build-validation.json')
# Store these larger combined runs on D:; pin() supports absolute external paths.
source=change(source,"fixture=ROOT/'analysis/prototypes/usb-startup'/","fixture=Path('D:/AzeraEmulators/usb-audio-runs')/")
source=change(source,'import test_azera_boot as boot',"import external_usb_boot;pin(HERE/'tests/external_usb_boot.py');boot=external_usb_boot.load(ROOT)")
source=change(source,"tag='usb-audio-live',capture_frames=True,","tag='usb-audio-live',capture_frames=True,extra_logs=('PERIPH',),")
source=change(source,"assert 'AZERA_CP_USB_CONTROL' not in os.environ;", "assert 'CERF_AZERA_AUDIO_CAPTURE' not in os.environ;os.environ['CERF_AZERA_AUDIO_CAPTURE']=str(share/'audio-dma-capture.bin');assert 'AZERA_CP_USB_CONTROL' not in os.environ;")
source=change(source,"os.environ.pop('AZERA_CP_USB_CONTROL',None)","os.environ.pop('AZERA_CP_USB_CONTROL',None);os.environ.pop('CERF_AZERA_AUDIO_CAPTURE',None)")
source=change(source,"assert 'CERF_AZERA_AUDIO_CAPTURE' not in os.environ;","assert 'CERF_AZERA_AUDIO_PREOPEN' not in os.environ;os.environ['CERF_AZERA_AUDIO_PREOPEN']='1';assert 'CERF_AZERA_AUDIO_CAPTURE' not in os.environ;")
source=change(source,"os.environ.pop('CERF_AZERA_AUDIO_CAPTURE',None)","os.environ.pop('CERF_AZERA_AUDIO_CAPTURE',None);os.environ.pop('CERF_AZERA_AUDIO_PREOPEN',None)")
source=source.replace('import admission_native_vectors as vectors','import usb_audio_native_vectors as vectors')
source=source.replace('[15,12,10]','[16,13,11]').replace("vector_meta['requests']==37","vector_meta['requests']==40").replace('requests=37,options=6','requests=40,options=6').replace('encryptedRequests=22,unavailableMedia','encryptedRequests=25,unavailableMedia').replace('nativeRTSPRequests=37','nativeRTSPRequests=40').replace('encryptedRTSPRequests=22','encryptedRTSPRequests=25')
source=change(source,'linux_text=admission_peer(startup_peer(', 'linux_text=usb_audio_peer(admission_peer(startup_peer(')
source=change(source,'compose(linux_source.read_text()))))));','compose(linux_source.read_text())))))));')
source=change(source,'from admission_peer import peer as admission_peer','from admission_peer import peer as admission_peer\nfrom usb_audio_peer import peer as usb_audio_peer\npin(HERE/\'tests/usb_audio_peer.py\');pin(HERE/\'tests/run_usb_audio_host_native.py\')')
start=source.index('audio_idle_records=[words(');end=source.index("shutil.copyfile(log,fixture/'boot.log');",start)
source=source[:start]+"""audio_live_records=[words(f'usb-audio-live-{e}.bin') for e in [1,2,3]];audio_live_ok=True
for e,r in enumerate(audio_live_records,1):
 audio_live_ok=audio_live_ok and r[:8]==[0x4c415a41,1,e,1,1,1,4,12] and r[8]>=4 and r[9:14]==[12,0,0,1,1] and not any(r[21:])
pin(HERE/'tests/audio_dma_capture.py')
from audio_dma_capture import verify as verify_capture
capture_path=share/'audio-dma-capture.bin';capture=verify_capture(capture_path) if capture_path.exists() else dict(passed=False,errors=[dict(reason='missing capture')])
capture_proof=BUILD/'capture-validation.json';capture_proof.write_text(json.dumps(capture,indent=2)+'\\n');passed=bool(passed and audio_live_ok and capture['passed'])
report.update(passed=passed,combinedUSBAudioHostTested=True,combinedHostSHA256=host_meta['privateHostSHA256'],combinedHostBuildSHA256=sha(host_path),audioExercisedInUSBRun=audio_live_ok,productionAudioReceiverBound=True,explicitLabFactoryGrant=True,microphoneGrantAbsent=True,audioLiveRecords=audio_live_records,simultaneousUSBVideoTouchPCM=audio_live_ok,postDriverDMACapturePassed=capture['passed'],captureSHA256=sha(capture_path) if capture_path.exists() else None,captureProofSHA256=sha(capture_proof),hostAudioPreopenOptIn=True,scope='One native CE USB iAP2/NCM run composes SRP enrollment, paired control/events, timing, native H264/UI/touch and negotiated stereo PCM across three epochs. Thirty-six encrypted UDP packets reach the production coordinator and actual waveOut; each unchanged native write is saved for signed-sample comparison, followed by read-only original-renderer/DMA correlation. Explicit local factory authority, synthetic MFi/phone, private HCD-abort-fix ROM and host-sink preopen are fixture boundaries. No microphone, jitter/RTCP, compressed codec, actual source routing, shipping advertisement or physical iPhone/car acceptance.')
"""+source[end:]
exec(compile(source,str(Path(__file__)),'exec'))
