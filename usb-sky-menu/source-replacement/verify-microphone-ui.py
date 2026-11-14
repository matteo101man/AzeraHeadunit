"""Current integrated mic UI checkpoint; no phone streaming/physical claim."""
from pathlib import Path
import hashlib,json,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1];LAB=ROOT/'integration-lab';APP=HERE.parent/'GMarket-replacement-v1-candidate/GMarket.exe'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
subprocess.run([sys.executable,str(HERE/'verify-microphone-core.py')],check=True,stdout=subprocess.DEVNULL)
arm=json.loads((HERE/'build/microphone-ui-tests/validation.json').read_text());assert arm['passed'] and arm['compiledARM']
assert arm['producerSHA256']==sha(HERE/'validate-microphone-ui.py')
for path,value in arm['source_sha256'].items():assert sha(HERE/path)==value,path
native_path=LAB/'microphone-ui-native-validation.json';native=json.loads(native_path.read_text())
assert native['passed'] and native['stableBytesVerified'] and native['realCEWaveDriver'] and native['syntheticADC']
assert native['executableSHA256']==sha(APP)
for path,value in {**native['sourceSHA256'],**native['pinnedSHA256'],**native['hostSourceSHA256']}.items():assert sha(ROOT/path)==value,path
v=native['results'];assert v[:2]==[0x4d555a41,1] and all(v[i]==1 for i in range(2,16)) and v[20:24]==[8192,2048,8192,32768] and v[24]>0
visual=json.loads((LAB/'microphone-ui/visual-validation.json').read_text());assert visual['executableSHA256']==sha(APP) and visual['proofSHA256']==sha(native_path)
for path,value in visual['images'].items():assert sha(LAB/'microphone-ui'/path)==value,path
report=dict(passed=True,executableSHA256=sha(APP),micPageIntegrated=True,originalCEWaveDriverTested=True,syntheticADC=True,
 gainRange=[0.25,4],settingsNoAutomaticRecording=True,stopBackNavigationAndShutdownJoined=True,
 clippingIndicationTested=True,phoneSourceUnavailableStatesTested=True,phoneStreamingValidated=False,physicalMicrophoneTested=False,
 fullCarAudioArbitrationReady=False,wholeAppPackageRefreshed=False,producerSHA256=sha(Path(__file__)),
 proofSHA256=sha(native_path),armSHA256=sha(HERE/'build/microphone-ui-tests/validation.json'),visualSHA256=sha(LAB/'microphone-ui/visual-validation.json'))
(LAB/'microphone-ui-checkpoint.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
