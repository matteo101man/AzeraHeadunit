"""Combined authenticated session, actual UDP and original CE waveOut proof."""
from pathlib import Path
layer=Path(__file__).with_name('run_audio_ip6_native.py');text=layer.read_text()
exec(compile(text[:text.rindex('exec(compile(source')],str(layer),'exec'))
source=source.replace('audio-ip6-native-tests','audio-session-native-tests').replace("('audio-ip6-native-'+str(time.time_ns()))","('audio-session-native-'+str(time.time_ns()))").replace("tag='carplay-audio-ip6'","tag='carplay-audio-session'").replace('azera-carplay-audio-ip6-console.txt','azera-carplay-audio-session-console.txt').replace("native_host.prepare(boot,'audio-ip6-native-host')","native_host.prepare(boot,'audio-session-native-host')").replace("expand(HERE/'tests/ce-audio-ip6-native.c')","expand(HERE/'tests/ce-audio-session-native.c')")
anchor="fixture=ROOT/'analysis/prototypes/usb-startup'";assert source.count(anchor)==1
setup="""support_path=HERE/'build/audio-session-native-support/build.json';support=json.loads(support_path.read_text());assert support['passed'];pin(support_path)
for n,h in support['sourceSHA256'].items():assert sha(ROOT/n)==h,n;pins[n]=h
support_archive=Path(support['archive']);network_wrapper=Path(support['networkWrapper']);assert sha(support_archive)==support['archiveSHA256'] and sha(network_wrapper)==support['networkWrapperSHA256'];pin(support_archive);pin(network_wrapper)
srp_path=HERE/'build/srp/build.json';srp=json.loads(srp_path.read_text());assert srp['passed'];srp_archive=Path(srp['archive']);assert sha(srp_archive)==srp['archiveSHA256'];pin(srp_path);pin(srp_archive)
for n,h in srp['sourceSHA256'].items():assert sha(ROOT/n)==h,n;pins[n]=h
for name in ['audio-session-tests','audio-session-wire-tests']:
 p=HERE/'build'/name/'validation.json';j=json.loads(p.read_text());assert j['passed'];pin(p)
 for n,h in j['sourceSHA256'].items():assert sha(ROOT/n)==h,n;pins[n]=h
oracles={}
for name in ['rtsp','bplist']:
 p=HERE/'build'/f'{name}-tests/validation.json';j=json.loads(p.read_text());exe=p.parent/'oracle.exe';assert j['passed'] and sha(exe)==j['oracleSHA256'];pin(p);pin(exe);oracles[name]=exe
sys.path.insert(0,str(HERE/'tests'));from audio_session_native_vectors import create
for name in ['audio_session_native_vectors.py','info_native_vectors.py','run_audio_ip6_native.py','build_audio_session_native_support.py']:pin(HERE/'tests'/name)
"""
source=source.replace(anchor,setup+anchor)
anchor='keys=bytes((j+index*67)&255 for index in range(3) for j in range(64))';assert source.count(anchor)==1
source=source.replace(anchor,"session_vectors=create(share,oracles['rtsp'],oracles['bplist']);keys=bytes.fromhex(session_vectors['audioKeys'])\nfor name in ['audio-session-control.bin','audio-session-phone.bin','audio-session-vectors.json']:pin(share/name)\nkeys=keys")
anchor="repr(str(archive))+','+repr(str(network_archive))";assert source.count(anchor)==1
source=source.replace(anchor,"repr(str(support_archive))+','+repr(str(srp_archive))+','+repr(str(archive))+','+repr(str(network_wrapper))+','+repr(str(network_archive))")
anchor="(BUILD/'native-validation.json').write_text";assert source.count(anchor)==1
extra="""session_file=share/'audio-session-state.bin';session_state=list(struct.unpack('<32I',session_file.read_bytes())) if session_file.exists() else [0]*32
control_fixture=(share/'audio-session-control.bin').read_bytes();at=0;expected_replies=[]
while at<len(control_fixture):
 kind,qn,rn=struct.unpack_from('<3I',control_fixture,at);at+=12+qn;expected_replies.append(control_fixture[at:at+rn]);at+=rn
actual_reply_path=share/'audio-session-replies.bin';actual_replies=actual_reply_path.read_bytes() if actual_reply_path.exists() else b''
session_ok=session_state[:17]==[0x53415a41,1,1,10,1,1,1,3,2,1,6,0,1,3,1,22,16] and not any(session_state[17:]) and actual_replies==b''.join(expected_replies)
passed=bool(passed and session_ok)
report.update(passed=passed,nativeSessionPlaybackTested=session_ok,nativeSessionState=session_state,sessionRepliesSHA256=sha(actual_reply_path) if actual_reply_path.exists() else None,sessionVectors=session_vectors,RTSPAudioNegotiated=True,syntheticPhone=True,TCPBoundaryMocked=True,fixtureAudioKeysConsumedByGuest=False,scope='Combined original-ROM production pair-verify, encrypted RTSP audio SETUP/RECORD/teardown, shared stream-ID reservation, real lwIP UDP, PCM conversion and native CE waveOut with read-only renderer/DMA correlation. Independent synthetic phone/control/peer metadata are file/TCP fixture boundaries; separately authorized output lease and no microphone capture. Three fresh negotiated stream IDs and 36 Ethernet packets across 16k mono/44.1k stereo/48k stereo. Not physical USB, MFi, real iPhone, audible speaker, factory arbitration or shipping installation.')
"""
source=source.replace(anchor,extra+anchor)
exec(compile(source,str(Path(__file__)),'exec'))
