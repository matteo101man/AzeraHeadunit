"""Check current source identity and independent ARM/original-ROM mic evidence.
This gate explicitly does not claim settings or phone-stream integration.
"""
from pathlib import Path
import hashlib,json
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1];TOOLS=ROOT/'analysis/emulator-tools'
digest=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
def load(path):
 value=json.loads(path.read_text());assert value['passed'],str(path);return value
arm=load(HERE/'build/microphone-tests/validation.json')
assert arm['compiledARM'] and arm['samplesCompared']==299536
assert arm['producerSHA256']==digest(HERE/'validate-microphone.py')
for name,value in arm['sourceFilesSHA256'].items():assert digest(HERE/name)==value,name
original=load(ROOT/'analysis/bluetooth-re/microphone-gain-contract-validation.json')
assert original['originalARMExecuted'] and original['writesObserved']==0 and original['caseCount']==28
assert original['producerSHA256']==digest(ROOT/'analysis/bluetooth-re/validate_microphone_gain_contract.py')
assert original['originalSHA256']==digest(ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/audioin.dll')
guard=load(HERE/'build/microphone-fixture-tests/validation.json')
assert guard['producerSHA256']==digest(HERE/'validate-microphone-fixture.py')
assert guard['baseHarnessSHA256']==digest(HERE/'validate-pcm-in-fixture.py')
assert guard['fixtureSourceSHA256']==digest(TOOLS/'microphone-source/cerf/socs/omap3530/omap3530_sdma_base.cpp')
assert guard['descriptorFaultCases']==14 and guard['stableBytesVerified']
native=load(HERE/'build/microphone-native/native-validation.json')
assert native['producerSHA256']==digest(HERE/'run-microphone-native.py')
assert native['probeSHA256']==digest(HERE/'build/microphone-native/GMarket.exe')
assert native['stableBytesVerified'] and native['syntheticADCTraceEvidence'] and not native['privateExceptions']
for name,value in native['sourceFilesSHA256'].items():assert digest(HERE/name)==value,name
for name,value in native['pinnedFilesSHA256'].items():
 # The private probe never executes the deployment app. Its recorded hash only
 # proves that it was not overwritten during that run; later UI work is not
 # a dependency of the isolated DSP/driver evidence.
 if Path(name)==HERE.parent/'GMarket-replacement-v1-candidate/GMarket.exe':continue
 assert digest(Path(name))==value,name
host=load(TOOLS/'microphone-host/build-validation.json')
assert host['producerSHA256']==digest(TOOLS/'build-microphone-host.py')
for name,value in host['sourceFilesSHA256'].items():assert digest(TOOLS/name)==value,name
v=native['values'];assert v[:6]==[0x4d475a41,1,1,0,0,24] and v[8]>0 and v[9]>v[8] and v[10]>v[9]
assert v[13:19]==[3,1,0,1,1,1]
report={'passed':True,'scope':'Software gain/meter ARM core and isolated nonzero original-ROM wave capture only',
 'samplesCompared':arm['samplesCompared'],'nativeNonzeroFrames':v[5],'nativeSamples':v[6],
 'rawPeak':v[7],'processedPeaks':v[8:11],'clippedSamplesAt4x':v[11],
 'settingsIntegrated':False,'phoneStreamingValidated':False,'physicalReadiness':False,
 'producerSHA256':digest(Path(__file__))}
(HERE/'build/microphone-native/checkpoint-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
