"""Original CE playback probe on the isolated, original-driver-derived clock model."""
from pathlib import Path
base=Path(__file__).with_name('run_audio_playback_native.py');source=base.read_text()
source=source.replace('audio-playback-native-tests','audio-clock-native-tests').replace("('audio-playback-'+str(time.time_ns()))","('audio-clock-'+str(time.time_ns()))").replace("tag='carplay-audio-playback'","tag='carplay-audio-clock'").replace('22.05k mono, 44.1k stereo','16k mono, 44.1k stereo')
a="source=expand(HERE/'tests/ce-audio-playback-native.c');";assert source.count(a)==1;source=source.replace(a,a+"assert source.count('rates[3]={22050,44100,48000}')==1;source=source.replace('rates[3]={22050,44100,48000}','rates[3]={16000,44100,48000}');")
a="host=native_host.prepare(boot,'audio-playback-native-host');";assert source.count(a)==1
setup="""clock_build_path=HERE/'build/audio-clock-host/build-validation.json';clock_build=json.loads(clock_build_path.read_text());assert clock_build['passed'] and clock_build['otherHostsUnchanged'] and not clock_build['syntheticCompletionAdded'];pin(clock_build_path)
for n,h in clock_build['sourceSHA256'].items():assert sha(ROOT/n)==h,n;pins[n]=h
for n,h in clock_build['generatedSHA256'].items():assert sha(Path(clock_build['sourceRoot'])/n)==h,n
for n,h in clock_build['otherHostSHA256'].items():assert sha(Path(n))==h,n
clock_model_path=HERE/'build/audio-clock-model-tests/validation.json';clock_model=json.loads(clock_model_path.read_text());assert clock_model['passed'] and clock_model['checks']==672;pin(clock_model_path)
for n,h in clock_model['sourceSHA256'].items():assert sha(ROOT/n)==h,n;pins[n]=h
private=Path(clock_build['privateHost']);assert sha(private)==clock_build['privateHostSHA256'];boot.HOST=private.parent;boot.DEVICE=boot.HOST/'devices/azera-test';pin(HERE/'tests/run_audio_playback_native.py')
host=native_host.prepare(boot,'audio-clock-native-host');"""
source=source.replace(a,setup)
a="private_completion_marker=(result_path,'native CarPlay PCM playback'))";assert source.count(a)==1;source=source.replace(a,"private_completion_marker=(result_path,'native CarPlay PCM playback'),extra_logs=('PERIPH',))")
a="(BUILD/'native-validation.json').write_text";assert source.count(a)==1
extra="""console=ROOT/'analysis/emulator-tools/azera-carplay-audio-clock-console.txt';text=console.read_text(errors='replace');trace=[line for line in text.splitlines() if '[Azera-Audio-Clock]' in line];shutil.copyfile(console,fixture/'console.txt')
# The kernel driver's DMA clock may persist across waveOut client closes.
passed=passed and len(trace)>=1 and all('nominal=44100' in line for line in trace)
report.update(passed=bool(passed),nativeCEWaveDriverTested=bool(passed),privateAudioClockModelUsed=True,nominalPCMRate=44100,clockTrace=trace,clockHostSHA256=clock_build['privateHostSHA256'],clockHostBuildSHA256=sha(clock_build_path),clockModelARMProofSHA256=sha(clock_model_path),physicalClockMeasured=False,productionDeadlinesChanged=False,originalGuestFirmwareModified=False,scope=report['scope']+' Private emulator models the exact Azera serial profile at its nominal 44.1k PCM rate and waits for transmitter enable; other host executables and guest firmware stay unchanged. This does not measure physical car clocks or speaker latency.')
"""
source=source.replace(a,extra+a)
exec(compile(source,str(Path(__file__)),'exec'))
