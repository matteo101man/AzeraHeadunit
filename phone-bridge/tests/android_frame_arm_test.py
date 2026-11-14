"""Actual Android AudioRecord packet into the production ARM receiver and DSP.
CE request/arrival clocks are fixtures; there is no phone-to-CE socket here.
"""
from pathlib import Path
import hashlib,json,struct
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
runtime=json.loads((HERE/'android-microphone-validation.json').read_text())
assert runtime['actualAndroidAudioRecord'] and runtime['captureFramesValidated'] and runtime['joinedAfterStop']
frame_path=Path(runtime['syntheticFrame']);raw=frame_path.read_bytes();sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
assert sha(frame_path)==runtime['syntheticFrameSHA256']
for name,value in runtime['pinnedSHA256'].items():assert sha(Path(name))==value,name
base=HERE/'microphone_wire_test.py';scope={'__file__':str(base),'__name__':'mic_arm_binding'}
exec(compile(base.read_text().split('cases=[]')[0],str(base),'exec'),scope)
call=scope['call'];read=scope['read'];receive=scope['receive']
source,epoch,sequence,ticket=struct.unpack('<4I',raw[4:20]);samples=struct.unpack('<320h',raw[32:]);levels=[]
for gain in (64,256,1024):
 call('Entry');assert call('Begin',source,epoch)==1 and call('Gain',gain)==0
 for ident in range(1,ticket+1):assert call('Request',ident*300)==1
 request=read('request',16);assert request==b'AZQ1'+struct.pack('<3I',epoch,ticket,source)
 assert receive(raw,ticket*300+10)==1 and call('Meter',ticket*300+10)==0
 scaled=[int(v*gain/256) for v in samples];expected=[min(32767,max(-32768,v)) for v in scaled]
 assert struct.unpack('<320h',read('pcm',640))==tuple(expected)
 meter=struct.unpack('<11I',read('meter',44))
 assert meter[:4]==(source,epoch,sequence,gain) and meter[4:8]==(max(map(abs,samples)),max(map(abs,expected)),sum(map(abs,expected))//320,sum(v<-32768 or v>32767 for v in scaled))
 assert call('Meter',ticket*300+251)==2 and read('meter',44)==bytes(44)
 levels.append({'gainQ8':gain,'peak':meter[5],'clipped':meter[7]})
report=dict(passed=True,actualAndroidAudioRecordPacket=True,productionARMReceiverAndDSP=True,source=source,epoch=epoch,sequence=sequence,ticket=ticket,levels=levels,
 capturedToneHz=runtime['capturedToneHz'],externalInjectedToneVerified=runtime['injectedToneVerified'],
 nativeCEOSTransportTested=False,phoneSourceIntegratedIntoUI=False,physicalMicrophoneTested=False,
 producerSHA256=sha(Path(__file__)),armHarnessProducerSHA256=sha(base),runtimeProofSHA256=sha(HERE/'android-microphone-validation.json'),frameSHA256=sha(frame_path),
 scope='Real task-AVD AudioRecord PCM frame through actual production ARM packet parser and gain/meter. CE request/arrival clocks are fixtures. The ATD built-in tone is distinguished from external injected-tone fidelity; no socket, native CE phone-source UI or physical phone is claimed.')
(HERE/'android-frame-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
