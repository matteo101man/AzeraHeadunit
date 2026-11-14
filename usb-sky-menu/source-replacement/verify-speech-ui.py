"""Seal actual app voice-gate evidence and compiled legacy-listener exclusion."""
from pathlib import Path
import hashlib,json
HERE=Path(__file__).resolve().parent;OUT=HERE.parent/'GMarket-replacement-v1-candidate'
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
app=OUT/'GMarket.exe';build=json.loads((OUT/'build-validation.json').read_text());native=json.loads((OUT/'native-validation.json').read_text())
assert build['sha256']==native['executableSHA256']==digest(app)
assert native['passed'] and native['standaloneVoiceUiRequestGateTested'] and not native['liveSpeechBackendBound']
assert native['factoryApplicationsAbsent'] and not native['privateExceptions']
assert native['boot']['stoppedOnPrivateCompletion'] and not native['boot']['fatalReported']
for name,value in build['sourceFilesSHA256'].items():assert value==digest(HERE/name),name
assert 'runtime/speech-ui.c' in build['sourceFilesSHA256'] and 'runtime/speech-controller.c' in build['sourceFilesSHA256']
controller=json.loads((OUT/'controller-native-validation.json').read_text())
assert controller['passed'] and controller['nativeVuiIdleRouteAttachDetachTested'] and controller['nativeActiveVuiWorkerTested']
assert controller['nativeVuiReplyRingFixture'] and not controller['vuiRepliesThroughMimTested'] and controller['vuiWireFramesVerified']
assert controller['nativeVuiInfoWorkerTimeoutTested'] and controller['nativeVuiDisplaySeedFixture']
worker=json.loads((OUT/'controller-arm-validation.json').read_text())
assert worker['passed'] and worker['compiledARM'] and worker['caseCount']==153
for name in ('runtime/ce-runtime.c','runtime/vui-use.c','runtime/vui-route.c'):
 assert build['sourceFilesSHA256'][name]==controller['sourceFilesSHA256'][name]==digest(HERE/name)
 assert worker['sourceFilesSHA256'][name]==build['sourceFilesSHA256'][name]
data=app.read_bytes()
for text in ('AzeraVoice.exe','--session '):assert text.encode('utf-16-le') not in data,text
report={'passed':True,'compiledControllerInStandaloneApp':True,'nativeUnboundVoiceUiTapEvidence':True,'legacyPrivateListenerExcludedFromBinary':True,'liveSpeechBackendBound':False,'liveAppSdkRecognitionVerified':False,'liveAppCloseDeferralVerified':False,'physicalHardwareTested':False,'producerSHA256':digest(Path(__file__)),'appSHA256':digest(app),'sourceFilesSHA256':build['sourceFilesSHA256'],'nativeReportSHA256':digest(OUT/'native-validation.json'),'nativeProducerSHA256':digest(HERE/'run-native.py'),'scope':'Actual unbound standalone app tap/status/lifecycle test plus compiled listener exclusion. Live SDK voice behavior is proved only by separate private probes.'}
report.update({'compiledMcuVuiReceiverInStandaloneApp':True,'nativeIdleVuiRuntimeLifecycleEvidence':True,'activeVuiWorkerVerified':False,'controllerNativeReportSHA256':digest(OUT/'controller-native-validation.json')})
report.update({'compiledVuiWorkerScheduling':True,'nativeVuiInfoTimeoutEvidence':True,'activeVuiWorkerArmEvidence':True,'controllerArmReportSHA256':digest(OUT/'controller-arm-validation.json')})
report['nativeActiveVuiWorkerFixtureEvidence']=True
(OUT/'speech-ui-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({'passed':True,'liveSpeechBackendBound':False,'compiledMcuVuiReceiverInStandaloneApp':True},indent=2))
