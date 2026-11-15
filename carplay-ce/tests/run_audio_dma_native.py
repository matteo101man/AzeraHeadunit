"""Native playback plus original-renderer/DMA correlation, with an explicit bad-IRQ control."""
from pathlib import Path
import sys,os
control='--frame-only-control' in sys.argv;sys.argv=[a for a in sys.argv if a!='--frame-only-control']
clock=Path(__file__).with_name('run_audio_clock_native.py');layer=clock.read_text();exec(compile(layer[:layer.rindex('exec(compile(source')],str(clock),'exec'))
label='audio-dma-control' if control else 'audio-dma-native';tag='carplay-audio-dma-control' if control else 'carplay-audio-dma'
source=source.replace('build/audio-clock-native-tests',f'build/{label}-tests').replace("('audio-clock-'+str(time.time_ns()))",f"('{label}-'+str(time.time_ns()))").replace("tag='carplay-audio-clock'",f'tag={tag!r}').replace('azera-carplay-audio-clock-console.txt',f'azera-{tag}-console.txt').replace('build/audio-clock-host/build-validation.json','build/audio-dma-host/build-validation.json').replace("native_host.prepare(boot,'audio-clock-native-host')",f"native_host.prepare(boot,'{label}-host')")
source=source.replace("pin(HERE/'tests/run_audio_playback_native.py')","pin(HERE/'tests/run_audio_playback_native.py');pin(HERE/'tests/run_audio_clock_native.py');pin(HERE/'tests/audio_dma_capture.py')")
lines=source.splitlines();indices=[i for i,s in enumerate(lines) if 'result_path=share/' in s and ';result=boot.run(' in s];assert len(indices)==1;index=indices[0];first,call=lines[index].split(';result=',1)
replacement=[first,"capture_path=share/'audio-dma-capture.bin'","saved_audio_env={n:os.environ.get(n) for n in ['CERF_AZERA_AUDIO_CAPTURE','CERF_AZERA_AUDIO_FRAME_ONLY_CONTROL']}","os.environ['CERF_AZERA_AUDIO_CAPTURE']=str(capture_path)",f"os.environ['CERF_AZERA_AUDIO_FRAME_ONLY_CONTROL']={'1' if control else '0'!r}","try:"," result="+call,"finally:"," for name,value in saved_audio_env.items():", "  if value is None:os.environ.pop(name,None)","  else:os.environ[name]=value"]
lines[index:index+1]=replacement;source='\n'.join(lines)+'\n'
anchor="(BUILD/'native-validation.json').write_text";assert source.count(anchor)==1
extra=f"""from audio_dma_capture import verify as verify_capture
capture=verify_capture(capture_path,{control!r}) if capture_path.is_file() else dict(passed=False,errors=[dict(reason='missing capture')])
capture_file=BUILD/'capture-validation.json';capture_file.write_text(json.dumps(capture,indent=2)+'\\n')
native_passed=bool(passed);passed=native_passed and capture['passed']
control_detected={control!r} and any(e['reason'] in ['DMA reused half without native refill','wrong half/frame interrupt'] for e in capture['errors'])
report.update(passed=bool(passed),nativeDriverProbePassed=native_passed,postDriverDMACapturePassed=capture['passed'],captureSHA256=sha(capture_path) if capture_path.exists() else None,captureProofSHA256=sha(capture_file),negativeControl={control!r},negativeControlDetected=control_detected,controlValidationPassed=bool(control_detected) if {control!r} else None,scope=report['scope']+' Read-only native renderer traces correlate every DMA snapshot and require fresh alternating halves. Explicit frame-only negative control must fail this PCM check; it is never a successful playback result.')
"""
source=source.replace(anchor,extra+anchor)
if control:source=source.replace(';assert passed',';assert control_detected')
exec(compile(source,str(Path(__file__)),'exec'))
