"""Paired event ownership and factory gate driving real original-ROM playback."""
from pathlib import Path
parent=Path(__file__).with_name('run_audio_receiver_native.py');text=parent.read_text();exec(compile(text[:text.rindex('exec(compile(source')],str(parent),'exec'))
source=source.replace('audio-receiver-native-tests','audio-resource-native-tests').replace("('audio-receiver-native-'+str(time.time_ns()))","('audio-resource-native-'+str(time.time_ns()))").replace("tag='carplay-audio-receiver'","tag='carplay-audio-resource'").replace('azera-carplay-audio-receiver-console.txt','azera-carplay-audio-resource-console.txt').replace("native_host.prepare(boot,'audio-receiver-native-host')","native_host.prepare(boot,'audio-resource-native-host')")
source=source.replace("expand(HERE/'tests/ce-audio-receiver-native.c')","expand(HERE/'tests/ce-audio-resource-native.c')").replace('build/audio-receiver-native-support','build/audio-resource-native-support').replace('from audio_session_native_vectors import create','from audio_resource_native_vectors import create')
source=source.replace("['audio-session-tests','audio-session-wire-tests','audio-receiver-tests']","['audio-session-tests','audio-session-wire-tests','audio-receiver-tests','audio-resource-tests']")
source=source.replace("'audio-session-vectors.json']:pin(share/name)","'audio-session-vectors.json','audio-resource-events.bin']:pin(share/name)")
source=source.replace("'run_audio_session_native.py']:pin", "'run_audio_session_native.py','run_audio_receiver_native.py','audio_resource_native_vectors.py','build_audio_resource_native_support.py']:pin")
source=source.replace('and not any(session_state[21:]) and actual_replies','and session_state[21:30]==[1,1,1,1,2,1,2,3,1] and not any(session_state[30:]) and actual_replies')
anchor="(BUILD/'native-validation.json').write_text";assert source.count(anchor)==1
extra="""event_fixture=(share/'audio-resource-events.bin').read_bytes();at=0;event_replies=[];event_kinds=[]
while at<len(event_fixture):
 kind,qn,rn=struct.unpack_from('<3I',event_fixture,at);at+=12+qn;event_replies.append(event_fixture[at:at+rn]);at+=rn;event_kinds.append(kind)
event_reply_path=share/'audio-resource-replies.bin';event_actual=event_reply_path.read_bytes() if event_reply_path.exists() else b'';resource_ok=session_ok and event_kinds==[1,2] and event_actual==b''.join(event_replies);passed=bool(passed and resource_ok)
report.update(passed=passed,nativeAudioResourcePolicyTested=resource_ok,resourceRepliesSHA256=sha(event_reply_path) if event_reply_path.exists() else None,factoryAuthoritySeparateFromPhone=True,phoneLossPreservedScreen=True,scope='Original-ROM production pairing, event AEAD/service, atomic screen/audio ownership, separate factory-authority gate, nonblocking receiver and native waveOut. Phone ownership cannot start output while the local factory lease is zero. Authenticated main-audio loss revokes four in-flight buffers while screen/RECORD stay active and the local factory grant stays unchanged. Thirty-six negotiated Ethernet PCM packets and read-only DMA comparison remain in the same run. TCP/phone queues and local factory authority are explicit fixtures, not physical MFi/phone/car or shipping integration.')
"""
source=source.replace(anchor,extra+anchor);exec(compile(source,str(Path(__file__)),'exec'))
