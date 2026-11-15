"""Original CE receiver warms playback before any audio SETUP wire byte."""
from pathlib import Path
parent=Path(__file__).with_name('run_audio_session_native.py');text=parent.read_text()
exec(compile(text[:text.rindex('exec(compile(source')],str(parent),'exec'))
source=source.replace('audio-session-native-tests','audio-receiver-native-tests').replace("('audio-session-native-'+str(time.time_ns()))","('audio-receiver-native-'+str(time.time_ns()))").replace("tag='carplay-audio-session'","tag='carplay-audio-receiver'").replace('azera-carplay-audio-session-console.txt','azera-carplay-audio-receiver-console.txt').replace("native_host.prepare(boot,'audio-session-native-host')","native_host.prepare(boot,'audio-receiver-native-host')")
source=source.replace("expand(HERE/'tests/ce-audio-session-native.c')","expand(HERE/'tests/ce-audio-receiver-native.c')").replace('build/audio-session-native-support','build/audio-receiver-native-support')
source=source.replace("['audio-session-tests','audio-session-wire-tests']","['audio-session-tests','audio-session-wire-tests','audio-receiver-tests']")
source=source.replace("'build_audio_session_native_support.py']:pin", "'build_audio_session_native_support.py','build_audio_receiver_native_support.py','run_audio_session_native.py']:pin")
source=source.replace('and not any(session_state[17:]) and actual_replies', 'and session_state[17:21]==[0,3,36,1] and not any(session_state[21:]) and actual_replies')
anchor="(BUILD/'native-validation.json').write_text";assert source.count(anchor)==1
extra="report.update(nativeReceiverCoordinationTested=session_ok,playbackWarmupBeforeSetupReply=True,productionGatedTCPUsed=True,scope='One original-ROM run of production receiver coordination, gated TCP pumping, pairing/RTSP session, real lwIP UDP and native CE waveOut. Three actual silent warmups hold every audio SETUP byte until ready; each final reply byte commits. Thirty-six negotiated PCM packets are copied by the production coordinator; output-grant revocation retires its queued driver buffers and stream. TCP queues/peer/phone and independent output authority are explicit fixtures. No physical USB/iPhone/MFi, microphone, jitter/RTCP, factory acquisition or shipping install.')\n"
source=source.replace(anchor,extra+anchor)
exec(compile(source,str(Path(__file__)),'exec'))
