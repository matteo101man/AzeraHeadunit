"""Run the original-ROM audio ownership proof on the same composite USB host."""
from pathlib import Path

parent = Path(__file__).with_name('run_audio_resource_native.py')
text = parent.read_text()
exec(compile(text[:text.rindex('exec(compile(source')], str(parent), 'exec'))
source = source.replace('audio-resource-native-tests', 'audio-resource-composite-native-tests').replace("('audio-resource-native-'+str(time.time_ns()))", "('audio-resource-composite-native-'+str(time.time_ns()))").replace("tag='carplay-audio-resource'", "tag='carplay-audio-resource-composite'").replace('azera-carplay-audio-resource-console.txt', 'azera-carplay-audio-resource-composite-console.txt').replace("'audio-resource-native-host'", "'audio-resource-composite-native-host'").replace('build/audio-dma-host/build-validation.json', 'build/usb-audio-host/build-validation.json')
# The composite host requires an owned command path even when USB is idle.
# No connect command or iAP/NCM peer is supplied in this separate audio proof.
anchor = "os.environ['CERF_AZERA_AUDIO_CAPTURE']=str(capture_path)"
assert source.count(anchor) == 1
source = source.replace(anchor, "assert 'AZERA_CP_USB_CONTROL' not in os.environ\nos.environ['AZERA_CP_USB_CONTROL']=str(share/'unused-usb-control.bin')\n" + anchor)
anchor = 'finally:\n for name,value in saved_audio_env.items():'
assert source.count(anchor) == 1
source = source.replace(anchor, "finally:\n os.environ.pop('AZERA_CP_USB_CONTROL',None)\n for name,value in saved_audio_env.items():")
anchor = "(BUILD/'native-validation.json').write_text"
assert source.count(anchor) == 1
source = source.replace(anchor, "assert clock_build['simultaneousIAP2AndNCMModel'];report.update(combinedUSBAudioHostTested=True,USBExercisedInAudioRun=False)\n" + anchor)
exec(compile(source, str(Path(__file__)), 'exec'))
