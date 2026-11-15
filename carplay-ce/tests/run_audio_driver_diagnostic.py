"""Measure native CE waveOut batching without changing production policy."""
from pathlib import Path
path=Path(__file__).with_name('run_audio_playback_native.py');source=path.read_text()
source=source.replace('audio-playback-native-tests','audio-driver-diagnostic-tests').replace("('audio-playback-'+str(time.time_ns()))","('audio-driver-diagnostic-'+str(time.time_ns()))").replace('ce-audio-playback-native.c','ce-audio-driver-diagnostic.c').replace('audio-playback-native-host','audio-driver-diagnostic-host').replace("tag='carplay-audio-playback'","tag='carplay-audio-driver-diagnostic'").replace('native CarPlay PCM playback','native CarPlay audio driver diagnostic')
source=source.replace('result_path=share/',"pin(Path(__file__).with_name('run_audio_playback_native.py'));result_path=share/",1)
start=source.index('passed=result.get(');end=source.index("(BUILD/'native-validation.json').write_text",start)
source=source[:start]+'''rows=list(struct.unpack('<192I',(share/'audio-driver-rows.bin').read_bytes()));rows=[rows[i:i+16] for i in range(0,192,16)]
passed=result.get('stoppedOnPrivateCompletion',False) and not result['fatalReported'] and outcome.startswith('PASS') and state[:6]==[0x41445a41,1,1,12,0,12] and all(sha(ROOT/n)==h for n,h in pins.items())
report=dict(passed=bool(passed),run=str(fixture),outcome=outcome,state=state,rows=rows,host=host,boot=result,sourceSHA256=pins,producerSHA256=sha(Path(__file__)),privateDriverDiagnostic=True,productionDeadlinesChanged=False,physicalCarTested=False,scope='Original CE wave driver batching/callback/position observations at three formats and four packet sizes, four driver buffers each. Diagnostic completion proves measurements and cleanup only, not successful low-latency playback.')
'''+source[end:]
exec(compile(source,str(Path(__file__)),'exec'))
