"""Independently replay the paired audio proof on the combined USB/audio host."""
from pathlib import Path

HERE = Path(__file__).resolve().parent
NATIVE_AUDIO_PROOF_DIR = HERE / 'build/audio-resource-composite-native-tests'
NATIVE_AUDIO_HOST_BUILD = HERE / 'build/usb-audio-host/build-validation.json'
parent = HERE / 'verify-audio-resource.py'
source = parent.read_text()
anchor = '\nreport=dict(passed=True,'
assert source.count(anchor) == 1
source = source.replace(anchor, """
assert host['simultaneousIAP2AndNCMModel'] and host['originalDriverHalfFramesModeled']
assert host['compositeBaselineChecks']==4410 and host['compositeChecks']>=1002
assert proof['combinedUSBAudioHostTested'] and not proof['USBExercisedInAudioRun']
""" + anchor)
anchor = "(BUILD/'checkpoint.json').write_text"
assert source.count(anchor) == 1
source = source.replace(anchor, "report.update(combinedUSBAudioHostTested=True,combinedHostSHA256=host['privateHostSHA256'],USBExercisedInAudioRun=False)\n" + anchor)
exec(compile(source, str(parent), 'exec'))
