"""Seal an honest, non-activating development package from exact tested bytes."""
from pathlib import Path
import hashlib,json,re,zipfile
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
OUT=HERE.parent/'GMarket-replacement-v1-candidate'
def read(name):return json.loads((OUT/name).read_text())
def digest(path):return hashlib.sha256(path.read_bytes()).hexdigest()
app=digest(OUT/'GMarket.exe');manager=digest(OUT/'GMarketManage.exe')
session_native=read('speech-session-native-validation.json');session_build=read('speech-session-test-build-validation.json');session_arm=read('speech-session-arm-validation.json')
assert session_native['passed'] and session_native['stableBytesVerified']
assert session_native['nativeDialogueHandleEvidence'] and session_native['nativeNameFunctionInvoked'] and session_native['speechEngineInitialized']
assert session_native['outcome']=='PASS session native T226 S0 E0 K0 R1 N1 P1 A0 I0 O0 F0 B5120 Z4096 G0 V0 Q0 J0 U0 H0 D0 L0'
assert session_native['probeSHA256']==session_build['sha256']==digest(OUT/'GMarketSpeechSessionTest.exe')
assert session_native['sourceFilesSHA256']==session_build['sourceFilesSHA256']
assert session_native['producerSHA256']==digest(HERE/'run-speech-session-native.py')
assert session_native['bootHarnessSHA256']==digest(ROOT/'analysis/emulator-tools/test_azera_boot.py')
assert session_native['nativeHost']['helperSHA256']==digest(HERE/'native_host.py')
assert session_native['boot']['stoppedOnPrivateCompletion'] and not session_native['boot']['fatalReported'] and not session_native['privateExceptions']
assert session_native['boot']['romSha256']=='3e71b7a72255a7688926314886c76b232c0c39ebaf514cd7c09866d6f996497c'
assert not session_native['physicalHardwareTested'] and not session_native['controllerIntegrated']
for name,expected in session_native['sourceFilesSHA256'].items():
    assert digest(HERE/name)==expected,'Stale native dialogue owner: '+name
for name,fixture in session_native['fixtureFiles'].items():
    assert digest(ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK'/name)==fixture['sha256']
for font in session_native['externalVoiceFonts'].values():
    assert digest(Path(font['source']))==font['sha256']==digest(Path(font['copy']))
assert session_native['phonebookFixture']['sha256']==digest(ROOT/'My Device/DiskA3/ASR/PhoneBook.asr')
assert not session_native['phonebookFixture']['contentsLogged']
assert session_native['resourceManifestSHA256']==digest(OUT/'speech-ppl-fixtures.json')
assert session_native['resourceProducerSHA256']==digest(HERE/'prepare-speech-ppl-fixtures.py')
assert session_native['grammarManifestSHA256']==digest(OUT/'speech-dialogue-fixtures.json')
assert session_native['grammarProducerSHA256']==digest(HERE/'prepare-speech-dialogue-fixtures.py')
run_native=read('speech-run-native-validation.json');run_build=read('speech-run-test-build-validation.json')
assert not run_native['passed'] and not run_native['dialogueRunReturnedSuccessfully']
assert run_native['outcome']=='NO COMPLETION' and run_native['priorConstructorAndNameCheckpoint']
assert run_native['stableBytesVerified'] and not run_native['privateExceptions'] and not run_native['boot']['fatalReported']
assert run_native['boot']['exitCode']==124 and not run_native['boot']['stoppedOnPrivateCompletion']
assert run_native['producerSHA256']==digest(HERE/'run-speech-run-native.py')
assert run_native['probeSHA256']==run_build['sha256']==digest(OUT/'GMarketSpeechRunTest.exe')
assert run_native['sourceFilesSHA256']==run_build['sourceFilesSHA256']
for name,expected in run_native['sourceFilesSHA256'].items():
    assert digest(HERE/name)==expected,'Stale incomplete dialogue run: '+name
assert run_native['bootHarnessSHA256']==digest(ROOT/'analysis/emulator-tools/test_azera_boot.py')
assert run_native['nativeHost']['helperSHA256']==digest(HERE/'native_host.py')
assert run_native['boot']['romSha256']==session_native['boot']['romSha256']
assert run_native['emulatorSHA256']==session_native['emulatorSHA256']
assert run_native['fixtureFiles']==session_native['fixtureFiles']
assert run_native['resourceManifestSHA256']==session_native['resourceManifestSHA256']
assert run_native['grammarManifestSHA256']==session_native['grammarManifestSHA256']
assert session_arm['passed'] and session_arm['compiledARM'] and session_arm['caseCount']==71
assert session_arm['producerSHA256']==digest(HERE/'validate-speech-session.py')
for name,expected in session_arm['sourceFilesSHA256'].items():
    assert digest(HERE/name)==expected,'Stale ARM dialogue owner: '+name

# Require successful Run/Stop, joined worker and cleanup on the original ROM.
stop_native=read('speech-stop-native-validation.json');stop_build=read('speech-stop-test-build-validation.json')
assert stop_native['passed'] and stop_native['nativeRunStopCleanCompletionEvidence'] and stop_native['nativeCleanupVerified']
assert stop_native['nativeRunStopJoinedEvidence'] and stop_native['nativeStopReturnedSuccessfully']
assert stop_native['nativeRunError']==0
assert stop_native['outcome']=='PASS stop native T235 S0 E0 K0 R1 N1 P1 A0 I0 O0 F0 B5120 Z4096 G0 V0 Q0 J2 U0 H0 D0 L0 C0 X0 M0 W0 Z0'
assert stop_native['stableBytesVerified'] and not stop_native['privateExceptions'] and not stop_native['boot']['fatalReported']
assert stop_native['boot']['stoppedOnPrivateCompletion'] and not stop_native['boot']['stoppedAfterDeadline']
assert stop_native['probeSHA256']==stop_build['sha256']==digest(OUT/'GMarketSpeechStopTest.exe')
assert stop_native['sourceFilesSHA256']==stop_build['sourceFilesSHA256']
for name,expected in stop_native['sourceFilesSHA256'].items():
    assert digest(HERE/name)==expected,'Stale coordinated Stop: '+name
assert stop_native['producerSHA256']==digest(HERE/'run-speech-stop-native.py')
assert stop_native['bootHarnessSHA256']==session_native['bootHarnessSHA256']
assert stop_native['nativeHost']['helperSHA256']==digest(HERE/'native_host.py')
assert stop_native['emulatorSHA256']==session_native['emulatorSHA256']
assert stop_native['boot']['romSha256']==session_native['boot']['romSha256']
assert stop_native['fixtureFiles']==session_native['fixtureFiles']
assert set(stop_native['externalVoiceFonts'])==set(session_native['externalVoiceFonts'])
for name,font in stop_native['externalVoiceFonts'].items():
    assert digest(Path(font['source']))==font['sha256']==digest(Path(font['copy']))
    assert font['sha256']==session_native['externalVoiceFonts'][name]['sha256']
assert stop_native['resourceManifestSHA256']==session_native['resourceManifestSHA256']
assert stop_native['grammarManifestSHA256']==session_native['grammarManifestSHA256']
assert stop_native['phonebookFixture']['sha256']==session_native['phonebookFixture']['sha256']
assert not stop_native['physicalHardwareTested'] and not stop_native['controllerIntegrated']
stop_trace=read('speech-stop-trace-validation.json')
assert stop_trace['passed'] and stop_trace['nativeRunStopCleanCompletionEvidence'] and stop_trace['nativeCleanupVerified']
assert stop_trace['outcome']==stop_native['outcome'] and stop_trace['probeSHA256']==stop_native['probeSHA256']
assert stop_trace['sourceFilesSHA256']==stop_native['sourceFilesSHA256'] and stop_trace['stableBytesVerified']
assert stop_trace['producerSHA256']==digest(HERE/'run-speech-stop-native.py')
assert stop_trace['diagnosticWrapperSHA256']==digest(HERE/'run-speech-stop-trace.py')
assert stop_trace['diagnosticSourceSHA256']==digest(ROOT/'analysis/emulator-tools/cerf-source/cerf/socs/omap3530/azera_speech_trace.h')
assert stop_trace['traceRegistrationSHA256']==digest(ROOT/'analysis/emulator-tools/cerf-source/cerf/socs/omap3530/azera_controller_trace.h')
assert stop_trace['diagnosticBuildScriptSHA256']==digest(ROOT/'analysis/emulator-tools/build-speech-trace-cerf.ps1')
assert stop_trace['emulatorSHA256']==digest(ROOT/'analysis/emulator-tools/speech-trace-host/cerf.exe')
assert stop_trace['diagnosticSourceStable'] and stop_trace['normalHostUnchanged'] and not stop_trace['boundedSpeechTraceLines']
assert stop_trace['boot']['stoppedOnPrivateCompletion'] and not stop_trace['privateExceptions'] and not stop_trace['boot']['fatalReported']
result_native=read('speech-result-native-validation.json');result_build=read('speech-result-test-build-validation.json');result_arm=read('speech-result-arm-validation.json')
assert result_native['passed'] and result_native['nativeOwnedResultEvidence'] and result_native['nativeChoiceCopyEvidence'] and result_native['nativeCleanupVerified']
assert result_native['nativeEmptySlotQueryEvidence'] and not result_native['nativePopulatedSlotsVerified']
assert result_native['outcome']=='PASS result native T243 S0 E0 K0 R1 N1 P1 A0 I0 O0 F0 B5120 Z4096 G0 V0 Q0 J2 U0 H0 D0 L0 C0 X0 M0 W0 Z0'
assert result_native['stableBytesVerified'] and not result_native['privateExceptions'] and not result_native['boot']['fatalReported'] and result_native['boot']['stoppedOnPrivateCompletion']
assert result_native['probeSHA256']==result_build['sha256']==digest(OUT/'GMarketSpeechResultTest.exe')
assert result_native['sourceFilesSHA256']==result_build['sourceFilesSHA256']
assert result_native['producerSHA256']==digest(HERE/'run-speech-result-native.py')
assert result_native['nativeHost']['helperSHA256']==digest(HERE/'native_host.py')
assert result_native['bootHarnessSHA256']==stop_native['bootHarnessSHA256'] and result_native['emulatorSHA256']==stop_native['emulatorSHA256']
assert result_native['boot']['romSha256']==stop_native['boot']['romSha256']
assert result_native['fixtureFiles']==stop_native['fixtureFiles'] and result_native['phonebookFixture']['sha256']==stop_native['phonebookFixture']['sha256']
assert result_native['resourceManifestSHA256']==stop_native['resourceManifestSHA256'] and result_native['grammarManifestSHA256']==stop_native['grammarManifestSHA256']
for font in result_native['externalVoiceFonts'].values():
    assert digest(Path(font['source']))==font['sha256']==digest(Path(font['copy']))
assert not result_native['physicalHardwareTested'] and not result_native['controllerIntegrated']
assert result_arm['passed'] and result_arm['compiledARM'] and result_arm['caseCount']==85 and result_arm['originalSdkExportsExecuted']
assert result_arm['originalSdkSHA256']==digest(ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/speechpak_hyundai_api.dll')
assert result_arm['producerSHA256']==digest(HERE/'validate-speech-result.py')
for report in (result_native,result_arm):
    for name,expected in report['sourceFilesSHA256'].items():
        assert digest(HERE/name)==expected,'Stale dialogue result: '+name
# Active factory CNC/QDC menu: synthetic capture, cancellation and complete cleanup.
qdc_native=read('speech-qdc-native-validation.json');qdc_build=read('speech-qdc-test-build-validation.json');qdc_arm=read('speech-qdc-arm-validation.json')
assert qdc_native['passed'] and qdc_native['nativeQdcPhoneMenuEvidence'] and qdc_native['nativeSyntheticListeningEvidence']
assert qdc_native['nativeCleanupVerified'] and qdc_native['nativeRunStopJoinedEvidence'] and qdc_native['nativeOwnedResultEvidence']
assert qdc_native['nativeChoiceCopyEvidence'] and qdc_native['nativeEmptySlotQueryEvidence'] and not qdc_native['nativePopulatedSlotsVerified']
assert qdc_native['outcome'].startswith('PASS qdc native T244 S0 E0 K0 ')
assert qdc_native['syntheticADCEnabledTrace'] and qdc_native['syntheticADCDeliveryTrace'] and qdc_native['boot']['syntheticMicrophoneFixture']
assert qdc_native['counters']['inputStart']==1 and qdc_native['counters']['inputFrames']>=4
assert qdc_native['counters']['inputFrames']==qdc_native['counters']['inputReturns'] and qdc_native['counters']['inputSamples']>0
assert qdc_native['stableBytesVerified'] and qdc_native['boot']['stoppedOnPrivateCompletion']
assert not qdc_native['privateExceptions'] and not qdc_native['boot']['fatalReported'] and not qdc_native['boot']['stoppedAfterDeadline']
assert qdc_native['probeSHA256']==qdc_build['sha256']==digest(OUT/'GMarketSpeechQdcTest.exe')
assert qdc_native['sourceFilesSHA256']==qdc_build['sourceFilesSHA256']
assert qdc_native['producerSHA256']==digest(HERE/'run-speech-qdc-native.py')
assert qdc_native['bootHarnessSHA256']==result_native['bootHarnessSHA256'] and qdc_native['nativeHost']['helperSHA256']==digest(HERE/'native_host.py')
assert qdc_native['emulatorSHA256']==result_native['emulatorSHA256'] and qdc_native['boot']['romSha256']==result_native['boot']['romSha256']
assert qdc_native['fixtureFiles']==result_native['fixtureFiles'] and qdc_native['phonebookFixture']['sha256']==result_native['phonebookFixture']['sha256']
assert qdc_native['resourceManifestSHA256']==result_native['resourceManifestSHA256'] and qdc_native['grammarManifestSHA256']==result_native['grammarManifestSHA256']
for font in qdc_native['externalVoiceFonts'].values():
    assert digest(Path(font['source']))==font['sha256']==digest(Path(font['copy']))
assert not qdc_native['physicalHardwareTested'] and not qdc_native['controllerIntegrated']
assert qdc_arm['passed'] and qdc_arm['compiledARM'] and qdc_arm['caseCount']==71
assert qdc_arm['producerSHA256']==digest(HERE/'validate-speech-qdc.py')
for report in (qdc_native,qdc_arm):
    for name,expected in report['sourceFilesSHA256'].items():
        assert digest(HERE/name)==expected,'Stale CNC/QDC evidence: '+name

# Active factory CNC/QDC menu: synthetic capture, cancellation and complete cleanup.
entry_native=read('speech-entry-native-validation.json');entry_build=read('speech-entry-test-build-validation.json');entry_arm=read('speech-entry-arm-validation.json')
assert entry_native['nativeFactoryEntryPromptEvidence']
assert entry_native['passed'] and entry_native['nativeQdcPhoneMenuEvidence'] and entry_native['nativeSyntheticListeningEvidence']
assert entry_native['nativeCleanupVerified'] and entry_native['nativeRunStopJoinedEvidence'] and entry_native['nativeOwnedResultEvidence']
assert entry_native['nativeChoiceCopyEvidence'] and entry_native['nativeEmptySlotQueryEvidence'] and not entry_native['nativePopulatedSlotsVerified']
assert entry_native['outcome'].startswith('PASS entry native T247 S0 E0 K0 ')
assert entry_native['syntheticADCEnabledTrace'] and entry_native['syntheticADCDeliveryTrace'] and entry_native['boot']['syntheticMicrophoneFixture']
assert entry_native['counters']['outputOpen']==2 and entry_native['counters']['outputClose']==2
assert entry_native['counters']['outputSamples']>0
assert entry_native['counters']['inputStart']==1 and entry_native['counters']['inputFrames']>=4
assert entry_native['counters']['inputFrames']==entry_native['counters']['inputReturns'] and entry_native['counters']['inputSamples']>0
assert entry_native['stableBytesVerified'] and entry_native['boot']['stoppedOnPrivateCompletion']
assert not entry_native['privateExceptions'] and not entry_native['boot']['fatalReported'] and not entry_native['boot']['stoppedAfterDeadline']
assert entry_native['probeSHA256']==entry_build['sha256']==digest(OUT/'GMarketSpeechEntryTest.exe')
assert entry_native['sourceFilesSHA256']==entry_build['sourceFilesSHA256']
assert entry_native['producerSHA256']==digest(HERE/'run-speech-entry-native.py')
assert entry_native['bootHarnessSHA256']==result_native['bootHarnessSHA256'] and entry_native['nativeHost']['helperSHA256']==digest(HERE/'native_host.py')
assert entry_native['emulatorSHA256']==result_native['emulatorSHA256'] and entry_native['boot']['romSha256']==result_native['boot']['romSha256']
assert entry_native['fixtureFiles']==result_native['fixtureFiles'] and entry_native['phonebookFixture']['sha256']==result_native['phonebookFixture']['sha256']
assert entry_native['resourceManifestSHA256']==result_native['resourceManifestSHA256'] and entry_native['grammarManifestSHA256']==result_native['grammarManifestSHA256']
for font in entry_native['externalVoiceFonts'].values():
    assert digest(Path(font['source']))==font['sha256']==digest(Path(font['copy']))
assert not entry_native['physicalHardwareTested'] and not entry_native['controllerIntegrated']
assert entry_arm['passed'] and entry_arm['compiledARM'] and entry_arm['caseCount']==92
assert entry_arm['producerSHA256']==digest(HERE/'validate-speech-entry.py')
for report in (entry_native,entry_arm):
    for name,expected in report['sourceFilesSHA256'].items():
        assert digest(HERE/name)==expected,'Stale CNC/QDC evidence: '+name

# Active factory CNC/QDC menu: synthetic capture, cancellation and complete cleanup.
flow_native=read('speech-flow-native-validation.json');flow_build=read('speech-flow-test-build-validation.json')
assert flow_native['nativeFactoryEntryPromptEvidence']
assert flow_native['passed'] and flow_native['nativeQdcPhoneMenuEvidence'] and flow_native['nativeSyntheticListeningEvidence']
assert flow_native['nativeCleanupVerified'] and flow_native['nativeRunStopJoinedEvidence'] and flow_native['nativeOwnedResultEvidence']
assert flow_native['nativeChoiceCopyEvidence'] and flow_native['nativeEmptySlotQueryEvidence'] and not flow_native['nativePopulatedSlotsVerified']
assert flow_native['outcome'].startswith('PASS flow native T250 S0 E0 K0 ')
assert flow_native['syntheticADCEnabledTrace'] and flow_native['syntheticADCDeliveryTrace'] and flow_native['boot']['syntheticMicrophoneFixture']
assert flow_native['counters']['outputOpen']==2 and flow_native['counters']['outputClose']==2
assert flow_native['counters']['outputSamples']>0
assert flow_native['counters']['inputStart']==1 and flow_native['counters']['inputFrames']>=4
assert flow_native['counters']['inputFrames']==flow_native['counters']['inputReturns'] and flow_native['counters']['inputSamples']>0
assert flow_native['stableBytesVerified'] and flow_native['boot']['stoppedOnPrivateCompletion']
assert not flow_native['privateExceptions'] and not flow_native['boot']['fatalReported'] and not flow_native['boot']['stoppedAfterDeadline']
assert flow_native['probeSHA256']==flow_build['sha256']==digest(OUT/'GMarketSpeechFlowTest.exe')
assert flow_native['sourceFilesSHA256']==flow_build['sourceFilesSHA256']
assert flow_native['producerSHA256']==digest(HERE/'run-speech-flow-native.py')
assert flow_native['bootHarnessSHA256']==result_native['bootHarnessSHA256'] and flow_native['nativeHost']['helperSHA256']==digest(HERE/'native_host.py')
assert flow_native['emulatorSHA256']==result_native['emulatorSHA256'] and flow_native['boot']['romSha256']==result_native['boot']['romSha256']
assert flow_native['fixtureFiles']==result_native['fixtureFiles'] and flow_native['phonebookFixture']['sha256']==result_native['phonebookFixture']['sha256']
assert flow_native['resourceManifestSHA256']==result_native['resourceManifestSHA256'] and flow_native['grammarManifestSHA256']==result_native['grammarManifestSHA256']
for font in flow_native['externalVoiceFonts'].values():
    assert digest(Path(font['source']))==font['sha256']==digest(Path(font['copy']))
assert not flow_native['physicalHardwareTested'] and not flow_native['controllerIntegrated']
assert flow_native['nativeOwnedFlowPlannerEvidence']
flow_arm=read('speech-flow-arm-validation.json');partition=read('speech-flow-partition.json')
assert flow_arm['passed'] and flow_arm['compiledARM'] and flow_arm['caseCount']==270 and flow_arm['originalLookupExecuted']
assert flow_arm['originalLookupCalls']==252 and flow_arm['originalLookupAddress']=='0x44468'
assert flow_arm['producerSHA256']==digest(HERE/'validate-speech-flow.py')
assert flow_arm['partitionSHA256']==digest(OUT/'speech-flow-partition.json')
assert partition['producerSHA256']==digest(HERE/'prepare-speech-flow.py')
assert partition['headerSHA256']==digest(HERE/'runtime/speech-flow-table.h')
assert partition['factorySHA256']==digest(ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/QuickDialogueCreatorData.c')
assert flow_arm['originalFactorySHA256']==digest(ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/HGAVoiceHandler.exe')
assert partition['allowedRows']==140 and partition['excludedNavigationRows']==111 and len(partition['rows'])==251
assert not flow_arm['commandDispatchImplemented'] and not flow_arm['controllerIntegrated'] and not flow_arm['physicalHardwareTested']
for report in (flow_native,flow_arm):
    for name,expected in report['sourceFilesSHA256'].items():
        assert digest(HERE/name)==expected,'Stale voice transition plan: '+name

# Active factory CNC/QDC menu: synthetic capture, cancellation and complete cleanup.
next_native=read('speech-next-native-validation.json');next_build=read('speech-next-test-build-validation.json')
assert next_native['nativeFactoryEntryPromptEvidence']
assert next_native['passed'] and next_native['nativeQdcPhoneMenuEvidence'] and next_native['nativeSyntheticListeningEvidence']
assert next_native['nativeCleanupVerified'] and next_native['nativeRunStopJoinedEvidence'] and next_native['nativeOwnedResultEvidence']
assert next_native['nativeChoiceCopyEvidence'] and next_native['nativeEmptySlotQueryEvidence'] and not next_native['nativePopulatedSlotsVerified']
assert next_native['outcome'].startswith('PASS next native T258 S0 E0 K0 ')
assert next_native['syntheticADCEnabledTrace'] and next_native['syntheticADCDeliveryTrace'] and next_native['boot']['syntheticMicrophoneFixture']
assert next_native['counters']['outputOpen']==2 and next_native['counters']['outputClose']==2
assert next_native['counters']['outputSamples']>0
assert next_native['counters']['inputStart']==1 and next_native['counters']['inputFrames']>=4
assert next_native['counters']['inputFrames']==next_native['counters']['inputReturns'] and next_native['counters']['inputSamples']>0
assert next_native['stableBytesVerified'] and next_native['boot']['stoppedOnPrivateCompletion']
assert not next_native['privateExceptions'] and not next_native['boot']['fatalReported'] and not next_native['boot']['stoppedAfterDeadline']
assert next_native['probeSHA256']==next_build['sha256']==digest(OUT/'GMarketSpeechNextTest.exe')
assert next_native['sourceFilesSHA256']==next_build['sourceFilesSHA256']
assert next_native['producerSHA256']==digest(HERE/'run-speech-next-native.py')
assert next_native['bootHarnessSHA256']==result_native['bootHarnessSHA256'] and next_native['nativeHost']['helperSHA256']==digest(HERE/'native_host.py')
assert next_native['emulatorSHA256']==result_native['emulatorSHA256'] and next_native['boot']['romSha256']==result_native['boot']['romSha256']
assert next_native['fixtureFiles']==result_native['fixtureFiles'] and next_native['phonebookFixture']['sha256']==result_native['phonebookFixture']['sha256']
assert next_native['resourceManifestSHA256']==result_native['resourceManifestSHA256'] and next_native['grammarManifestSHA256']==result_native['grammarManifestSHA256']
for font in next_native['externalVoiceFonts'].values():
    assert digest(Path(font['source']))==font['sha256']==digest(Path(font['copy']))
assert not next_native['physicalHardwareTested'] and not next_native['controllerIntegrated']
assert next_native['nativeNextDialogueCreationEvidence'] and next_native['nativeCncToVadTransitionEvidence']
next_arm=read('speech-next-arm-validation.json')
assert next_arm['passed'] and next_arm['compiledARM'] and next_arm['caseCount']==34
assert next_arm['producerSHA256']==digest(HERE/'validate-speech-next.py')
assert not next_arm['physicalHardwareTested'] and not next_arm['controllerIntegrated']
for report in (next_native,next_arm):
    for name,expected in report['sourceFilesSHA256'].items():
        assert digest(HERE/name)==expected,'Stale next-dialogue owner: '+name

# Active factory CNC/QDC menu: synthetic capture, cancellation and complete cleanup.
history_native=read('speech-history-native-validation.json');history_build=read('speech-history-test-build-validation.json')
assert history_native['nativeFactoryEntryPromptEvidence']
assert history_native['passed'] and history_native['nativeQdcPhoneMenuEvidence'] and history_native['nativeSyntheticListeningEvidence']
assert history_native['nativeCleanupVerified'] and history_native['nativeRunStopJoinedEvidence'] and history_native['nativeOwnedResultEvidence']
assert history_native['nativeChoiceCopyEvidence'] and history_native['nativeEmptySlotQueryEvidence'] and not history_native['nativePopulatedSlotsVerified']
assert history_native['outcome'].startswith('PASS history native T269 S0 E0 K0 ')
assert history_native['syntheticADCEnabledTrace'] and history_native['syntheticADCDeliveryTrace'] and history_native['boot']['syntheticMicrophoneFixture']
assert history_native['counters']['outputOpen']==2 and history_native['counters']['outputClose']==2
assert history_native['counters']['outputSamples']>0
assert history_native['counters']['inputStart']==1 and history_native['counters']['inputFrames']>=4
assert history_native['counters']['inputFrames']==history_native['counters']['inputReturns'] and history_native['counters']['inputSamples']>0
assert history_native['stableBytesVerified'] and history_native['boot']['stoppedOnPrivateCompletion']
assert not history_native['privateExceptions'] and not history_native['boot']['fatalReported'] and not history_native['boot']['stoppedAfterDeadline']
assert history_native['probeSHA256']==history_build['sha256']==digest(OUT/'GMarketSpeechHistoryTest.exe')
assert history_native['sourceFilesSHA256']==history_build['sourceFilesSHA256']
assert history_native['producerSHA256']==digest(HERE/'run-speech-history-native.py')
assert history_native['bootHarnessSHA256']==result_native['bootHarnessSHA256'] and history_native['nativeHost']['helperSHA256']==digest(HERE/'native_host.py')
assert history_native['emulatorSHA256']==result_native['emulatorSHA256'] and history_native['boot']['romSha256']==result_native['boot']['romSha256']
assert history_native['fixtureFiles']==result_native['fixtureFiles'] and history_native['phonebookFixture']['sha256']==result_native['phonebookFixture']['sha256']
assert history_native['resourceManifestSHA256']==result_native['resourceManifestSHA256'] and history_native['grammarManifestSHA256']==result_native['grammarManifestSHA256']
for font in history_native['externalVoiceFonts'].values():
    assert digest(Path(font['source']))==font['sha256']==digest(Path(font['copy']))
assert not history_native['physicalHardwareTested'] and not history_native['controllerIntegrated']
assert history_native['nativeHistoryRestoreEvidence'] and history_native['nativeNextDialogueCreationEvidence']
history_arm=read('speech-history-arm-validation.json')
assert history_arm['passed'] and history_arm['compiledARM'] and history_arm['caseCount']==34
assert history_arm['producerSHA256']==digest(HERE/'validate-speech-history.py')
assert history_arm['partitionSHA256']==digest(OUT/'speech-flow-partition.json')
assert not history_arm['originalHistoryExecuted'] and not history_arm['physicalHardwareTested'] and not history_arm['controllerIntegrated']
for report in (history_native,history_arm):
    for name,expected in report['sourceFilesSHA256'].items():
        assert digest(HERE/name)==expected,'Stale owned dialogue history: '+name

# Active factory CNC/QDC menu: synthetic capture, cancellation and complete cleanup.
render_native=read('speech-render-native-validation.json');render_build=read('speech-render-test-build-validation.json')
assert render_native['nativeFactoryEntryPromptEvidence']
assert render_native['passed'] and render_native['nativeQdcPhoneMenuEvidence'] and render_native['nativeSyntheticListeningEvidence']
assert render_native['nativeCleanupVerified'] and render_native['nativeRunStopJoinedEvidence'] and render_native['nativeOwnedResultEvidence']
assert render_native['nativeChoiceCopyEvidence'] and render_native['nativeEmptySlotQueryEvidence'] and not render_native['nativePopulatedSlotsVerified']
assert render_native['outcome'].startswith('PASS render native T273 S0 E0 K0 ')
assert render_native['syntheticADCEnabledTrace'] and render_native['syntheticADCDeliveryTrace'] and render_native['boot']['syntheticMicrophoneFixture']
assert render_native['counters']['outputOpen']==2 and render_native['counters']['outputClose']==2
assert render_native['counters']['outputSamples']>0
assert render_native['counters']['inputStart']==1 and render_native['counters']['inputFrames']>=4
assert render_native['counters']['inputFrames']==render_native['counters']['inputReturns'] and render_native['counters']['inputSamples']>0
assert render_native['stableBytesVerified'] and render_native['boot']['stoppedOnPrivateCompletion']
assert not render_native['privateExceptions'] and not render_native['boot']['fatalReported'] and not render_native['boot']['stoppedAfterDeadline']
assert render_native['probeSHA256']==render_build['sha256']==digest(OUT/'GMarketSpeechRenderTest.exe')
assert render_native['sourceFilesSHA256']==render_build['sourceFilesSHA256']
assert render_native['producerSHA256']==digest(HERE/'run-speech-render-native.py')
assert render_native['bootHarnessSHA256']==result_native['bootHarnessSHA256'] and render_native['nativeHost']['helperSHA256']==digest(HERE/'native_host.py')
assert render_native['emulatorSHA256']==result_native['emulatorSHA256'] and render_native['boot']['romSha256']==result_native['boot']['romSha256']
assert render_native['fixtureFiles']==result_native['fixtureFiles'] and render_native['phonebookFixture']['sha256']==result_native['phonebookFixture']['sha256']
assert render_native['resourceManifestSHA256']==result_native['resourceManifestSHA256'] and render_native['grammarManifestSHA256']==result_native['grammarManifestSHA256']
for font in render_native['externalVoiceFonts'].values():
    assert digest(Path(font['source']))==font['sha256']==digest(Path(font['copy']))
assert not render_native['physicalHardwareTested'] and not render_native['controllerIntegrated']
assert render_native['nativeOwnedRenderPreparationEvidence'] and render_native['nativeHistoryRestoreEvidence']
render_arm=read('speech-render-arm-validation.json')
assert render_arm['passed'] and render_arm['compiledARM'] and render_arm['caseCount']==158
assert render_arm['producerSHA256']==digest(HERE/'validate-speech-render.py')
assert render_arm['partitionSHA256']==digest(OUT/'speech-flow-partition.json')
assert not render_arm['originalHelperExecuted'] and not render_arm['physicalHardwareTested'] and not render_arm['controllerIntegrated']
for report in (render_native,render_arm):
    for name,expected in report['sourceFilesSHA256'].items():
        assert digest(HERE/name)==expected,'Stale prompt rendering: '+name

# Active factory CNC/QDC menu: synthetic capture, cancellation and complete cleanup.
play_native=read('speech-play-native-validation.json');play_build=read('speech-play-test-build-validation.json')
assert play_native['nativeFactoryEntryPromptEvidence']
assert play_native['passed'] and play_native['nativeQdcPhoneMenuEvidence'] and play_native['nativeSyntheticListeningEvidence']
assert play_native['nativeCleanupVerified'] and play_native['nativeRunStopJoinedEvidence'] and play_native['nativeOwnedResultEvidence']
assert play_native['nativeChoiceCopyEvidence'] and play_native['nativeEmptySlotQueryEvidence'] and not play_native['nativePopulatedSlotsVerified']
assert play_native['outcome'].startswith('PASS play native T281 S0 E0 K0 ')
assert play_native['syntheticADCEnabledTrace'] and play_native['syntheticADCDeliveryTrace'] and play_native['boot']['syntheticMicrophoneFixture']
assert play_native['counters']['outputOpen']>=5 and play_native['counters']['outputClose']==play_native['counters']['outputOpen']
assert play_native['counters']['outputSamples']>0
assert play_native['counters']['inputStart']==1 and play_native['counters']['inputFrames']>=4
assert play_native['counters']['inputFrames']==play_native['counters']['inputReturns'] and play_native['counters']['inputSamples']>0
assert play_native['stableBytesVerified'] and play_native['boot']['stoppedOnPrivateCompletion']
assert not play_native['privateExceptions'] and not play_native['boot']['fatalReported'] and not play_native['boot']['stoppedAfterDeadline']
assert play_native['probeSHA256']==play_build['sha256']==digest(OUT/'GMarketSpeechPlayTest.exe')
assert play_native['sourceFilesSHA256']==play_build['sourceFilesSHA256']
assert play_native['producerSHA256']==digest(HERE/'run-speech-play-native.py')
assert play_native['bootHarnessSHA256']==result_native['bootHarnessSHA256'] and play_native['nativeHost']['helperSHA256']==digest(HERE/'native_host.py')
assert play_native['emulatorSHA256']==result_native['emulatorSHA256'] and play_native['boot']['romSha256']==result_native['boot']['romSha256']
assert play_native['fixtureFiles']==result_native['fixtureFiles'] and play_native['phonebookFixture']['sha256']==result_native['phonebookFixture']['sha256']
assert play_native['resourceManifestSHA256']==result_native['resourceManifestSHA256'] and play_native['grammarManifestSHA256']==result_native['grammarManifestSHA256']
for font in play_native['externalVoiceFonts'].values():
    assert digest(Path(font['source']))==font['sha256']==digest(Path(font['copy']))
assert not play_native['physicalHardwareTested'] and not play_native['controllerIntegrated']
assert play_native['nativeOwnedPromptTextPlaybackEvidence'] and play_native['nativeOwnedRenderPreparationEvidence']
play_arm=read('speech-play-arm-validation.json')
assert play_arm['passed'] and play_arm['compiledARM'] and play_arm['caseCount']==19
assert play_arm['producerSHA256']==digest(HERE/'validate-speech-play.py')
assert not play_arm['physicalHardwareTested'] and not play_arm['controllerIntegrated']
for report in (play_native,play_arm):
    for name,expected in report['sourceFilesSHA256'].items():
        assert digest(HERE/name)==expected,'Stale owned SDK playback: '+name

# Active factory CNC/QDC menu: synthetic capture, cancellation and complete cleanup.
frame_native=read('speech-frame-native-validation.json');frame_build=read('speech-frame-test-build-validation.json')
assert frame_native['nativeFactoryEntryPromptEvidence']
assert frame_native['passed'] and frame_native['nativeQdcPhoneMenuEvidence'] and frame_native['nativeSyntheticListeningEvidence']
assert frame_native['nativeCleanupVerified'] and frame_native['nativeRunStopJoinedEvidence'] and frame_native['nativeOwnedResultEvidence']
assert frame_native['nativeChoiceCopyEvidence'] and frame_native['nativeEmptySlotQueryEvidence'] and not frame_native['nativePopulatedSlotsVerified']
assert frame_native['outcome'].startswith('PASS frame native T283 S0 E0 K0 ')
assert frame_native['syntheticADCEnabledTrace'] and frame_native['syntheticADCDeliveryTrace'] and frame_native['boot']['syntheticMicrophoneFixture']
assert frame_native['counters']['outputOpen']>=5 and frame_native['counters']['outputClose']==frame_native['counters']['outputOpen']
assert frame_native['counters']['outputSamples']>0
assert frame_native['counters']['inputStart']==1 and frame_native['counters']['inputFrames']>=4
assert frame_native['counters']['inputFrames']==frame_native['counters']['inputReturns'] and frame_native['counters']['inputSamples']>0
assert frame_native['stableBytesVerified'] and frame_native['boot']['stoppedOnPrivateCompletion']
assert not frame_native['privateExceptions'] and not frame_native['boot']['fatalReported'] and not frame_native['boot']['stoppedAfterDeadline']
assert frame_native['probeSHA256']==frame_build['sha256']==digest(OUT/'GMarketSpeechFrameTest.exe')
assert frame_native['sourceFilesSHA256']==frame_build['sourceFilesSHA256']
assert frame_native['producerSHA256']==digest(HERE/'run-speech-frame-native.py')
assert frame_native['bootHarnessSHA256']==result_native['bootHarnessSHA256'] and frame_native['nativeHost']['helperSHA256']==digest(HERE/'native_host.py')
assert frame_native['emulatorSHA256']==result_native['emulatorSHA256'] and frame_native['boot']['romSha256']==result_native['boot']['romSha256']
assert frame_native['fixtureFiles']==result_native['fixtureFiles'] and frame_native['phonebookFixture']['sha256']==result_native['phonebookFixture']['sha256']
assert frame_native['resourceManifestSHA256']==result_native['resourceManifestSHA256'] and frame_native['grammarManifestSHA256']==result_native['grammarManifestSHA256']
for font in frame_native['externalVoiceFonts'].values():
    assert digest(Path(font['source']))==font['sha256']==digest(Path(font['copy']))
assert not frame_native['physicalHardwareTested'] and not frame_native['controllerIntegrated']
assert frame_native['nativeOwnedResultFrameMappingInvoked'] and frame_native['nativeOwnedPromptTextPlaybackEvidence']
frame_arm=read('speech-frame-arm-validation.json');slot_keys=read('speech-slot-keys-validation.json')
assert frame_arm['passed'] and frame_arm['compiledARM'] and frame_arm['caseCount']==261
assert frame_arm['producerSHA256']==digest(HERE/'validate-speech-frame.py')
assert frame_arm['partitionSHA256']==slot_keys['partitionSHA256']==digest(OUT/'speech-flow-partition.json')
assert frame_arm['keyManifestSHA256']==digest(OUT/'speech-slot-keys-validation.json')
assert slot_keys['producerSHA256']==digest(HERE/'prepare-speech-slot-keys.py')
assert slot_keys['headerSHA256']==digest(HERE/'runtime/speech-slot-keys.h')
assert slot_keys['factorySHA256']==digest(ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/QuickDialogueCreatorData.c')
assert slot_keys['slottedRows']==19 and len(slot_keys['rows'])==251
assert not frame_arm['nativePopulatedSlotsVerified'] and not frame_arm['physicalHardwareTested'] and not frame_arm['controllerIntegrated']
for report in (frame_native,frame_arm):
    for name,expected in report['sourceFilesSHA256'].items():
        assert digest(HERE/name)==expected,'Stale result frame adapter: '+name

# Active factory CNC/QDC menu: synthetic capture, cancellation and complete cleanup.
turn_native=read('speech-turn-native-validation.json');turn_build=read('speech-turn-test-build-validation.json')
assert turn_native['nativeFactoryEntryPromptEvidence']
assert turn_native['passed'] and turn_native['nativeQdcPhoneMenuEvidence'] and turn_native['nativeSyntheticListeningEvidence']
assert turn_native['nativeCleanupVerified'] and turn_native['nativeRunStopJoinedEvidence'] and turn_native['nativeOwnedResultEvidence']
assert turn_native['nativeChoiceCopyEvidence'] and turn_native['nativeEmptySlotQueryEvidence'] and not turn_native['nativePopulatedSlotsVerified']
assert turn_native['outcome'].startswith('PASS turn native T287 S0 E0 K0 ')
assert turn_native['syntheticADCEnabledTrace'] and turn_native['syntheticADCDeliveryTrace'] and turn_native['boot']['syntheticMicrophoneFixture']
assert turn_native['counters']['outputOpen']>=5 and turn_native['counters']['outputClose']==turn_native['counters']['outputOpen']
assert turn_native['counters']['outputSamples']>0
assert turn_native['counters']['inputStart']==1 and turn_native['counters']['inputFrames']>=4
assert turn_native['counters']['inputFrames']==turn_native['counters']['inputReturns'] and turn_native['counters']['inputSamples']>0
assert turn_native['stableBytesVerified'] and turn_native['boot']['stoppedOnPrivateCompletion']
assert not turn_native['privateExceptions'] and not turn_native['boot']['fatalReported'] and not turn_native['boot']['stoppedAfterDeadline']
assert turn_native['probeSHA256']==turn_build['sha256']==digest(OUT/'GMarketSpeechTurnTest.exe')
assert turn_native['sourceFilesSHA256']==turn_build['sourceFilesSHA256']
assert turn_native['producerSHA256']==digest(HERE/'run-speech-turn-native.py')
assert turn_native['bootHarnessSHA256']==result_native['bootHarnessSHA256'] and turn_native['nativeHost']['helperSHA256']==digest(HERE/'native_host.py')
assert turn_native['emulatorSHA256']==result_native['emulatorSHA256'] and turn_native['boot']['romSha256']==result_native['boot']['romSha256']
assert turn_native['fixtureFiles']==result_native['fixtureFiles'] and turn_native['phonebookFixture']['sha256']==result_native['phonebookFixture']['sha256']
assert turn_native['resourceManifestSHA256']==result_native['resourceManifestSHA256'] and turn_native['grammarManifestSHA256']==result_native['grammarManifestSHA256']
for font in turn_native['externalVoiceFonts'].values():
    assert digest(Path(font['source']))==font['sha256']==digest(Path(font['copy']))
assert not turn_native['physicalHardwareTested'] and not turn_native['controllerIntegrated']
assert turn_native['nativeJoinedTurnCollectionEvidence'] and turn_native['nativeOwnedResultFrameMappingInvoked']
turn_arm=read('speech-turn-arm-validation.json')
assert turn_arm['passed'] and turn_arm['compiledARM'] and turn_arm['caseCount']==17
assert turn_arm['producerSHA256']==digest(HERE/'validate-speech-turn.py')
assert turn_arm['partitionSHA256']==digest(OUT/'speech-flow-partition.json')
assert not turn_arm['physicalHardwareTested'] and not turn_arm['controllerIntegrated']
for report in (turn_native,turn_arm):
    for name,expected in report['sourceFilesSHA256'].items():
        assert digest(HERE/name)==expected,'Stale joined voice-turn collector: '+name

# Retain the incomplete listening experiment without promoting it to success.
listen_native=read('speech-listen-native-validation.json');listen_build=read('speech-listen-test-build-validation.json')
assert not listen_native['passed'] and not listen_native['nativeSyntheticListeningEvidence']
assert listen_native['nativeConstructorRunStopResultCleanupCheckpoint'] and listen_native['stableBytesVerified']
assert listen_native['boot']['stoppedOnPrivateCompletion'] and not listen_native['boot']['fatalReported'] and not listen_native['privateExceptions']
assert listen_native['boot']['syntheticMicrophoneFixture'] and listen_native['syntheticADCEnabledTrace'] and not listen_native['syntheticADCDeliveryTrace']
assert listen_native['outcome'].startswith('FAIL listen native T243 S72 E0 K0 R1 N1 P1 A0 I0 O0 F0 B5120 Z4096 G0 V0 Q0 J2 U0 H0 D0 L0 C0 X0 M0 W0 Z0 ')
assert listen_native['counters']['inputOpen']==1
assert all(listen_native['counters'][n]==0 for n in ('inputStart','inputFrames','inputReturns','inputSamples'))
assert listen_native['counters']['outputSamples']>0 and listen_native['counters']['outputClose']==1 and listen_native['counters']['outputCloseEntered']==1
assert listen_native['probeSHA256']==listen_build['sha256']==digest(OUT/'GMarketSpeechListenTest.exe')
assert listen_native['sourceFilesSHA256']==listen_build['sourceFilesSHA256']
for name,expected in listen_native['sourceFilesSHA256'].items():
    assert digest(HERE/name)==expected,'Stale listening observation: '+name
assert listen_native['producerSHA256']==digest(HERE/'run-speech-listen-native.py')
assert listen_native['bootHarnessSHA256']==result_native['bootHarnessSHA256']
assert listen_native['nativeHost']['helperSHA256']==digest(HERE/'native_host.py')
assert listen_native['emulatorSHA256']==result_native['emulatorSHA256'] and listen_native['boot']['romSha256']==result_native['boot']['romSha256']
assert listen_native['fixtureFiles']==result_native['fixtureFiles']
for font in listen_native['externalVoiceFonts'].values():
    assert digest(Path(font['source']))==font['sha256']==digest(Path(font['copy']))
assert listen_native['phonebookFixture']['sha256']==result_native['phonebookFixture']['sha256']
assert not listen_native['physicalHardwareTested'] and not listen_native['controllerIntegrated']

engine_native=read('speech-engine-native-validation.json');engine_build=read('speech-engine-test-build-validation.json')
assert engine_native['stableBytesVerified']
assert engine_native['probeSHA256']==engine_build['sha256']==digest(OUT/'GMarketSpeechEngineTest.exe')
assert engine_native['producerSHA256']==digest(HERE/'run-speech-engine-native.py')
assert engine_native['sourceFilesSHA256']==engine_build['sourceFilesSHA256']
for name,expected in engine_native['sourceFilesSHA256'].items():
    assert digest(HERE/name)==expected,'Stale full-engine probe source: '+name
assert engine_native['nativeHost']['helperSHA256']==digest(HERE/'native_host.py')
assert engine_native['bootHarnessSHA256']==digest(ROOT/'analysis/emulator-tools/test_azera_boot.py')
assert engine_native['grammarManifestSHA256']==digest(OUT/'speech-dialogue-fixtures.json')
assert engine_native['grammarProducerSHA256']==digest(HERE/'prepare-speech-dialogue-fixtures.py')
assert engine_native['resourceManifestSHA256']==digest(OUT/'speech-ppl-fixtures.json')
assert engine_native['resourceProducerSHA256']==digest(HERE/'prepare-speech-ppl-fixtures.py')
for name,fixture in engine_native['fixtureFiles'].items():
    assert digest(ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK'/name)==fixture['sha256']
for font in engine_native['externalVoiceFonts'].values():
    assert digest(Path(font['source']))==font['sha256']==digest(Path(font['copy']))
assert engine_native['phonebookFixture']['sha256']==digest(ROOT/'My Device/DiskA3/ASR/PhoneBook.asr')
assert not engine_native['phonebookFixture']['contentsLogged']
assert engine_native['boot']['romSha256']=='3e71b7a72255a7688926314886c76b232c0c39ebaf514cd7c09866d6f996497c'
assert engine_native['boot']['stoppedOnPrivateCompletion'] and not engine_native['boot']['fatalReported'] and not engine_native['privateExceptions']
assert not engine_native['physicalHardwareTested'] and not engine_native['controllerIntegrated'] and not engine_native['nativeNameFunctionInvoked']
assert engine_native['passed'] and engine_native['speechEngineInitialized'] and engine_native['nativeDialogueDeviceEvidence']
assert engine_native['outcome']=='PASS engine native T215 S0 E0 K0 R1 N0 P1 A0 I0 O0 F0 B5120 Z4096 G0 V0 Q0 J0 U0 H0 D0'
dialogue_native=read('speech-dialogue-native-validation.json');dialogue_build=read('speech-dialogue-test-build-validation.json');dialogue_resources=read('speech-dialogue-fixtures.json')
assert dialogue_native['stableBytesVerified']
assert dialogue_native['probeSHA256']==dialogue_build['sha256']==digest(OUT/'GMarketSpeechDialogueTest.exe')
assert dialogue_native['producerSHA256']==digest(HERE/'run-speech-dialogue-native.py')
assert dialogue_native['sourceFilesSHA256']==dialogue_build['sourceFilesSHA256']
for name,expected in dialogue_native['sourceFilesSHA256'].items():
    assert digest(HERE/name)==expected,'Stale native dialogue source: '+name
assert dialogue_native['nativeHost']['helperSHA256']==digest(HERE/'native_host.py')
assert dialogue_native['bootHarnessSHA256']==digest(ROOT/'analysis/emulator-tools/test_azera_boot.py')
assert dialogue_native['grammarManifestSHA256']==digest(OUT/'speech-dialogue-fixtures.json')
assert dialogue_native['grammarProducerSHA256']==dialogue_resources['producerSHA256']==digest(HERE/'prepare-speech-dialogue-fixtures.py')
assert dialogue_resources['headerSHA256']==digest(HERE/'speech-dialogue-fixtures.h')
assert dialogue_native['resourceManifestSHA256']==digest(OUT/'speech-ppl-fixtures.json')
assert dialogue_native['resourceProducerSHA256']==digest(HERE/'prepare-speech-ppl-fixtures.py')
for name,fixture in dialogue_native['fixtureFiles'].items():
    assert digest(ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK'/name)==fixture['sha256']
for font in dialogue_native['externalVoiceFonts'].values():
    assert digest(Path(font['source']))==font['sha256']==digest(Path(font['copy']))
assert dialogue_native['boot']['romSha256']=='3e71b7a72255a7688926314886c76b232c0c39ebaf514cd7c09866d6f996497c'
assert dialogue_native['boot']['stoppedOnPrivateCompletion'] and not dialogue_native['boot']['fatalReported'] and not dialogue_native['privateExceptions']
assert not dialogue_native['speechEngineInitialized'] and not dialogue_native['physicalHardwareTested'] and not dialogue_native['controllerIntegrated'] and not dialogue_native['nativeNameFunctionInvoked']
assert dialogue_native['passed'] and dialogue_native['nativeDialogueDeviceEvidence']
assert dialogue_native['outcome']=='PASS dialogue native T211 S0 E0 K0 R1 N0 P1 A0 I0 O0 F0 B5120 Z4096'

vde=read('speech-vde-arm-validation.json')
assert vde['passed'] and vde['compiledARM'] and len(vde['originalResourceCases'])==2
assert vde['producerSHA256']==digest(HERE/'validate-speech-vde.py')
for name,expected in vde['sourceFilesSHA256'].items():
    assert digest(HERE/name)==expected,'Stale dialogue-device callback source: '+name
assert vde['originalVoiceHandlerSHA256']==digest(ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/HGAVoiceHandler.exe')
assert not vde['speechEngineInitialized'] and not vde['controllerIntegrated'] and not vde['physicalHardwareTested']
ppl_native=read('speech-ppl-native-validation.json');ppl_build=read('speech-ppl-test-build-validation.json');ppl_resources=read('speech-ppl-fixtures.json')
assert ppl_native['passed'] and ppl_native['stableBytesVerified'] and ppl_native['nativeConfiguredPromptHandleEvidence']
assert ppl_native['outcome']=='PASS PPL native T117 S0 E0 K0 R1 N0 P1 A0 I0 O0 F0 B4096 Z4096'
assert ppl_native['nativeRootCreationEvidence'] and ppl_native['nativePlainPromptHandleEvidence'] and ppl_native['partialRootNameGuardEvidence']
assert not ppl_native['speechEngineInitialized'] and not ppl_native['nativeNameFunctionInvoked'] and not ppl_native['physicalHardwareTested'] and not ppl_native['controllerIntegrated']
assert ppl_native['probeSHA256']==ppl_build['sha256']==digest(OUT/'GMarketSpeechPplTest.exe')
assert ppl_native['producerSHA256']==digest(HERE/'run-speech-ppl-native.py')
assert ppl_native['sourceFilesSHA256']==ppl_build['sourceFilesSHA256']
for name,expected in ppl_native['sourceFilesSHA256'].items():
    assert digest(HERE/name)==expected,'Stale configured PPL source: '+name
assert ppl_native['nativeHost']['helperSHA256']==digest(HERE/'native_host.py')
assert ppl_native['bootHarnessSHA256']==digest(ROOT/'analysis/emulator-tools/test_azera_boot.py')
assert ppl_native['resourceManifestSHA256']==digest(OUT/'speech-ppl-fixtures.json')
assert ppl_native['resourceProducerSHA256']==ppl_resources['producerSHA256']==digest(HERE/'prepare-speech-ppl-fixtures.py')
assert ppl_resources['headerSHA256']==digest(HERE/'speech-ppl-fixtures.h')
for name,fixture in ppl_native['fixtureFiles'].items():
    assert digest(ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK'/name)==fixture['sha256']
for font in ppl_native['externalVoiceFonts'].values():
    assert digest(Path(font['source']))==font['sha256']==digest(Path(font['copy']))
assert ppl_native['boot']['romSha256']=='3e71b7a72255a7688926314886c76b232c0c39ebaf514cd7c09866d6f996497c'
assert ppl_native['boot']['stoppedOnPrivateCompletion'] and not ppl_native['boot']['fatalReported'] and not ppl_native['privateExceptions']
root_native=read('speech-root-native-validation.json');root_build=read('speech-root-test-build-validation.json')
assert root_native['passed'] and root_native['stableBytesVerified']
assert root_native['nativeRootCreationEvidence'] and root_native['nativePlainPromptHandleEvidence'] and root_native['partialRootNameGuardEvidence']
assert not root_native['nativeConfiguredPromptHandleEvidence'] and not root_native['nativeNameFunctionInvoked'] and not root_native['speechEngineInitialized']
assert not root_native['physicalHardwareTested'] and not root_native['controllerIntegrated']
assert root_native['probeSHA256']==root_build['sha256']==digest(OUT/'GMarketSpeechRootTest.exe')
assert root_native['sourceFilesSHA256']==root_build['sourceFilesSHA256']
for name,expected in root_native['sourceFilesSHA256'].items():
    assert digest(HERE/name)==expected,'Stale root probe source: '+name
assert root_native['producerSHA256']==digest(HERE/'run-speech-root-native.py')
assert root_native['nativeHost']['helperSHA256']==digest(HERE/'native_host.py')
for name,fixture in root_native['fixtureFiles'].items():
    assert digest(ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK'/name)==fixture['sha256']
assert root_native['boot']['romSha256']=='3e71b7a72255a7688926314886c76b232c0c39ebaf514cd7c09866d6f996497c'
assert root_native['boot']['stoppedOnPrivateCompletion'] and not root_native['boot']['fatalReported'] and not root_native['privateExceptions']
file_contract_path=ROOT/'analysis/bluetooth-re/speech-file-contract-validation.json'
file_contract=json.loads(file_contract_path.read_text())
assert file_contract['passed'] and file_contract['caseCount']==5
assert file_contract['producerSHA256']==digest(ROOT/'analysis/bluetooth-re/validate_speech_file_contract.py')
assert file_contract['originalSHA256']==digest(ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/speechpak_hyundai_api.dll')
name_binding=read('speech-name-arm-validation.json')
name_contract_path=ROOT/'analysis/bluetooth-re/speech-name-contract-validation.json'
name_contract=json.loads(name_contract_path.read_text())
assert name_binding['passed'] and name_binding['compiledARM'] and name_contract['passed']
assert name_binding['producerSHA256']==digest(HERE/'validate-speech-name.py')
assert name_binding['originalContractSHA256']==digest(name_contract_path)
assert name_contract['producerSHA256']==digest(ROOT/'analysis/bluetooth-re/validate_speech_name_contract.py')
assert name_binding['originals']==name_contract['originals']
for name,expected in name_binding['originals'].items():
    assert digest(ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK'/name)==expected
for name,expected in name_binding['sourceFilesSHA256'].items():
    assert digest(HERE/name)==expected,'Stale speech name source: '+name
name_native=read('speech-name-native-validation.json');name_build=read('speech-name-test-build-validation.json')
assert name_native['passed'] and name_native['stableBytesVerified'] and name_native['nativeExportBindingEvidence'] and name_native['secondaryReferenceEvidence']
assert name_native['outcome']=='PASS name native binding T42 S0 E0 K0'
assert name_native['probeSHA256']==name_build['sha256']==digest(OUT/'GMarketSpeechNameTest.exe')
assert name_native['sourceFilesSHA256']==name_build['sourceFilesSHA256']
for name,expected in name_native['sourceFilesSHA256'].items():
    assert digest(HERE/name)==expected,'Stale native speech name source: '+name
for name,expected in name_native['fixtureFiles'].items():
    assert digest(ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK'/name)==expected['sha256']
assert name_native['producerSHA256']==digest(HERE/'run-speech-name-native.py')
assert name_native['nativeHost']['helperSHA256']==digest(HERE/'native_host.py')
assert name_native['boot']['romSha256']=='3e71b7a72255a7688926314886c76b232c0c39ebaf514cd7c09866d6f996497c'
assert name_native['boot']['stoppedOnPrivateCompletion'] and not name_native['boot']['fatalReported'] and not name_native['privateExceptions']
assert not name_native['nativeNameFunctionInvoked'] and not name_native['speechEngineInitialized'] and not name_native['controllerIntegrated'] and not name_native['physicalHardwareTested']
prompts=read('speech-prompts-arm-validation.json')
generic_contract_path=ROOT/'analysis/bluetooth-re/speech-generic-contract-validation.json'
generic_contract=json.loads(generic_contract_path.read_text())
assert prompts['passed'] and prompts['compiledARM'] and generic_contract['passed']
assert prompts['originalReplayCases']==generic_contract['caseCount']==96
assert prompts['producerSHA256']==digest(HERE/'validate-speech-prompts.py')
for name,expected in prompts['sourceFilesSHA256'].items():
    assert digest(HERE/name)==expected,'Stale generic prompt source: '+name
assert prompts['originalContractSHA256']==digest(generic_contract_path)
assert prompts['originalVoiceHandlerSHA256']==generic_contract['originalSHA256']==digest(ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/HGAVoiceHandler.exe')
assert generic_contract['producerSHA256']==digest(ROOT/'analysis/bluetooth-re/validate_speech_generic_contract.py')
assert not prompts['speechEngineInitialized'] and not prompts['controllerIntegrated'] and not prompts['physicalHardwareTested']
dialogue=read('speech-dialogue-arm-validation.json')
dialogue_contract_path=ROOT/'analysis/bluetooth-re/speech-dialogue-contract-validation.json'
dialogue_contract=json.loads(dialogue_contract_path.read_text())
assert dialogue['passed'] and dialogue['compiledARM'] and dialogue_contract['passed']
assert dialogue['originalReplaySteps']==dialogue_contract['caseCount']==105
assert len(dialogue_contract['rules'])==42
assert dialogue['producerSHA256']==digest(HERE/'validate-speech-dialogue.py')
for name,expected in dialogue['sourceFilesSHA256'].items():
    assert digest(HERE/name)==expected,'Stale speech dialogue source: '+name
assert dialogue['originalContractSHA256']==digest(dialogue_contract_path)
assert dialogue_contract['tableSHA256']==digest(HERE/'runtime/speech-dialogue-table.h')
assert dialogue['originalVoiceHandlerSHA256']==dialogue_contract['originalSHA256']==digest(ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/HGAVoiceHandler.exe')
assert dialogue_contract['producerSHA256']==digest(ROOT/'analysis/bluetooth-re/validate_speech_dialogue_contract.py')
assert not dialogue['speechEngineInitialized'] and not dialogue['controllerIntegrated'] and not dialogue['physicalHardwareTested']
vad=read('speech-vad-arm-validation.json')
vad_contract_path=ROOT/'analysis/bluetooth-re/speech-vad-contract-validation.json'
vad_contract=json.loads(vad_contract_path.read_text())
assert vad['passed'] and vad['compiledARM'] and vad_contract['passed']
assert vad['producerSHA256']==digest(HERE/'validate-speech-vad.py')
for name,expected in vad['sourceFilesSHA256'].items():
    assert digest(HERE/name)==expected,'Stale VAD callback source: '+name
assert vad['originalContractSHA256']==digest(vad_contract_path)
assert vad['originalVoiceHandlerSHA256']==vad_contract['originalSHA256']==digest(ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/HGAVoiceHandler.exe')
assert vad_contract['producerSHA256']==digest(ROOT/'analysis/bluetooth-re/validate_speech_vad_contract.py')
assert not vad['speechEngineInitialized'] and not vad['controllerIntegrated'] and not vad['physicalHardwareTested']
vad_native=read('speech-vad-native-validation.json');vad_build=read('speech-vad-test-build-validation.json')
assert vad_native['passed'] and vad_native['stableBytesVerified'] and vad_native['callbackTableNativeTested']
assert vad_native['tagPersistenceEvidence'] and vad_native['numberDeliveryEvidence']
assert vad_native['outcome']=='PASS VAD native store T41 S0 E0 K13'
assert vad_native['probeSHA256']==vad_build['sha256']==digest(OUT/'GMarketSpeechVadTest.exe')
assert vad_native['sourceFilesSHA256']==vad_build['sourceFilesSHA256']
for name,expected in vad_native['sourceFilesSHA256'].items():
    assert digest(HERE/name)==expected,'Stale VAD native source: '+name
assert vad_native['producerSHA256']==digest(HERE/'run-speech-vad-native.py')
assert vad_native['nativeHost']['helperSHA256']==digest(HERE/'native_host.py')
assert vad_native['boot']['romSha256']=='3e71b7a72255a7688926314886c76b232c0c39ebaf514cd7c09866d6f996497c'
assert vad_native['boot']['stoppedOnPrivateCompletion'] and not vad_native['boot']['fatalReported'] and not vad_native['privateExceptions']
assert not vad_native['physicalHardwareTested'] and not vad_native['speechEngineInitialized'] and not vad_native['controllerIntegrated'] and not vad_native['powerLossDurabilityTested']
events=read('speech-events-arm-validation.json')
event_contract_path=ROOT/'analysis/bluetooth-re/speech-stream-contract-validation.json'
event_contract=json.loads(event_contract_path.read_text())
assert events['passed'] and events['compiledARM'] and event_contract['passed']
assert events['producerSHA256']==digest(HERE/'validate-speech-events.py')
for name,expected in events['sourceFilesSHA256'].items():
    assert digest(HERE/name)==expected,'Stale speech event source: '+name
assert events['originalContractSHA256']==digest(event_contract_path)
assert events['originalVoiceHandlerSHA256']==event_contract['originalSHA256']==digest(ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/HGAVoiceHandler.exe')
assert event_contract['producerSHA256']==digest(ROOT/'analysis/bluetooth-re/validate_speech_stream_contract.py')
assert not events['speechEngineInitialized'] and not events['controllerIntegrated'] and not events['physicalHardwareTested']
signal=read('camera-signal-arm-validation.json');video=read('video-contract-validation.json')
assert signal['passed'] and signal['compiledARM'] and video['passed']
assert signal['producerSHA256']==digest(HERE/'validate-camera-signal.py')
for name,expected in signal['sourceFilesSHA256'].items():
    assert digest(HERE/name)==expected,'Stale camera signal source: '+name
assert signal['originalLibVideoSHA256']==video['originalSHA256']==digest(ROOT/'My Device/DiskA/application/AV/LibVideo.dll')
assert signal['originalContractSHA256']==digest(OUT/'video-contract-validation.json')
assert video['producerSHA256']==digest(ROOT/'analysis/bluetooth-re/validate_video_contract.py')
vehicle=read('vehicle-arm-validation.json')
assert vehicle['passed'] and vehicle['compiledARM']
assert vehicle['producerSHA256']==digest(HERE/'validate-vehicle.py')
for name,expected in vehicle['sourceFilesSHA256'].items():
    assert digest(HERE/name)==expected,'Stale vehicle observation source: '+name
assert vehicle['originalLibSystemSHA256']==digest(ROOT/'My Device/DiskA/application/AV/LibSystem.dll')
vehicle_ui=read('vehicle-ui-arm-validation.json')
assert vehicle_ui['passed'] and vehicle_ui['compiledARM'] and vehicle_ui['caseCount']==578
assert vehicle_ui['producerSHA256']==digest(HERE/'validate-vehicle-ui.py')
for name,expected in vehicle_ui['sourceFilesSHA256'].items():
    assert digest(HERE/name)==expected,'Stale Vehicle page source: '+name
transport_enum=re.search(r'enum \{ GM_TRANSPORT_DISABLED.*?\};',(HERE/'runtime/ce-runtime.c').read_text(),re.S).group()
assert vehicle_ui['transportEnumSHA256']==hashlib.sha256(transport_enum.encode()).hexdigest()
assert not vehicle_ui['nativeQueuedMimDelivery'] and not vehicle_ui['physicalReadiness']
capture=read('pcm-in-arm-validation.json');capture_build=read('pcm-in-test-build-validation.json')
assert capture['passed'] and capture['compiledARM']
assert capture['originalSdkConstructorChainedToMaintainedCallbacks']
assert capture['caseCount']==241 and capture['originalSdkReadChainedToMaintainedCallbacks']
assert capture['originalSdkSHA256']==digest(ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/speechpak_hyundai_api.dll')
assert capture['producerSHA256']==digest(HERE/'validate-pcm-in.py')
for name,expected in capture['sourceFilesSHA256'].items():
    assert digest(HERE/name)==expected,'Stale microphone ownership source: '+name
assert capture['originalAudioInSHA256']==digest(ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/audioin.dll')
assert capture['originalContractSHA256']==digest(ROOT/'analysis/bluetooth-re/speech-input-contract-validation.json')
assert capture_build['sha256']==digest(OUT/'GMarketPcmInTest.exe')
for name,expected in capture_build['sourceFilesSHA256'].items():
    assert digest(HERE/name)==expected,'Stale microphone probe source: '+name
capture_native=read('pcm-in-native-validation.json')
assert capture_native['stableBytesVerified']
assert capture_native['probeSHA256']==capture_build['sha256']
assert capture_native['sourceFilesSHA256']==capture_build['sourceFilesSHA256']
assert capture_native['producerSHA256']==digest(HERE/'run-pcm-in-native.py')
assert capture_native['nativeHost']['helperSHA256']==digest(HERE/'native_host.py')
assert capture_native['boot']['romSha256']=='3e71b7a72255a7688926314886c76b232c0c39ebaf514cd7c09866d6f996497c'
assert capture_native['boot']['stoppedOnPrivateCompletion'] and not capture_native['boot']['fatalReported'] and not capture_native['privateExceptions']
assert not capture_native['physicalHardwareTested'] and not capture_native['speechEngineInitialized']
assert not capture_native['controllerIntegrated'] and not capture_native['sampleDataStored']
# Seal failed frame capture as failure; cleanup evidence is a separate claim.
if capture_native['passed']:
    assert capture_native['frameCompletionEvidence']
else:
    assert capture_native['nativeOpenStartTimeoutCleanupEvidence']
assert not capture_native['syntheticADCInput']
assert not capture_native['boot']['syntheticMicrophoneFixture']
capture_fixture=read('pcm-in-fixture-native-validation.json')
capture_guard=read('pcm-in-fixture-guard-validation.json')
assert capture_fixture['passed'] and capture_fixture['frameCompletionEvidence']
assert capture_fixture['syntheticADCInput'] and capture_fixture['syntheticADCTraceEvidence']
assert capture_fixture['boot']['syntheticMicrophoneFixture'] and capture_fixture['stableBytesVerified']
assert capture_fixture['probeSHA256']==capture_build['sha256']
assert capture_fixture['sourceFilesSHA256']==capture_build['sourceFilesSHA256']
assert capture_fixture['producerSHA256']==digest(HERE/'run-pcm-in-native.py')
assert capture_fixture['nativeHost']['helperSHA256']==digest(HERE/'native_host.py')
assert capture_fixture['boot']['romSha256']==capture_native['boot']['romSha256']
assert capture_fixture['boot']['stoppedOnPrivateCompletion'] and not capture_fixture['boot']['fatalReported'] and not capture_fixture['privateExceptions']
assert not capture_fixture['physicalHardwareTested'] and not capture_fixture['speechEngineInitialized']
assert not capture_fixture['controllerIntegrated'] and not capture_fixture['sampleDataStored']
assert capture_fixture['emulatorSHA256']==capture_native['emulatorSHA256']
assert capture_fixture['emulatorSourceFilesSHA256']==capture_native['emulatorSourceFilesSHA256']
for name,expected in capture_fixture['emulatorSourceFilesSHA256'].items():
    assert digest(ROOT/name)==expected,'Stale ADC fixture source: '+name
assert capture_guard['passed'] and capture_guard['stableBytesVerified']
assert capture_guard['producerSHA256']==digest(HERE/'validate-pcm-in-fixture.py')
assert capture_guard['fixtureSourceSHA256']==digest(ROOT/'analysis/emulator-tools/cerf-source/cerf/socs/omap3530/omap3530_sdma_base.cpp')
checks={name:read(name) for name in ('build-validation.json','manager-build-validation.json','arm-validation.json',
    'maintenance-arm-validation.json','bootstrap-arm-validation.json','status-init-arm-validation.json','stream-arm-validation.json','lifecycle-arm-validation.json','mim-arm-validation.json','legacy-arm-validation.json','nav-owner-arm-validation.json','mim-native-validation.json','mim-test-build-validation.json','controller-arm-validation.json','controller-native-validation.json','controller-test-build-validation.json','nav-native-validation.json','nav-test-build-validation.json','native-validation.json','maintenance-native-validation.json','replacement-contract.json')}
host_validation=read('native-host-validation.json')
assert host_validation['passed']
assert host_validation['helperSHA256']==digest(HERE/'native_host.py')
assert host_validation['producerSHA256']==digest(HERE/'validate-native-host.py')
for name in ('controller-native-validation.json','mim-native-validation.json','native-validation.json','maintenance-native-validation.json'):
    assert checks[name]['nativeHost']['helperSHA256']==digest(HERE/'native_host.py'),'Stale native host evidence: '+name
assert checks['controller-native-validation.json']['vehicleCoreInjectionTested']
assert checks['build-validation.json']['sha256']==app
assert checks['manager-build-validation.json']['sha256']==manager
assert checks['controller-native-validation.json']['passed']
assert checks['controller-arm-validation.json']['passed']
nav_voice=read('nav-voice-arm-validation.json')
assert nav_voice['passed']
assert nav_voice['navVoiceSHA256']==digest(HERE/'runtime/nav-voice.c')
assert nav_voice['navVoiceHeaderSHA256']==digest(HERE/'runtime/nav-voice.h')
assert nav_voice['originalNavigationSHA256']==digest(ROOT/'My Device/DiskA/application/NAVI/HMA2Navi.exe')
assert nav_voice['originalVoiceSHA256']==digest(ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/HGAVoiceHandler.exe')
speech=read('speech-use-arm-validation.json')
vui=read('vui-use-arm-validation.json')
assert vui['passed'] and vui['compiledARM'] and vui['caseCount']==177
assert vui['producerSHA256']==digest(HERE/'validate-vui-use.py')
for name,value in vui['sourceFilesSHA256'].items():assert value==digest(HERE/name),name
assert vui['originalVoiceSHA256']==digest(ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/HGAVoiceHandler.exe')
assert not vui['controllerIntegrated'] and not vui['physicalHardwareTested']
vui_native=read('vui-route-native-validation.json');vui_build=read('vui-route-test-build-validation.json')
assert vui_native['passed'] and vui_native['wireFramesVerified'] and vui_native['nativeMimVuiWritesTested']
assert vui_native['noGrantTimeoutControlTested'] and vui_native['injectedVuiReplySequenceTested']
assert vui_native['outcome']=='PASS VUI route MIM timeout fixture release close 10'
assert vui_native['applicationPackets']==['eb02fe64','eb02fe64','d004fd040503','d002fd05']
assert vui_native['sourceFilesSHA256']==vui_build['sourceFilesSHA256']
for name,value in vui_native['sourceFilesSHA256'].items():assert value==digest(HERE/name),name
assert vui_native['probeSHA256']==vui_build['sha256']==digest(OUT/'GMarketVuiRouteTest.exe')
assert vui_native['producerSHA256']==digest(HERE/'run-vui-route-native.py')
assert vui_native['bootHarnessSHA256']==digest(ROOT/'analysis/emulator-tools/test_azera_boot.py')
assert vui_native['nativeHost']['helperSHA256']==digest(HERE/'native_host.py')
assert vui_native['emulatorSHA256']==digest(Path(vui_native['boot']['host']))
assert vui_native['consoleSHA256']==digest(OUT/'vui-route-native-console.txt')
assert vui_native['bootLogSHA256']==digest(OUT/'vui-route-native-boot.log')
assert vui_native['boot']['romSha256']=='3e71b7a72255a7688926314886c76b232c0c39ebaf514cd7c09866d6f996497c'
assert vui_native['boot']['stoppedOnPrivateCompletion'] and not vui_native['boot']['stoppedAfterDeadline']
assert not vui_native['privateExceptions'] and not vui_native['boot']['fatalReported']
assert not vui_native['vuiRepliesThroughMimTested'] and not vui_native['physicalHardwareTested'] and not vui_native['mainAppBound']
vui_shutdown=read('vui-shutdown-native-validation.json');vui_shutdown_build=read('vui-shutdown-test-build-validation.json')
assert vui_shutdown['passed'] and vui_shutdown['nativeGrantedShutdownReleaseTested'] and vui_shutdown['nativeReleaseBeforeMimCloseTested'] and vui_shutdown['nativePeerThreadJoined']
assert vui_shutdown['outcome']=='PASS VUI worker granted shutdown release close 08'
assert vui_shutdown['wireFramesVerified'] and vui_shutdown['applicationPackets']==['eb02fe64','d004fd040503','d002fd05']
assert vui_shutdown['probeSHA256']==vui_shutdown_build['sha256']==digest(OUT/'GMarketVuiShutdownTest.exe')
assert vui_shutdown['sourceFilesSHA256']==vui_shutdown_build['sourceFilesSHA256']
for name,value in vui_shutdown['sourceFilesSHA256'].items():assert value==digest(HERE/name),name
for name in ('runtime/ce-runtime.c','runtime/vui-use.c','runtime/vui-route.c'):
 assert vui_shutdown['sourceFilesSHA256'][name]==checks['build-validation.json']['sourceFilesSHA256'][name]
assert vui_shutdown['producerSHA256']==digest(HERE/'run-vui-shutdown-native.py')
assert vui_shutdown['nativeHost']['helperSHA256']==digest(HERE/'native_host.py')
assert vui_shutdown['bootHarnessSHA256']==digest(ROOT/'analysis/emulator-tools/test_azera_boot.py')
assert vui_shutdown['emulatorSHA256']==digest(Path(vui_shutdown['boot']['host']))
assert vui_shutdown['consoleSHA256']==digest(OUT/'vui-shutdown-native-console.txt') and vui_shutdown['bootLogSHA256']==digest(OUT/'vui-shutdown-native-boot.log')
assert vui_shutdown['boot']['romSha256']=='3e71b7a72255a7688926314886c76b232c0c39ebaf514cd7c09866d6f996497c'
assert vui_shutdown['boot']['stoppedOnPrivateCompletion'] and not vui_shutdown['boot']['stoppedAfterDeadline'] and not vui_shutdown['boot']['fatalReported'] and not vui_shutdown['privateExceptions']
assert vui_shutdown['replyRingFixture'] and not vui_shutdown['vuiRepliesThroughMimTested'] and not vui_shutdown['physicalHardwareTested'] and not vui_shutdown['mainUiSpeechActivated']
assert speech['passed'] and speech['compiledARM']
for name,key in (('runtime/speech-use.c','speechUseSHA256'),('runtime/speech-use.h','speechUseHeaderSHA256'),('runtime/protocol.h','protocolSHA256'),('validate-speech-use.py','validatorSHA256')):
    assert speech[key]==digest(HERE/name),'Stale speech-use evidence: '+name
assert speech['originalVoiceSHA256']==digest(ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/HGAVoiceHandler.exe')
speech_body=read('speech-body-arm-validation.json')
assert speech_body['passed'] and speech_body['compiledARM']
for name,expected in speech_body['sourceFilesSHA256'].items():
    assert digest(HERE/name)==expected,'Stale speech-body evidence: '+name
assert speech_body['originalVoiceSHA256']==digest(ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/HGAVoiceHandler.exe')
pcm=read('pcm-out-arm-validation.json')
output=read('speech-output-arm-validation.json')
assert output['originalSdkOutputChained'] and output['caseCount']==147
assert output['originalSdkSHA256']==digest(ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/speechpak_hyundai_api.dll')
output_native=read('speech-output-native-validation.json')
output_build=read('speech-output-test-build-validation.json')
assert output['passed'] and output['compiledARM']
for name,expected in output['sourceFilesSHA256'].items():
    assert digest(HERE/name)==expected,'Stale speech output source: '+name
assert output['originalAudioOutSHA256']==digest(ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/audioout.dll')
assert output['originalContractSHA256']==digest(ROOT/'analysis/bluetooth-re/speech-output-contract-validation.json')
assert output_native['passed'] and output_native['driverCompletionEvidence'] and output_native['callbackTableNativeTested']
assert output_native['partialTailDrainingVerified']
assert output_native['stableBytesVerified'] and output_native['syntheticSoundUseGrant']
assert output_native['probeSHA256']==output_build['sha256']==digest(OUT/'GMarketSpeechOutputTest.exe')
assert output_native['producerSHA256']==digest(HERE/'run-speech-output-native.py')
assert output_native['nativeHost']['helperSHA256']==digest(HERE/'native_host.py')
assert output_native['sourceFilesSHA256']==output_build['sourceFilesSHA256']
for name,expected in output_native['sourceFilesSHA256'].items():
    assert digest(HERE/name)==expected,'Stale native speech output source: '+name
assert output_native['boot']['romSha256']=='3e71b7a72255a7688926314886c76b232c0c39ebaf514cd7c09866d6f996497c'
assert output_native['boot']['stoppedOnPrivateCompletion'] and not output_native['boot']['fatalReported'] and not output_native['privateExceptions']
assert not output_native['controllerIntegrated'] and not output_native['speechEngineInitialized'] and not output_native['physicalHardwareTested']
assets=read('speech-assets-arm-validation.json')
engine=read('speech-engine-arm-validation.json')
services=read('speech-services-arm-validation.json')
assert services['passed'] and services['compiledARM']
for name,expected in services['sourceFilesSHA256'].items():
    assert digest(HERE/name)==expected,'Stale speech service evidence: '+name
assert services['originalVoiceSHA256']==digest(ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/HGAVoiceHandler.exe')
assert not services['controllerIntegrated'] and not services['nativeEngineInitialized'] and not services['physicalHardwareTested']
store=read('speech-store-arm-validation.json');store_ce=read('speech-store-ce-arm-validation.json')
store_native=read('speech-store-native-validation.json');store_build=read('speech-store-test-build-validation.json')
for report in (store,store_ce):
    assert report['passed'] and report['compiledARM']
    for name,expected in report['sourceFilesSHA256'].items():
        assert digest(HERE/name)==expected,'Stale speech store evidence: '+name
assert store_native['passed'] and store_native['stableBytesVerified']
assert store_native['probeSHA256']==store_build['sha256']==digest(OUT/'GMarketSpeechStoreTest.exe')
assert store_native['producerSHA256']==digest(HERE/'run-speech-store-native.py')
assert store_native['sourceFilesSHA256']==store_build['sourceFilesSHA256']
for name,expected in store_native['sourceFilesSHA256'].items():
    assert digest(HERE/name)==expected,'Stale native speech store source: '+name
assert store_native['boot']['romSha256']=='3e71b7a72255a7688926314886c76b232c0c39ebaf514cd7c09866d6f996497c'
assert store_native['boot']['stoppedOnPrivateCompletion'] and not store_native['boot']['fatalReported'] and not store_native['privateExceptions']
assert not store_native['controllerIntegrated'] and not store_native['speechEngineInitialized'] and not store_native['physicalHardwareTested']
library=read('speech-library-arm-validation.json');library_native=read('speech-library-native-validation.json');library_build=read('speech-library-test-build-validation.json')
assert library['passed'] and library['compiledARM'] and library_native['passed'] and library_native['stableBytesVerified']
for name,expected in library['sourceFilesSHA256'].items():
    assert digest(HERE/name)==expected,'Stale speech library evidence: '+name
assert library['originalDLLSHA256']==digest(ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/speechpak_hyundai_api.dll')
assert library_native['probeSHA256']==library_build['sha256']==digest(OUT/'GMarketSpeechLibraryTest.exe')
assert library_native['producerSHA256']==digest(HERE/'run-speech-library-native.py')
assert library_native['sourceFilesSHA256']==library_build['sourceFilesSHA256']
for name,expected in library_native['sourceFilesSHA256'].items():
    assert digest(HERE/name)==expected,'Stale native speech library source: '+name
for name,fixture in library_native['fixtureFiles'].items():
    path=ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK'/name
    assert digest(path)==fixture['sha256'] and path.stat().st_size==fixture['bytes']
assert library_native['boot']['romSha256']=='3e71b7a72255a7688926314886c76b232c0c39ebaf514cd7c09866d6f996497c'
assert library_native['boot']['stoppedOnPrivateCompletion'] and not library_native['boot']['fatalReported'] and not library_native['privateExceptions']
assert engine['passed'] and engine['compiledARM']
for name,expected in engine['sourceFilesSHA256'].items():
    assert digest(HERE/name)==expected,'Stale speech engine evidence: '+name
assert engine['originalVoiceSHA256']==digest(ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/HGAVoiceHandler.exe')
assert assets['passed'] and assets['compiledARM']
for name,expected in assets['sourceFilesSHA256'].items():
    assert digest(HERE/name)==expected,'Stale speech asset evidence: '+name
assert assets['originalVoiceSHA256']==digest(ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/HGAVoiceHandler.exe')
asset_native=read('speech-assets-native-validation.json');asset_build=read('speech-assets-test-build-validation.json')
assert asset_native['passed'] and asset_native['stableBytesVerified']
assert asset_native['probeSHA256']==asset_build['sha256']==digest(OUT/'GMarketSpeechAssetsTest.exe')
assert asset_native['producerSHA256']==digest(HERE/'run-speech-assets-native.py')
assert asset_native['sourceFilesSHA256']==asset_build['sourceFilesSHA256']
for name,expected in asset_native['sourceFilesSHA256'].items():
    assert digest(HERE/name)==expected,'Stale native speech asset source: '+name
for name,fixture in asset_native['fixtureFiles'].items():
    path=ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/data/enu/speechpak/cnc'/name
    assert digest(path)==fixture['sha256'] and path.stat().st_size==fixture['bytes']
assert asset_native['boot']['romSha256']=='3e71b7a72255a7688926314886c76b232c0c39ebaf514cd7c09866d6f996497c'
assert asset_native['boot']['stoppedOnPrivateCompletion'] and not asset_native['boot']['fatalReported'] and not asset_native['privateExceptions']
assert pcm['passed'] and pcm['compiledARM']
for name,expected in pcm['sourceFilesSHA256'].items():
    assert digest(HERE/name)==expected,'Stale PCM owner evidence: '+name
assert pcm['originalAudioOutSHA256']==digest(ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/audioout.dll')
pcm_native=read('pcm-native-validation.json');pcm_build=read('pcm-test-build-validation.json')
assert pcm_native['probeSHA256']==pcm_build['sha256']
assert pcm_native['producerSHA256']==digest(HERE/'run-pcm-native.py')
assert pcm_native['sourceFilesSHA256']==pcm_build['sourceFilesSHA256']
for name,expected in pcm_native['sourceFilesSHA256'].items():
    assert digest(HERE/name)==expected,'Stale native PCM source: '+name
assert pcm_native['boot']['romSha256']=='3e71b7a72255a7688926314886c76b232c0c39ebaf514cd7c09866d6f996497c'
assert pcm_native['boot']['stoppedOnPrivateCompletion'] and not pcm_native['boot']['fatalReported'] and not pcm_native['privateExceptions']
# Seal exact observations; driver completion does not establish speaker output.
if pcm_native['passed']:
    assert pcm_native['driverCompletionEvidence']
else:
    assert pcm_native['nativeOpenAndSubmissionEvidence'] and pcm_native['nativeTimeoutCleanupEvidence']
display=read('display-arm-validation.json');display_native=read('display-native-validation.json');display_build=read('display-test-build-validation.json')
assert display['passed'] and display_native['passed'] and display_native['exactByteRecipientReceiptEvidence']
assert display_native['probeSHA256']==display_build['sha256']
assert display_native['sourceFilesSHA256']==display_build['sourceFilesSHA256']
for name,expected in display_build['sourceFilesSHA256'].items():
    assert digest(HERE/name)==expected,'Stale display probe source: '+name
for name,key in (('runtime/display.c','displaySHA256'),('runtime/display.h','displayHeaderSHA256')):
    assert display[key]==display_native[key]==digest(HERE/name)
assert checks['status-init-arm-validation.json']['passed']
assert checks['status-init-arm-validation.json']['statusInitSHA256']==digest(HERE/'runtime/status-init.c')
assert checks['status-init-arm-validation.json']['statusInitHeaderSHA256']==digest(HERE/'runtime/status-init.h')
for name,expected in checks['controller-arm-validation.json']['sourceFilesSHA256'].items():
    assert digest(HERE/name)==expected,'Stale controller ARM source: '+name
assert checks['controller-native-validation.json']['probeSHA256']==checks['controller-test-build-validation.json']['sha256']
assert checks['controller-native-validation.json']['productionRuntimeSHA256']==digest(HERE/'runtime/ce-runtime.c')
assert checks['controller-native-validation.json']['ownershipGuardSHA256']==digest(HERE/'runtime/owners.c')
assert checks['controller-native-validation.json']['sourceFilesSHA256']==checks['controller-test-build-validation.json']['sourceFilesSHA256']
for name,expected in checks['controller-native-validation.json']['sourceFilesSHA256'].items():
    assert digest(HERE/name)==expected,'Stale controller probe source: '+name
for name,expected in checks['build-validation.json']['sourceFilesSHA256'].items():
    assert digest(HERE/name)==expected,'Stale application source: '+name
for name in ('arm-validation.json','maintenance-arm-validation.json','bootstrap-arm-validation.json','stream-arm-validation.json','mim-arm-validation.json','legacy-arm-validation.json','mim-native-validation.json','native-validation.json','maintenance-native-validation.json'):
    assert checks[name]['passed'],name
assert checks['nav-native-validation.json']['passed']
assert checks['nav-native-validation.json']['recipientReceiptEvidence']
route=read('nav-route-arm-validation.json')
assert route['passed'] and checks['nav-native-validation.json']['syntheticRouteRecipientReceiptEvidence']
for name,key in (('runtime/nav-route.c','navRouteSHA256'),('runtime/nav-route.h','navRouteHeaderSHA256')):
    assert route[key]==digest(HERE/name)
    assert checks['nav-owner-arm-validation.json'][key]==digest(HERE/name)
    assert checks['nav-native-validation.json'][key]==digest(HERE/name)
    assert checks['nav-test-build-validation.json']['sourceFilesSHA256'][name]==digest(HERE/name)
assert checks['nav-native-validation.json']['probeSHA256']==checks['nav-test-build-validation.json']['sha256']
assert checks['nav-native-validation.json']['legacySHA256']==digest(HERE/'runtime/legacy.c')
assert checks['nav-owner-arm-validation.json']['passed']
for name,key in (('runtime/nav-owner.c','navOwnerSHA256'),('runtime/nav-owner.h','navOwnerHeaderSHA256')):
    assert checks['nav-owner-arm-validation.json'][key]==digest(HERE/name)
    assert checks['nav-native-validation.json'][key]==digest(HERE/name)
    assert checks['nav-test-build-validation.json']['sourceFilesSHA256'][name]==digest(HERE/name)
for name,expected in checks['nav-test-build-validation.json']['sourceFilesSHA256'].items():
    assert digest(HERE/name)==expected,'Stale navigation probe source: '+name
assert checks['lifecycle-arm-validation.json']['passed']
assert checks['lifecycle-arm-validation.json']['productionCoreSHA256']==digest(HERE/'runtime/core.c')
assert checks['lifecycle-arm-validation.json']['productionLifecycleSHA256']==digest(HERE/'runtime/lifecycle.c')
assert checks['lifecycle-arm-validation.json']['productionLifecycleHeaderSHA256']==digest(HERE/'runtime/lifecycle.h')
assert checks['native-validation.json']['executableSHA256']==app
settings_native=checks['native-validation.json']
assert settings_native['nativeClockUiEditCancelApplyReadbackTested'] and settings_native['privateGuestClockRestored']
assert settings_native['privateClockSeedFixture'] and settings_native['nativeSystemInformationUiTested']
assert settings_native['nativeTimeZoneUiCancelApplyDstReadbackTested'] and settings_native['privateTimeZoneRestored']
assert settings_native['nativeClockFormatUiCancelSaveReadbackRestartTested'] and settings_native['privateClockFormatRestored']
assert settings_native['privateClockFormatSeedFixture']
assert settings_native['guestCompletedSettingsChecks']=='PASS standalone original-ROM lifecycle and IPC 32 checks 000000FF'
assert settings_native['nativeVehicleUiDisabledStateTested']
assert settings_native['sourceFilesSHA256']['ui/vehicle-status.c']==digest(HERE/'ui/vehicle-status.c')
assert settings_native['nativeBrightnessUiEditCancelApplyReadbackRestoreTested'] and settings_native['syntheticDisplayPeer']
assert settings_native['producerSHA256']==digest(HERE/'run-native.py')
assert settings_native['sourceFilesSHA256']==checks['build-validation.json']['sourceFilesSHA256']
clock_ui=read('clock-ui-arm-validation.json')
assert clock_ui['passed'] and clock_ui['compiledARM'] and clock_ui['caseCount']==53
assert clock_ui['producerScriptSHA256']==digest(HERE/'validate-clock-ui.py')
assert clock_ui['sourceFilesSHA256']=={'ui/clock.c':digest(HERE/'ui/clock.c')}
for report_name,source_name,producer_name,count,producer_key in (
    ('time-zone-arm-validation.json','ui/time-zone.c','validate-time-zone.py',66,'producerScriptSHA256'),
    ('clock-format-arm-validation.json','ui/clock-format.c','validate-clock-format.py',92,'producerSHA256')):
    settings_arm=read(report_name)
    assert settings_arm['passed'] and settings_arm['compiledARM'] and settings_arm['caseCount']==count
    assert settings_arm[producer_key]==digest(HERE/producer_name)
    assert settings_arm['sourceFilesSHA256']=={source_name:digest(HERE/source_name)}
for name in ('ui/clock.c','ui/system-info.c','ui/pages.c','ui/time-zone.c','ui/clock-format.c'):
    assert settings_native['sourceFilesSHA256'][name]==digest(HERE/name)
brightness_ui=read('brightness-ui-arm-validation.json')
assert brightness_ui['passed'] and brightness_ui['compiledARM'] and brightness_ui['caseCount']==339
assert brightness_ui['producerSHA256']==digest(HERE/'validate-brightness-ui.py')
for name,value in brightness_ui['sourceFilesSHA256'].items():
    assert value==digest(HERE/name) and settings_native['sourceFilesSHA256'][name]==value
brightness_settings_arm=read('brightness-settings-arm-validation.json')
assert brightness_settings_arm['passed'] and brightness_settings_arm['compiledARM'] and brightness_settings_arm['caseCount']==1058
assert brightness_settings_arm['producerSHA256']==digest(HERE/'validate-brightness-settings.py')
assert not brightness_settings_arm['nativeRegistryTested'] and not brightness_settings_arm['physicalHardwareTested'] and not brightness_settings_arm['automaticHardwareWrite']
for name,value in brightness_settings_arm['sourceFilesSHA256'].items():
    assert value==digest(HERE/name) and settings_native['sourceFilesSHA256'][name]==value
for name in ('ui/brightness-preference.c','runtime/brightness-settings.c','runtime/brightness-settings.h'):
    assert settings_native['sourceFilesSHA256'][name]==digest(HERE/name)
# Independent policy/research proof is preserved without claiming integration.
dimmer_path=HERE/'build/dimmer-tests/dimmer-validation.json'
dimmer=json.loads(dimmer_path.read_text())
assert digest(dimmer_path)==digest(OUT/'dimmer-arm-validation.json')
assert dimmer['passed'] and dimmer['compiledARM'] and dimmer['cases']==156 and dimmer['differential_combinations']==66
assert dimmer['producerSHA256']==digest(HERE/'validate-dimmer.py')
assert not dimmer['controllerIntegrated'] and not dimmer['nativeDriverTested'] and not dimmer['physicalHardwareTested']
assert dimmer['original_sha256']==digest(ROOT/'My Device/DiskA/application/AV/LibVideo.dll')
assert dimmer['original_arm_entries']==['00101364','001049BC']
for name,value in dimmer['source_sha256'].items():assert value==digest(HERE/name),name
dimmer_control_path=HERE/'build/dimmer-control-tests/dimmer-control-validation.json'
dimmer_control=read('dimmer-control-arm-validation.json')
assert digest(dimmer_control_path)==digest(OUT/'dimmer-control-arm-validation.json')
assert dimmer_control['passed'] and dimmer_control['compiledARM'] and dimmer_control['cases']==52
assert dimmer_control['controllerIntegrated'] and not dimmer_control['nativeDriverTested'] and not dimmer_control['physicalHardwareTested']
assert dimmer_control['producerSHA256']==digest(HERE/'validate-dimmer-control.py')
for name,value in dimmer_control['source_sha256'].items():assert value==digest(HERE/name),name
radio_re_path=ROOT/'analysis/radio-re/original-radio-arm-validation.json'
radio_re=json.loads(radio_re_path.read_text())
assert radio_re['passed'] and radio_re['caseCount']==87
assert not radio_re['nativeRun'] and not radio_re['physicalHardwareTested']
for name,value in radio_re['sourceFilesSHA256'].items():assert value==digest(ROOT/name),name
for name in ('LibRadio.dll','LibSound.dll'):
    path=ROOT/'analysis/emulator-tools/virtual-DiskA/application/AV'/name
    assert radio_re['sourceFilesSHA256'][str(path.relative_to(ROOT))]==digest(path)==digest(ROOT/'My Device/DiskA/application/AV'/name)
assert radio_re['sourceFilesSHA256'][str((ROOT/'analysis/radio-re/verify-original-radio.py').relative_to(ROOT))]==digest(ROOT/'analysis/radio-re/verify-original-radio.py')
radio_foundation=read('radio-arm-validation.json')
assert radio_foundation['passed'] and radio_foundation['compiledARM'] and radio_foundation['caseCount']==896
assert radio_foundation['originalARMCaseCount']==87 and radio_foundation['originalARMReportSHA256']==digest(radio_re_path)
assert radio_foundation['originalSourceFilesSHA256']==radio_re['sourceFilesSHA256']
assert radio_foundation['producerScriptSHA256']==digest(HERE/'validate-radio.py')
assert not radio_foundation['nativeFeatureTested'] and not radio_foundation['physicalHardwareTested']
for name,value in radio_foundation['sourceFilesSHA256'].items():assert value==digest(HERE/name),name
for name in ('runtime/radio.c','runtime/radio.h'):
    assert radio_foundation['sourceFilesSHA256'][str(Path(name))]==digest(HERE/name)
# Radio and the LibSystem-derived mode coordinator are integrated only through the worker.
includers={path.relative_to(HERE).as_posix() for path in HERE.rglob('*.c') if 'build' not in path.relative_to(HERE).parts and path.name not in ('radio.c','mode.c')
           and re.search(r'^\s*#\s*include\s*["<][^">]*(radio|mode)\.[ch][">]',path.read_text(),re.M)}
assert includers=={'runtime/ce-runtime.c'},includers
system_re_path=ROOT/'analysis/radio-re/original-system-arm-validation.json'
system_re=json.loads(system_re_path.read_text())
assert system_re['passed'] and system_re['caseCount']==len(system_re['cases'])==92
assert system_re['producerSHA256']==digest(ROOT/'analysis/radio-re/verify-original-system.py')
assert system_re['originalSHA256']==digest(ROOT/'My Device/DiskA/application/AV/LibSystem.dll')
assert not system_re['nativeRun'] and not system_re['physicalHardwareTested']
assert set(system_re['originalExecutedEntries'])=={'0010224C','00102374','00102800','00102B4C','00102D08','00102D90','00102F5C','0010302C'}
for name,value in system_re['sourceFilesSHA256'].items():assert value==digest(ROOT/name),name
system_source_pins={Path(name).as_posix():value for name,value in system_re['sourceFilesSHA256'].items()}
for path in (ROOT/'My Device/DiskA/application/AV/LibSystem.dll',ROOT/'analysis/bluetooth-re/ordinal-maps.json'):
    assert system_source_pins[path.relative_to(ROOT).as_posix()]==digest(path)
mode_arm=read('mode-arm-validation.json')
assert mode_arm['passed'] and mode_arm['differentialCaseCount']==19202 and len(mode_arm['framingChecks'])==9
assert mode_arm['originalSHA256']==system_re['originalSHA256'] and mode_arm['producerSHA256']==digest(HERE/'validate-mode.py')
assert not mode_arm['nativeRun'] and not mode_arm['physicalHardwareTested']
for name,value in mode_arm['sourceFilesSHA256'].items():assert value==digest(ROOT/name),'Stale mode coordinator: '+name
bt_foundation=read('bluetooth-host-arm-validation.json')
assert bt_foundation['passed'] and bt_foundation['compiledARM']
assert bt_foundation['caseCount']==len(bt_foundation['cases'])==289
assert bt_foundation['originalARMCaseCount']==len(bt_foundation['originalARMCases'])==7
assert bt_foundation['producerScriptSHA256']==digest(HERE/'validate-bluetooth-host.py')
assert not bt_foundation['controllerIntegrated'] and not bt_foundation['nativeLifecycleTested'] and not bt_foundation['physicalHardwareTested']
for name,value in bt_foundation['sourceFilesSHA256'].items():assert value==digest(HERE/name),name
for path in (HERE/'runtime/bluetooth-host.c',HERE/'runtime/bluetooth-host.h',HERE/'runtime/protocol.h'):
    assert bt_foundation['sourceFilesSHA256'][str(path.relative_to(HERE))]==digest(path)
for name,value in bt_foundation['originalSourceFilesSHA256'].items():assert value==digest(ROOT/name),name
for path in (ROOT/'My Device/DiskA/application/BT/HGaPcomH.exe',ROOT/'My Device/DiskA/application/BT/btNeoP.exe',ROOT/'analysis/prototypes/bt-owner-bridge/protocol.h',ROOT/'analysis/prototypes/bt-owner-bridge/owner.c',ROOT/'analysis/bluetooth-re/STANDALONE-REUSE.md'):
    assert bt_foundation['originalSourceFilesSHA256'][str(path.relative_to(ROOT))]==digest(path)
assert bt_foundation['originalRegistrationTraces'][0]['sent']==[{'target':102,'tag':0,'data':'3031'},{'target':102,'tag':0,'data':'00000000'},{'target':901,'tag':101,'data':'c9'}]
assert bt_foundation['originalRegistrationTraces'][1]['queued']==['3032']
assert not any(re.search(r'^\s*#\s*include\s*["<][^">]*bluetooth-host\.[ch][">]',path.read_text(),re.M)
               for path in HERE.rglob('*.c') if 'build' not in path.relative_to(HERE).parts and path.name!='bluetooth-host.c')
phone_arm=read('phone-ui-arm-validation.json')
assert phone_arm['passed'] and phone_arm['compiledARM'] and phone_arm['checks']==len(phone_arm['cases'])==8
assert phone_arm['producerSHA256']==digest(HERE/'validate-phone-ui.py')
assert phone_arm['fixtureELFSHA256']==digest(HERE/'build/phone-ui-tests/collector.elf')
assert not phone_arm['productionArtifactsChanged'] and not phone_arm['nativeDriverTested'] and not phone_arm['physicalHardwareTested'] and not phone_arm['managedBluetoothControlReady']
for name,value in phone_arm['source_sha256'].items():assert value==digest(HERE/name),name
for name in ('collector.c','ui/scene.c','ui/pages.c','ui/bluetooth-owner-protocol.h','runtime/ce-runtime.c','runtime/owners.c'):
    assert phone_arm['source_sha256'][name]==digest(HERE/name)
brightness_driver=read('brightness-native-validation.json');brightness_timeout=read('brightness-timeout-native-validation.json')
shadow=read('display-shadow-validation.json')
assert shadow['passed'] and shadow['compiledProductionHostLogic'] and shadow['caseCount']==37 and shadow['normalHostCaseCount']==4
assert shadow['producerScriptSHA256']==digest(HERE/'validate-display-shadow.py')
for name,value in shadow['sourceFilesSHA256'].items():assert value==digest(ROOT/'analysis/emulator-tools/cerf-source/cerf'/name)
for evidence in (brightness_driver,brightness_timeout):
    assert evidence['passed'] and evidence['normalHostUnchanged'] and evidence['syntheticDisplayPeer']
    assert evidence['originalDisplayDriverPreserved'] and evidence['spiWireVerified']
    assert evidence['privateDriverInitializationHook'] and evidence['originalDispatchTablePreserved'] and evidence['privateBootstrapLaunchVerified']
    assert evidence['bootstrapSHA256']==digest(HERE/'build/brightness-bootstrap/brightness-bootstrap.exe')
    assert not evidence['physicalPanelTested'] and not evidence['privateExceptions']
    assert evidence['producerSHA256']==digest(HERE/'run-brightness-native.py')
    for name,value in evidence['sourceFilesSHA256'].items():assert value==digest(ROOT/name)
    assert evidence['emulatorSHA256']==digest(ROOT/'analysis/emulator-tools/brightness-host/cerf.exe')
assert brightness_driver['nativeDriverSetGetReadbackTested']
assert brightness_timeout['driverGetterReplyTimeoutTested']
assert settings_native['emulatorSHA256']==brightness_driver['emulatorSHA256']
assert settings_native['originalDisplayDriverPreserved'] and settings_native['originalDispatchTablePreserved'] and settings_native['privateDriverInitializationHook']
assert settings_native['bootstrapSHA256']==brightness_driver['bootstrapSHA256']
assert settings_native['brightnessUiForegroundVerified']
brightness_build=json.loads((ROOT/'analysis/emulator-tools/brightness-host/brightness-build-validation.json').read_text())
assert brightness_build['passed'] and brightness_build['normalHostUnchanged']
assert brightness_build['producerSHA256']==digest(ROOT/'analysis/emulator-tools/build-brightness-cerf.ps1')
assert brightness_build['privateHostSHA256']==brightness_driver['emulatorSHA256']
assert brightness_build['normalHostSHA256']==brightness_driver['normalEmulatorSHA256']==digest(ROOT/'analysis/emulator-tools/cerf-source/build/Release/Win32/cerf.exe')
for name,value in brightness_build['sourceFilesSHA256'].items():assert value==digest(ROOT/'analysis/emulator-tools'/name)
brightness_bootstrap=json.loads((HERE/'build/brightness-bootstrap/brightness-bootstrap-build-validation.json').read_text())
assert brightness_bootstrap['originalROMImportsVerified'] and brightness_bootstrap['privateFixture'] and not brightness_bootstrap['takeoverEnabled']
assert brightness_bootstrap['sha256']==brightness_driver['bootstrapSHA256']
assert brightness_bootstrap['kernelContextImports']=='k.coredll.dll'
assert brightness_bootstrap['originalKernelCoredllSHA256']==digest(ROOT/'analysis/firmware/os-extracted/fs/Windows/k.coredll.dll')
assert brightness_bootstrap['prebuiltBodySHA256']==digest(ROOT/'analysis/emulator-tools/cerf-6.7/ce_apps/arm_thumb/cerf_guest.dll')
assert len(brightness_bootstrap['prebuiltBodyImportsVerifiedAgainstKernelCoredll'])==65
for name,value in brightness_bootstrap['sourceFilesSHA256'].items():assert value==digest(HERE/name)
original_display=read('original-display-boot-validation.json')
assert original_display['bootStable'] and original_display['originalDisplayDriverPreserved'] and original_display['normalHostUnchanged']
assert not original_display['brightnessApiVerified'] and not original_display['boot']['guestAdditions'] and not original_display['boot']['fatalReported']
assert original_display['producerSHA256']==digest(HERE/'run-original-display-boot.py')
assert original_display['emulatorSHA256']==brightness_driver['emulatorSHA256']
assert original_display['bootLogSHA256']==digest(OUT/'original-display-boot.log')
assert original_display['freshDisplayFrameObserved'] and any(size==[800,480] for size in original_display['capturedFrameDimensions'].values())
brightness_settings_native=read('brightness-settings-native-validation.json')
assert brightness_settings_native['passed'] and brightness_settings_native['outcome'].startswith('PASS private brightness settings UI 00000064 000003FF')
for flag in ('nativePreferenceSaveReadbackRestartTested','nativeUseSavedDraftOnlyTested','nativeMissingCorruptRefusalTested',
             'privatePreferenceRestored','privateDisplayLevelRestored','hardwareReadinessRemainedZero','spiWireVerified',
             'originalDisplayDriverPreserved','originalDispatchTablePreserved','normalHostUnchanged','sourceAndNormalHostUnchanged'):
    assert brightness_settings_native[flag],flag
assert brightness_settings_native['syntheticDisplayPeer']
assert not brightness_settings_native['physicalPanelTested'] and not brightness_settings_native['powerLossDurabilityTested'] and not brightness_settings_native['automaticStartupHardwareWrite']
assert not brightness_settings_native['privateExceptions'] and not brightness_settings_native['boot']['fatalReported']
assert brightness_settings_native['boot']['stoppedOnPrivateCompletion']
assert brightness_settings_native['boot']['romSha256']==settings_native['boot']['romSha256']
assert brightness_settings_native['producerSHA256']==digest(HERE/'run-brightness-settings-native.py')
assert brightness_settings_native['executableSHA256']==app
assert brightness_settings_native['emulatorSHA256']==brightness_driver['emulatorSHA256']
assert brightness_settings_native['bootstrapSHA256']==brightness_driver['bootstrapSHA256']
assert brightness_settings_native['bootHarnessSHA256']==digest(ROOT/'analysis/emulator-tools/test_azera_boot.py')
assert brightness_settings_native['nativeHost']['helperSHA256']==digest(HERE/'native_host.py')
assert brightness_settings_native['bootLogSHA256']==digest(OUT/'brightness-settings-native-boot.log')
prefs_probe=ROOT/'analysis/prototypes/usb-startup/gmarket-brightness-settings-test/share/AzeraUsbStartupProbe.exe'
assert brightness_settings_native['probeSHA256']==digest(prefs_probe)
for name,value in brightness_settings_native['pinnedFilesSHA256'].items():assert value==digest(ROOT/name),name
for name,value in brightness_settings_native['sourceFilesSHA256'].items():assert value==digest(ROOT/name),name
for path in (HERE/'run-brightness-settings-native.py',HERE/'private/brightness-settings-ui-test.c',prefs_probe,
             OUT/'GMarket.exe',OUT/'build-validation.json',ROOT/'analysis/emulator-tools/brightness-host/cerf.exe',
             ROOT/'analysis/emulator-tools/brightness-host/brightness-build-validation.json',
             HERE/'build/brightness-bootstrap/brightness-bootstrap.exe',ROOT/'analysis/emulator-tools/test_azera_boot.py'):
    assert brightness_settings_native['pinnedFilesSHA256'][str(path.relative_to(ROOT))]==digest(path)
for name,value in settings_native['sourceFilesSHA256'].items():
    assert brightness_settings_native['sourceFilesSHA256'][str((HERE/name).relative_to(ROOT))]==value
prefs_rows=brightness_settings_native['observations']
assert [row['step'] for row in prefs_rows]==[1,2,3,4,5,6,7,8,90,91,92,93,94,100]
assert all(row['hardwareReady']==row['initializationReady']==row['transport']==row['driverPending']==0 for row in prefs_rows)
assert all(row['driverValid']==1 and row['savedCloseError']==0 for row in prefs_rows)
prefs_by_step={row['step']:row for row in prefs_rows}
assert prefs_by_step[2]['savedValid']==1 and prefs_by_step[2]['savedValue']==77
assert prefs_by_step[3]['driverValue']==prefs_by_step[3]['driverDraft']==128
assert prefs_by_step[4]['savedValid']==1 and prefs_by_step[4]['savedValue']==128 and prefs_by_step[4]['savedResult']==1
assert prefs_by_step[5]['driverValue']==prefs_by_step[5]['driverDraft']==144
assert prefs_by_step[6]['driverValue']==144 and prefs_by_step[6]['driverDraft']==128 and prefs_by_step[6]['page']==9
assert prefs_by_step[7]['driverValue']==prefs_by_step[7]['driverDraft']==128
assert prefs_by_step[8]['savedValid']==1 and prefs_by_step[8]['savedValue']==128
for step in range(90,95):
    row=prefs_by_step[step]
    assert row['page']==10 and row['savedValid']==row['savedWrote']==0 and row['savedResult']==2
    assert row['savedError'] and row['preferenceAction']==5 and row['driverValue']==128
assert prefs_by_step[100]['savedValid']==1 and prefs_by_step[100]['savedValue']==77 and prefs_by_step[100]['driverValue']==128
prefs_log=(OUT/'brightness-settings-native-boot.log').read_text(errors='replace')
prefs_wire=re.findall(r'Private brightness SPI tx=([0-9A-F]{8}) rx=([0-9A-F]{8}) wl=(\d+)',prefs_log)
assert [list(row) for row in prefs_wire]==brightness_settings_native['spiTransactions']
prefs_setters=[int(tx,16)&255 for tx,rx,wl in prefs_wire if int(tx,16)&0xff000000==0x30000000]
assert prefs_setters==brightness_settings_native['intentionalHardwareSetters']==[128,144,128]
for value in (128,144):
    assert any(tx=='80000000' and rx==f'{0x20000000|value:08X}' and wl=='32' for tx,rx,wl in prefs_wire)
# Vehicle transport proof uses its own isolated host/app, never deployment bytes.
vehicle_native=read('vehicle-ui-native-validation.json')
vehicle_host_path=ROOT/'analysis/emulator-tools/vehicle-host/vehicle-build-validation.json'
vehicle_host=json.loads(vehicle_host_path.read_text())
vehicle_peer_path=ROOT/'analysis/emulator-tools/vehicle-peer-tests/vehicle-peer-tests-validation.json'
vehicle_peer=json.loads(vehicle_peer_path.read_text())
assert vehicle_peer['passed'] and not vehicle_peer['nativeCERFBooted']
assert vehicle_peer['producerSHA256']==digest(ROOT/'analysis/emulator-tools/test-vehicle-peer.py')
for name,value in vehicle_peer['sourceFilesSHA256'].items():
    assert value==digest(ROOT/'analysis/emulator-tools'/name)
vehicle_app_path=HERE/'build/vehicle-ui-app/build-validation.json'
vehicle_app=json.loads(vehicle_app_path.read_text())
assert vehicle_native['passed'] and vehicle_native['wireVerified'] and vehicle_native['syntheticVehiclePeer']
assert vehicle_native['outcome'].startswith('PASS private vehicle UI 0000001A 00001FFF')
assert vehicle_native['hardwareReadyRemainedZero'] and not vehicle_native['physicalVehicleTested']
assert vehicle_native['sourceAndNormalHostUnchanged'] and not vehicle_native['privateExceptions']
assert vehicle_native['originalDisplayDriverPreserved'] and vehicle_native['originalDispatchTablePreserved']
assert vehicle_native['boot']['stoppedOnPrivateCompletion'] and not vehicle_native['boot']['fatalReported']
assert vehicle_native['boot']['romSha256']==settings_native['boot']['romSha256']
assert vehicle_native['bootLogSHA256']==digest(OUT/'vehicle-ui-native-boot.log')
assert vehicle_native['probeSHA256']==digest(ROOT/'analysis/prototypes/usb-startup/gmarket-vehicle-ui-test/share/AzeraUsbStartupProbe.exe')
assert vehicle_native['nativeHost']['helperSHA256']==digest(HERE/'native_host.py')
assert vehicle_host['passed'] and vehicle_host['normalHostUnchanged'] and vehicle_host['brightnessHostUnchanged']
assert vehicle_host['producerSHA256']==digest(ROOT/'analysis/emulator-tools/build-vehicle-cerf.ps1')
assert vehicle_host['privateHostSHA256']==digest(ROOT/'analysis/emulator-tools/vehicle-host/cerf.exe')
assert vehicle_host['normalHostSHA256']==digest(ROOT/'analysis/emulator-tools/cerf-source/build/Release/Win32/cerf.exe')
assert vehicle_host['brightnessHostSHA256']==brightness_driver['emulatorSHA256']
assert vehicle_app['privateFixture'] and vehicle_app['transportMarkerRequired'] and vehicle_app['normalApplicationUnchanged']
assert vehicle_app['normalApplicationSHA256']==app
assert vehicle_app['sha256']==digest(HERE/'build/vehicle-ui-app/GMarket.exe')
assert vehicle_app['producerSHA256']==digest(HERE/'build-vehicle-ui-app.py')
assert vehicle_app['builderSHA256']==digest(HERE/'build.py')
for name,value in vehicle_native['pinnedFilesSHA256'].items():
    assert value==digest(ROOT/name),'Stale private Vehicle artifact: '+name
for name,value in vehicle_native['sourceFilesSHA256'].items():
    assert value==digest(ROOT/name),'Stale private Vehicle source: '+name
for name,value in vehicle_app['sourceFilesSHA256'].items():
    assert value==digest(HERE/name)
    assert vehicle_native['sourceFilesSHA256'][str((HERE/name).relative_to(ROOT))]==value
# Radio/mode coordinator native proof: private isolated host, private fixture app.
radio_native=read('radio-ui-native-validation.json')
radio_host_path=ROOT/'analysis/emulator-tools/radio-host/radio-build-validation.json';radio_host=json.loads(radio_host_path.read_text())
assert radio_native['passed'] and radio_native['wireVerified'] and radio_native['syntheticRadioPeer']
assert radio_native['outcome'].startswith('PASS private radio UI 00000011 00001FFF')
assert radio_native['expectedCorePackets']==['810160','8103640000','810127','81022500','710101','820101','810101','81022a03','81022901','e0020570']
assert radio_native['refreshQueries']['basic']>=4 and radio_native['refreshQueries']['preset']>=2
assert not radio_native['physicalTunerTested'] and not radio_native['audibleRoutingTested'] and not radio_native['normalStartupTransportEnabled']
assert radio_native['sourceAndNormalHostUnchanged'] and not radio_native['privateExceptions'] and radio_native['originalDisplayDriverPreserved']
assert radio_native['boot']['stoppedOnPrivateCompletion'] and not radio_native['boot']['fatalReported']
assert radio_native['boot']['romSha256']==settings_native['boot']['romSha256']
assert radio_native['bootLogSHA256']==digest(OUT/'radio-ui-native-boot.log')
assert radio_native['producerSHA256']==digest(HERE/'run-radio-ui-native.py')
assert radio_native['executableSHA256']==vehicle_app['sha256']
assert radio_native['probeSHA256']==digest(ROOT/'analysis/prototypes/usb-startup/gmarket-radio-ui-test/share/AzeraUsbStartupProbe.exe')
assert radio_native['nativeHost']['helperSHA256']==digest(HERE/'native_host.py')
assert radio_host['passed'] and radio_host['otherHostsUnchanged'] and radio_host['producerSHA256']==digest(ROOT/'analysis/emulator-tools/build-radio-cerf.ps1')
assert radio_host['privateHostSHA256']==radio_native['emulatorSHA256']==digest(ROOT/'analysis/emulator-tools/radio-host/cerf.exe')
assert radio_host['normalHostSHA256']==vehicle_host['normalHostSHA256'] and radio_host['vehicleHostSHA256']==vehicle_host['privateHostSHA256']
for name,value in radio_native['pinnedFilesSHA256'].items():assert value==digest(ROOT/name),'Stale private radio artifact: '+name
for name,value in radio_native['sourceFilesSHA256'].items():assert value==digest(ROOT/name),'Stale private radio source: '+name
radio_frames=sorted(Path(radio_native['boot']['capturedFrames']).glob('frame-*.png'))
assert radio_frames and all(path.stat().st_size>0 for path in radio_frames)
for name,value in vehicle_host['sourceFilesSHA256'].items():
    path=ROOT/'analysis/emulator-tools'/name
    assert value==digest(path)
    assert vehicle_native['sourceFilesSHA256'][str(path.relative_to(ROOT))]==value
for path in (HERE/'run-vehicle-ui-native.py',HERE/'private/vehicle-ui-test.c',
             HERE/'build/vehicle-ui-app/GMarket.exe',vehicle_app_path,vehicle_host_path,
             ROOT/'analysis/emulator-tools/vehicle-host/cerf.exe',
             HERE/'build/brightness-bootstrap/brightness-bootstrap.exe',
             ROOT/'analysis/emulator-tools/test_azera_boot.py',
             ROOT/'analysis/prototypes/usb-startup/gmarket-vehicle-ui-test/share/AzeraUsbStartupProbe.exe'):
    assert vehicle_native['pinnedFilesSHA256'][str(path.relative_to(ROOT))]==digest(path)
vehicle_rows=vehicle_native['observations']
assert len(vehicle_rows)==11 and [row['step'] for row in vehicle_rows]==[1,10,11,12,13,20,21,22,23,24,25]
assert all(row['hardwareReady']==0 and row['initializationReady']==0 for row in vehicle_rows)
vehicle_queued=vehicle_native['queuedFrames'];vehicle_drained=vehicle_native['guestUartRhrDrainedFrames']
for seq in (1,2,3,4,5,6,8):
    assert any(int(row[0])==seq and int(row[1])==int(seq==5) for row in vehicle_queued)
    assert any(int(row[0])==seq and int(row[1])==(7 if seq==5 else 8) for row in vehicle_drained)
vehicle_by_step={row['step']:row for row in vehicle_rows}
for step,value in ((10,0),(11,1),(12,4),(13,5),(22,0)):
    row=vehicle_by_step[step]
    assert row['reverseView']==1+((value>>2)&1) and row['illuminationView']==1+(value&1)
    assert row['age']<=3000 and row['renderedTransport']==row['transport']==2
    assert row['completedMimPackets']>0 and (row['valid']&160)==160
assert vehicle_by_step[20]['revision']==vehicle_by_step[13]['revision']
assert vehicle_by_step[20]['systemAt']==vehicle_by_step[13]['systemAt']
assert vehicle_by_step[20]['completedMimPackets']>vehicle_by_step[13]['completedMimPackets']
assert vehicle_by_step[21]['age']>3000 and vehicle_by_step[21]['transport']==2
assert vehicle_by_step[21]['reverseView']==vehicle_by_step[21]['illuminationView']==3
assert vehicle_by_step[23]['reverseView']==vehicle_by_step[23]['illuminationView']==4
assert vehicle_by_step[23]['transport']==5 and not (vehicle_by_step[23]['valid']&160)
assert vehicle_by_step[24]['reverseView']==vehicle_by_step[24]['illuminationView']==0
assert vehicle_by_step[25]['reverseView']==vehicle_by_step[25]['illuminationView']==2
assert vehicle_by_step[25]['age']<=3000 and vehicle_by_step[25]['transport']==2
# Dimmer evidence is separate from the pure policy and from Vehicle observation.
dimmer_native=read('dimmer-ui-native-validation.json')
assert dimmer_native['passed'] and dimmer_native['outcome'].startswith('PASS private dimmer UI 00000010 0000FFFF')
for flag in ('hardwareReadyRemainedZero','spiWireVerified','wireVerified','nativeDimmerUiTested','nativeFreshMimFollowingTested','nativeSameValueSuppressionTested','nativeExpiryDisconnectNoWriteTested','nativeDisableManualOverrideTested','privateDisplayRestored','originalDisplayDriverPreserved','originalDispatchTablePreserved','normalHostUnchanged','sourceAndNormalHostUnchanged'):
    assert dimmer_native[flag],flag
assert dimmer_native['syntheticVehiclePeer'] and dimmer_native['syntheticDisplayPeer']
assert not dimmer_native['physicalVehicleTested'] and not dimmer_native['physicalPanelTested'] and not dimmer_native['nativeReadbackFailureTested']
assert not dimmer_native['privateExceptions'] and dimmer_native['boot']['stoppedOnPrivateCompletion'] and not dimmer_native['boot']['fatalReported']
assert dimmer_native['boot']['romSha256']==settings_native['boot']['romSha256']
assert dimmer_native['boot']['capturedFrames'] and Path(dimmer_native['boot']['capturedFrames']).is_dir()
dimmer_frames=sorted(Path(dimmer_native['boot']['capturedFrames']).glob('frame-*.png'))
assert dimmer_frames and all(path.stat().st_size>0 for path in dimmer_frames)
assert dimmer_native['producerSHA256']==digest(HERE/'run-dimmer-ui-native.py')
assert dimmer_native['nativeHost']['helperSHA256']==digest(HERE/'native_host.py')
assert dimmer_native['bootHarnessSHA256']==digest(ROOT/'analysis/emulator-tools/test_azera_boot.py')
assert dimmer_native['emulatorSHA256']==vehicle_host['privateHostSHA256']
assert dimmer_native['executableSHA256']==vehicle_app['sha256']
assert dimmer_native['bootstrapSHA256']==brightness_driver['bootstrapSHA256']
dimmer_probe=ROOT/'analysis/prototypes/usb-startup/gmarket-dimmer-ui-test/share/AzeraUsbStartupProbe.exe'
assert dimmer_native['probeSHA256']==digest(dimmer_probe)
for name,value in dimmer_native['pinnedFilesSHA256'].items():assert value==digest(ROOT/name),'Stale Dimmer artifact: '+name
for path in (HERE/'private/dimmer-ui-test.c',HERE/'run-dimmer-ui-native.py',dimmer_probe,
             ROOT/'usb-sky-menu/source-local/base/build-exe.py',ROOT/'analysis/prototypes/usb-startup/gmarket-dimmer-ui-test/build.py',
             ROOT/'analysis/emulator-tools/vehicle-host/cerf.exe',vehicle_host_path,HERE/'build/vehicle-ui-app/GMarket.exe',vehicle_app_path,
             HERE/'build/brightness-bootstrap/brightness-bootstrap.exe',ROOT/'analysis/emulator-tools/test_azera_boot.py'):
    assert dimmer_native['pinnedFilesSHA256'][str(path.relative_to(ROOT))]==digest(path)
for name,value in dimmer_native['sourceFilesSHA256'].items():assert value==digest(ROOT/name),'Stale Dimmer native source: '+name
for name in vehicle_app['sourceFilesSHA256']:
    assert dimmer_native['sourceFilesSHA256'][str((HERE/name).relative_to(ROOT))]==digest(HERE/name)
for name in vehicle_host['sourceFilesSHA256']:
    assert dimmer_native['sourceFilesSHA256'][str((ROOT/'analysis/emulator-tools'/name).relative_to(ROOT))]==digest(ROOT/'analysis/emulator-tools'/name)
dimmer_rows=dimmer_native['observations'];assert [row['step'] for row in dimmer_rows]==list(range(1,17))
assert all(row['hardwareReady']==row['initializationReady']==0 for row in dimmer_rows)
dimmer_by_step={row['step']:row for row in dimmer_rows}
for step,level in ((3,105),(4,30),(5,105),(6,30),(7,30),(9,105),(11,30),(13,105)):
    row=dimmer_by_step[step];assert row['driverValue']==row['confirmed']==level and row['confirmedValid']==1 and row['driverPending']==0
assert dimmer_by_step[8]['driverValue']==30 and dimmer_by_step[8]['policyResult']==3 and dimmer_by_step[8]['status']==4
assert not (dimmer_by_step[8]['valid']&128) and dimmer_by_step[8]['transport']==2
for name in ('systemAt','completedMimPackets','jobRevision','brightnessJobRevision','brightnessJoinedRevision'):
    assert dimmer_by_step[8][name]==dimmer_by_step[7][name]
assert dimmer_by_step[10]['transport']==5 and dimmer_by_step[10]['driverValue']==105
assert dimmer_by_step[12]['enabled']==0 and dimmer_by_step[12]['driverValue']==30
assert dimmer_by_step[14]['enabled']==dimmer_by_step[15]['enabled']==0 and dimmer_by_step[14]['driverValue']==dimmer_by_step[15]['driverValue']==121
dimmer_log_path=OUT/'dimmer-ui-native-boot.log';assert dimmer_native['bootLogSHA256']==digest(dimmer_log_path)
dimmer_log=dimmer_log_path.read_text(errors='replace')
dimmer_wire=re.findall(r'Private brightness SPI tx=([0-9A-F]{8}) rx=([0-9A-F]{8}) wl=(\d+)',dimmer_log)
assert [list(row) for row in dimmer_wire]==dimmer_native['spiTransactions']
dimmer_setters=[int(tx,16)&255 for tx,rx,wl in dimmer_wire if int(tx,16)&0xff000000==0x30000000]
assert dimmer_setters==dimmer_native['intentionalHardwareSetters']==[128,105,30,105,30,105,30,105,121,128]
for level in (128,105,30,121):assert any(tx=='80000000' and rx==f'{0x20000000|level:08X}' and wl=='32' for tx,rx,wl in dimmer_wire)
dimmer_queued=re.findall(r'Azera Vehicle UART queued control=(\d+) truncated=(\d+) bytes=([^\r\n]+?) rx=(\d+) queued=(\d+) delivered=(\d+)',dimmer_log)
dimmer_drained=re.findall(r'Azera Vehicle UART drained control=(\d+) bytes=(\d+) rx=(\d+) queued=(\d+) delivered=(\d+)',dimmer_log)
assert [list(row) for row in dimmer_queued]==dimmer_native['queuedFrames']
assert [list(row) for row in dimmer_drained]==dimmer_native['guestUartRhrDrainedFrames']
assert [int(row[0]) for row in dimmer_queued]==[1,2,3,4,5,6,8,9,10,11]
assert [int(row[0]) for row in dimmer_drained]==[1,2,3,4,5,6,8,9,10,11]
assert all(int(row[1])==0 for row in dimmer_queued) and all(int(row[1])==8 for row in dimmer_drained)
assert 'Azera Vehicle UART reset control=7' in dimmer_log
assert 'ddi.dll stub injected' not in dimmer_log and 'ddi_tievm3530.dll stub injected' not in dimmer_log
assert re.search(r'original table before/after preserved=1 entries=\d+ return=00000001',dimmer_log)
# Normal-app Phone evidence proves UI/read-only admission and joined shutdown,
# never a managed Bluetooth backend or physical call/audio acceptance.
phone_native=read('phone-ui-native-validation.json')
assert phone_native['passed'] and phone_native['outcome'].startswith('PASS private standalone phone UI 0000000B 000007FF')
for flag in ('nativePhoneUiTested','nativeUnmanagedEndpointDenied','nativeInflightWorkerCloseTested','syntheticUnmanagedEndpoint','managedReadinessRemainedZero','sourceAndNormalHostUnchanged'):
    assert phone_native[flag],flag
for flag in ('nativeManagedBluetoothBackendTested','nativeParrotPeerTested','physicalPhoneTested','physicalAudioTested'):
    assert not phone_native[flag],flag
assert phone_native['executableSHA256']==app
assert phone_native['producerSHA256']==digest(HERE/'run-phone-ui-native.py')
assert phone_native['nativeHost']['helperSHA256']==digest(HERE/'native_host.py')
assert phone_native['emulatorSHA256']==brightness_build['privateHostSHA256']==digest(ROOT/'analysis/emulator-tools/brightness-host/cerf.exe')
phone_probe=ROOT/'analysis/prototypes/usb-startup/gmarket-phone-ui-test/share/AzeraUsbStartupProbe.exe'
assert phone_native['probeSHA256']==digest(phone_probe)
for path in (HERE/'private/phone-ui-test.c',HERE/'run-phone-ui-native.py',phone_probe,
             ROOT/'usb-sky-menu/source-local/base/build-exe.py',ROOT/'analysis/prototypes/usb-startup/gmarket-phone-ui-test/build.py',
             ROOT/'analysis/emulator-tools/brightness-host/cerf.exe',OUT/'GMarket.exe',OUT/'build-validation.json',
             HERE/'build/brightness-bootstrap/brightness-bootstrap.exe',ROOT/'analysis/emulator-tools/test_azera_boot.py'):
    assert phone_native['pinnedFilesSHA256'][str(path.relative_to(ROOT))]==digest(path),str(path)
for name,value in phone_native['pinnedFilesSHA256'].items():assert value==digest(ROOT/name),name
for name,value in phone_native['sourceFilesSHA256'].items():assert value==digest(ROOT/name),name
for name in ('collector.c','ui/scene.c','ui/pages.c','runtime/ce-runtime.c','runtime/owners.c'):
    assert phone_native['sourceFilesSHA256'][str((HERE/name).relative_to(ROOT))]==digest(HERE/name)
phone_rows=phone_native['observations'];assert [row['step'] for row in phone_rows]==list(range(1,12))
assert all(row['managedControlReady']==row['hardwareReady']==row['initializationReady']==row['endpointMutations']==0 for row in phone_rows)
assert all(row['endpointQueries']==0 for row in phone_rows[:6])
assert phone_rows[1]['menuPage']==1 and phone_rows[3]['menuPage']==2 and phone_rows[4]['menuPage']==3
assert phone_rows[3]['dialLength']==3 and phone_rows[4]['contactsReady']==0
assert phone_rows[6]['endpointAvailable']==phone_rows[6]['callReady']==1 and phone_rows[6]['endpointQueries']>0
assert phone_rows[-1]['ownerWorker']==1 and phone_rows[-1]['endpointQueries']>phone_rows[-2]['endpointQueries']
# Full07FF is emitted only after the pinned probe waits for actual app exit0,
# verifies its window disappeared, and closes both process/thread handles.
assert phone_native['boot']['stoppedOnPrivateCompletion'] and not phone_native['boot']['fatalReported'] and not phone_native['privateExceptions']
assert phone_native['boot']['romSha256']==settings_native['boot']['romSha256']
phone_log_path=OUT/'phone-ui-native-boot.log';assert phone_native['bootLogSHA256']==digest(phone_log_path)
assert phone_native['boot']['capturedFrames'] and Path(phone_native['boot']['capturedFrames']).is_dir()
phone_frames=sorted(Path(phone_native['boot']['capturedFrames']).glob('frame-*.png'))
assert phone_frames and all(path.stat().st_size>0 for path in phone_frames)
assert checks['maintenance-native-validation.json']['managerSHA256']==manager
assert checks['maintenance-native-validation.json']['appSHA256']==app
assert checks['maintenance-arm-validation.json']['payloadSHA256']==app
assert checks['arm-validation.json']['productionCoreSHA256']==digest(HERE/'runtime/core.c')
assert checks['bootstrap-arm-validation.json']['productionCoreSHA256']==digest(HERE/'runtime/core.c')
assert checks['bootstrap-arm-validation.json']['productionBootstrapSHA256']==digest(HERE/'runtime/bootstrap.c')
assert checks['stream-arm-validation.json']['productionCoreSHA256']==digest(HERE/'runtime/core.c')
assert checks['stream-arm-validation.json']['productionStreamSHA256']==digest(HERE/'runtime/stream.c')
assert checks['mim-arm-validation.json']['productionMimSHA256']==digest(HERE/'runtime/mim.c')
assert checks['legacy-arm-validation.json']['productionLegacySHA256']==digest(HERE/'runtime/legacy.c')
assert checks['mim-native-validation.json']['productionMimSHA256']==digest(HERE/'runtime/mim.c')
assert checks['mim-native-validation.json']['productionCoreSHA256']==digest(HERE/'runtime/core.c')
assert checks['mim-native-validation.json']['probeSHA256']==checks['mim-test-build-validation.json']['sha256']
assert checks['maintenance-arm-validation.json']['storageSourceSHA256']==digest(HERE/'maintenance/storage.c')
assert not checks['replacement-contract.json']['completeReplacementReady']
assert not checks['replacement-contract.json']['startupTakeoverEnabled']
contract=checks['replacement-contract.json']
assert contract['scope']['navigationRequired'] is False
assert contract['scope']['navigationStartupRequired'] is False
assert contract['scope']['factoryFilesPreserved'] is True
assert sum(item['required'] for item in contract['features'])==28
assert next(item for item in contract['features'] if item['id']=='navigation-compatibility')['required'] is False
assert all(not item['required'] for item in contract['startup'] if item['key'] in ('PATH_Navi','PATH_Drfish'))
readme='''# G Market standalone development candidate

Full factory replacement: UNFINISHED. Startup takeover: DISABLED.

GMarket.exe is a standalone native CE UI/controller candidate. It opens without
HGAMedia, preserves the sky/K.K. design and adds Sources, Phone, Settings and
Vehicle pages. Live hardware adapters are unavailable. It does not provide
working replacement radio, camera, phone or media yet. The target is all HGA
features except navigation; route guidance and navigation startup are excluded.

Settings includes a manual local clock editor and system information page.
Editing and Cancel leave the clock unchanged; Apply writes and verifies the CE
clock, within the OEM driver's 2000-2099 year range. An unset clock displays an
editable draft and requires explicit Apply. The original-ROM UI test uses a
supported private clock fixture and restores it after checking the controls.
System information reads actual CE version and RAM, with an explicit Refresh.
The time-zone page preserves existing custom rules until explicit Apply, offers
US presets and fixed UTC, and verifies CE readback. The 12/24-hour display
preference uses a standalone-owned registry DWORD, explicit write/flush/readback,
and original-ROM process-restart loading checks. Private fixture values are
restored after tests. Automatic synchronization, automatic seasonal transition
behavior, reboot/power-loss retention and complete hardware diagnostics remain
pending. See Source/CLOCK-NOTES.md, Source/TIME-ZONE-NOTES.md,
Source/CLOCK-FORMAT-NOTES.md and Source/SYSTEM-INFO-NOTES.md.

Vehicle displays fresh reverse and illumination observations only while the
controller transport is attached. Missing, stale and disconnected values are
shown unavailable. The normal candidate keeps transport disabled; its native
test verifies that unavailable state. A separately built private fixture tests
queued simulated MCU packets through the original MIM driver, production
reader/worker/snapshot and actual page, without granting hardware readiness.
This does not establish physical vehicle signals, ignition, camera routing or
automatic dimming. Private fixture executables are excluded from this package.
See Source/VEHICLE-STATUS-NOTES.md and Source/VEHICLE-UI-NATIVE-NOTES.md.

Saved brightness stores a standalone manual preference. Save verified level
saves the last display-driver readback; Use saved selects a draft, and explicit
Apply changes the display. Loading or missing/corrupt preferences never writes
hardware. Registry flush/readback and actual app-restart loading pass the
separate original-ROM UI fixture; reboot/power-loss durability remains pending.
The separate Dimmer page offers Day, Night and Auto with explicit Apply and
Disable. Auto follows only fresh attached illumination observations, writes
through the shared asynchronous display worker and requires original-DDI
readback. Stale/disconnected inputs retain the last verified brightness without
queuing fallback writes; manual brightness editing disables following. The pure
target algorithm has 156 ARM checks/66 original combinations, and the integrated
controller has 52 ARM checks. The final private original-ROM MIM/SPI UI run
passes all16 scenarios (maskFFFF), with exact writes/readbacks and zero
readiness; package acceptance requires its current app/host/source pins.
Selective native readback failure remains untested. Dimmer mode/level are
process-local, with no restart-persistence claim.
Physical automatic dimming, LCD-off and preference durability remain pending.
See Source/BRIGHTNESS-SETTINGS-NOTES.md and Source/DIMMER-NOTES.md.

Radio is integrated into the worker with a source/mode coordinator reimplemented
from original LibSystem (19,202 differential cases against the original ARM),
896 radio ARM checks plus 87 original-library checks, and 153 integrated worker
checks. The radio grant is event-driven (ended by ModeEnd, source change, power-off
or transport loss) and an explicit local policy re-queries basic/preset status
while radio mode is active. A Radio presets page recalls and stores six presets.
A private original-ROM run with a synthetic tuner peer covers source-on,
coordinator ACK, OEM startup writes, readback, a real Seek tap, capability
sustained past 3s, preset recall/store taps, a non-radio source and power-off.
Outcomes are observations, never confirmations. Normal startup keeps transport disabled.
It has no physical tuner or audible-routing acceptance. See Source/RADIO-NOTES.md
and Source/MODE-NOTES.md.

Settings now opens centered Sound controls for volume and mute. Lower/Higher
edit a local draft, Apply sends one request, and Back cancels the draft. The
worker requires current radio ownership and fresh sound observations; voice,
observed reverse, source loss and stale status deny mutations. A private
original-ROM synthetic amplifier test verifies exact packets and readback,
lost-reply UNKNOWN without automatic retry, read-only recovery and joined close.
The maintained module passes 1,261 ARM checks against 1,110 original LibSound
checks, plus six integrated ARM UI groups. Full call/camera/audio arbitration,
EQ, balance/fader, ASL and physical amplifier/audio acceptance remain pending.
Normal startup transport remains disabled. See Source/SOUND-NOTES.md.

Main menus and common actions now use matching pastel icons and puffy buttons,
with real alpha compositing and short bounce feedback. Animated status badges
open their diagnostic details when tapped. The fixed-memory storage browser
crosses 64-entry batches, handles empty/removed folders and retains failed-close
ownership. Current ARM/native/screenshot checks and the lab bundle cover these
changes; see Source/STORAGE-AERO-NOTES.md. Native wired CarPlay porting and the
new car/Android/iPhone microphone controls remain implementation work.

Phone opens maintained saved-phone, music, dial/call and saved-contact pages.
The normal-app private test exercises absent and synthetic unmanaged endpoints,
draft editing and close during a real pending read-only IPC worker. All11 steps
pass with capability/readiness and endpoint mutations held at zero. Full07FF
also requires actual app exit0 and joined worker cleanup. Pairing, phonebook
synchronization, calls and Bluetooth audio are still unavailable. The separate
289-check Bluetooth foundation and seven original registration checks do not
enable a backend. See BluetoothContract/STANDALONE-REUSE.md.

Original LibSystem source/mode/power traces pass92 ARM checks at explicit import
fixture boundaries. No native tuner or audio authority follows from those traces.

GMarketManage.exe stages/repairs this candidate and an independent recovery copy,
quarantines or uninstalls only exact managed app bytes, and preserves unknown
files and evidence. Activate replacement is locked. It does not replace the
factory startup chain or applications.

For development inspection from the existing CE recovery desktop, open
GMarket.exe manually. Close it before running GMarketManage.exe. Stage / Repair
verifies the known original startup configuration and all candidate bytes.
If staging succeeds, manual launch is available at
\\DiskA3\\GMarket-replacement-v1\\GMarket.exe. Later maintenance is available at
\\DiskA3\\GMarketReplacementRecovery-v1\\GMarketManage.exe. Startup remains factory.

The active CNC/QDC voice-menu runtime passes private original-ROM capture,
cancellation, result and cleanup checks with synthetic zero input. Recognized
commands and controller integration remain pending. The default factory
entry prompt now submits audio before capture starts; expert-suffixed playback
is tracked separately.
See Source/SPEECH-ENTRY-NOTES.md for the exact scope.

The reusable Run/Stop worker now uses a CE thread adapter with nonblocking
terminal-handle checks. It passes 28 worker ARM checks, 13 CE API ARM checks,
and 291 private original-ROM checks with synthetic input and joined result
collection. Main-app worker activation, spoken recognition and command delivery
remain pending. See Source/SPEECH-WORKER-NOTES.md.

The standalone UI now compiles the coordinated voice lifecycle and routes its
portrait tap, timer and ordinary close requests through the maintained owner.
The current app remains unbound and reports voice initialization pending; its
original-ROM test verifies an actual tap handler invocation and unavailable
status without starting factory owners. Live backend bootstrap, authority and
SDK teardown remain pending. See Source/SPEECH-UI-NOTES.md.

COVERAGE.md is the feature acceptance report. replacement-contract.json records
all 70 original application binaries and 28 required non-navigation feature
groups. Prior navigation compatibility work remains reference evidence. Source and
build instructions are included under Source. None of the reports establishes
physical-car readiness; complete replacement and full factory rollback are
still pending implementation and validation.
'''
(OUT/'README.md').write_text(readme)
speech_ui=read('speech-ui-validation.json')
assert speech_ui['compiledMcuVuiReceiverInStandaloneApp'] and speech_ui['nativeIdleVuiRuntimeLifecycleEvidence']
assert speech_ui['compiledVuiWorkerScheduling'] and speech_ui['nativeVuiInfoTimeoutEvidence'] and speech_ui['activeVuiWorkerArmEvidence']
assert speech_ui['controllerArmReportSHA256']==digest(OUT/'controller-arm-validation.json')
assert checks['controller-arm-validation.json']['caseCount']==153
assert checks['controller-native-validation.json']['nativeVuiInfoWorkerTimeoutTested']
assert not speech_ui['activeVuiWorkerVerified']
assert speech_ui['controllerNativeReportSHA256']==digest(OUT/'controller-native-validation.json')
assert checks['controller-native-validation.json']['nativeVuiIdleRouteAttachDetachTested']
assert checks['controller-native-validation.json']['nativeActiveVuiWorkerTested']
assert speech_ui['nativeActiveVuiWorkerFixtureEvidence']
controller_native=checks['controller-native-validation.json']
assert controller_native['nativeVuiReplyRingFixture'] and not controller_native['vuiRepliesThroughMimTested']
assert controller_native['vuiWireFramesVerified'] and controller_native['vuiApplicationPackets']==['eb02fe64','d004fd040503','d002fd05','eb02fe64']
assert controller_native['producerSHA256']==digest(HERE/'run-controller-native.py')
assert controller_native['bootLogSHA256']==digest(OUT/'controller-native-boot.log')
assert speech_ui['passed'] and speech_ui['compiledControllerInStandaloneApp'] and speech_ui['nativeUnboundVoiceUiTapEvidence']
assert speech_ui['legacyPrivateListenerExcludedFromBinary'] and speech_ui['appSHA256']==app
assert speech_ui['producerSHA256']==digest(HERE/'verify-speech-ui.py')
assert speech_ui['nativeReportSHA256']==digest(OUT/'native-validation.json') and speech_ui['nativeProducerSHA256']==digest(HERE/'run-native.py')
for name,value in speech_ui['sourceFilesSHA256'].items():assert value==digest(HERE/name),name
assert not speech_ui['liveSpeechBackendBound'] and not speech_ui['liveAppSdkRecognitionVerified'] and not speech_ui['liveAppCloseDeferralVerified'] and not speech_ui['physicalHardwareTested']
collect_shutdown_native=read('speech-collect-shutdown-native-validation.json')
collect_shutdown_build=read('speech-collect-shutdown-test-build-validation.json')
assert collect_shutdown_native['passed'] and collect_shutdown_native['outcome'].startswith('PASS collect-shutdown native T254 S0 E0 K0 ')
assert collect_shutdown_native['nativeActiveCollectionShutdownEvidence'] and collect_shutdown_native['nativeCallbackRevocationAfterJoinEvidence']
assert collect_shutdown_native['nativeCollectionDiscardAfterJoinEvidence'] and collect_shutdown_native['nativeCleanupVerified']
assert collect_shutdown_native['stableBytesVerified'] and collect_shutdown_native['boot']['stoppedOnPrivateCompletion']
assert not collect_shutdown_native['privateExceptions'] and not collect_shutdown_native['boot']['fatalReported'] and not collect_shutdown_native['boot']['stoppedAfterDeadline']
assert collect_shutdown_native['syntheticADCEnabledTrace'] and collect_shutdown_native['syntheticADCDeliveryTrace']
assert collect_shutdown_native['counters']['inputFrames']>=4 and collect_shutdown_native['counters']['inputFrames']==collect_shutdown_native['counters']['inputReturns']
assert collect_shutdown_native['counters']['outputOpen']==collect_shutdown_native['counters']['outputClose'] and collect_shutdown_native['counters']['outputSamples']>0
assert collect_shutdown_native['probeSHA256']==collect_shutdown_build['sha256']==digest(OUT/'GMarketSpeechCollectShutdownTest.exe')
assert collect_shutdown_native['sourceFilesSHA256']==collect_shutdown_build['sourceFilesSHA256']
for name,value in collect_shutdown_native['sourceFilesSHA256'].items():assert value==digest(HERE/name),name
assert collect_shutdown_native['producerSHA256']==digest(HERE/'run-speech-collect-shutdown-native.py')
assert collect_shutdown_native['bootHarnessSHA256']==result_native['bootHarnessSHA256'] and collect_shutdown_native['nativeHost']['helperSHA256']==digest(HERE/'native_host.py')
assert collect_shutdown_native['emulatorSHA256']==result_native['emulatorSHA256'] and collect_shutdown_native['boot']['romSha256']==result_native['boot']['romSha256']
assert collect_shutdown_native['fixtureFiles']==result_native['fixtureFiles'] and collect_shutdown_native['phonebookFixture']['sha256']==result_native['phonebookFixture']['sha256']
assert collect_shutdown_native['resourceManifestSHA256']==result_native['resourceManifestSHA256'] and collect_shutdown_native['grammarManifestSHA256']==result_native['grammarManifestSHA256']
for font in collect_shutdown_native['externalVoiceFonts'].values():assert digest(Path(font['source']))==font['sha256']==digest(Path(font['copy']))
assert not collect_shutdown_native['physicalHardwareTested'] and not collect_shutdown_native['controllerIntegrated']
assert collect_shutdown_native['nativeSdkResultClosedBeforeQuiescenceEvidence'] and collect_shutdown_native['syntheticCollectionSchedulingFixture']
shutdown_native=read('speech-shutdown-native-validation.json')
shutdown_build=read('speech-shutdown-test-build-validation.json')
assert shutdown_native['passed'] and shutdown_native['outcome'].startswith('PASS shutdown native T247 S0 E0 K0 ')
assert shutdown_native['nativeActiveListeningShutdownEvidence'] and shutdown_native['nativeCallbackRevocationAfterJoinEvidence']
assert shutdown_native['nativeSkippedCollectionOnShutdownEvidence'] and shutdown_native['nativeCleanupVerified']
assert shutdown_native['stableBytesVerified'] and shutdown_native['boot']['stoppedOnPrivateCompletion']
assert not shutdown_native['privateExceptions'] and not shutdown_native['boot']['fatalReported'] and not shutdown_native['boot']['stoppedAfterDeadline']
assert shutdown_native['syntheticADCEnabledTrace'] and shutdown_native['syntheticADCDeliveryTrace']
assert shutdown_native['counters']['inputFrames']>=4 and shutdown_native['counters']['inputFrames']==shutdown_native['counters']['inputReturns']
assert shutdown_native['counters']['outputOpen']==shutdown_native['counters']['outputClose'] and shutdown_native['counters']['outputSamples']>0
assert shutdown_native['probeSHA256']==shutdown_build['sha256']==digest(OUT/'GMarketSpeechShutdownTest.exe')
assert shutdown_native['sourceFilesSHA256']==shutdown_build['sourceFilesSHA256']
for name,value in shutdown_native['sourceFilesSHA256'].items():assert value==digest(HERE/name),name
assert shutdown_native['producerSHA256']==digest(HERE/'run-speech-shutdown-native.py')
assert shutdown_native['bootHarnessSHA256']==result_native['bootHarnessSHA256'] and shutdown_native['nativeHost']['helperSHA256']==digest(HERE/'native_host.py')
assert shutdown_native['emulatorSHA256']==result_native['emulatorSHA256'] and shutdown_native['boot']['romSha256']==result_native['boot']['romSha256']
assert shutdown_native['fixtureFiles']==result_native['fixtureFiles'] and shutdown_native['phonebookFixture']['sha256']==result_native['phonebookFixture']['sha256']
assert shutdown_native['resourceManifestSHA256']==result_native['resourceManifestSHA256'] and shutdown_native['grammarManifestSHA256']==result_native['grammarManifestSHA256']
for font in shutdown_native['externalVoiceFonts'].values():assert digest(Path(font['source']))==font['sha256']==digest(Path(font['copy']))
assert not shutdown_native['physicalHardwareTested'] and not shutdown_native['controllerIntegrated']
retire_native=read('speech-retire-native-validation.json')
retire_build=read('speech-retire-test-build-validation.json')
for name,value in retire_native['sourceFilesSHA256'].items():assert value==digest(HERE/name),name
assert retire_native['nativeFactoryEntryPromptEvidence']
assert retire_native['passed'] and retire_native['nativeQdcPhoneMenuEvidence'] and retire_native['nativeSyntheticListeningEvidence']
assert retire_native['nativeCleanupVerified'] and retire_native['nativeRunStopJoinedEvidence'] and retire_native['nativeOwnedResultEvidence']
assert retire_native['nativeChoiceCopyEvidence'] and retire_native['nativeEmptySlotQueryEvidence'] and not retire_native['nativePopulatedSlotsVerified']
assert retire_native['outcome'].startswith('PASS retire native T299 S0 E0 K0 ')
assert retire_native['syntheticADCEnabledTrace'] and retire_native['syntheticADCDeliveryTrace'] and retire_native['boot']['syntheticMicrophoneFixture']
assert retire_native['counters']['outputOpen']>=5 and retire_native['counters']['outputClose']==retire_native['counters']['outputOpen']
assert retire_native['counters']['outputSamples']>0
assert retire_native['counters']['inputStart']==1 and retire_native['counters']['inputFrames']>=4
assert retire_native['counters']['inputFrames']==retire_native['counters']['inputReturns'] and retire_native['counters']['inputSamples']>0
assert retire_native['stableBytesVerified'] and retire_native['boot']['stoppedOnPrivateCompletion']
assert not retire_native['privateExceptions'] and not retire_native['boot']['fatalReported'] and not retire_native['boot']['stoppedAfterDeadline']
assert retire_native['probeSHA256']==retire_build['sha256']==digest(OUT/'GMarketSpeechRetireTest.exe')
assert retire_native['sourceFilesSHA256']==retire_build['sourceFilesSHA256']
assert retire_native['producerSHA256']==digest(HERE/'run-speech-retire-native.py')
assert retire_native['bootHarnessSHA256']==result_native['bootHarnessSHA256'] and retire_native['nativeHost']['helperSHA256']==digest(HERE/'native_host.py')
assert retire_native['emulatorSHA256']==result_native['emulatorSHA256'] and retire_native['boot']['romSha256']==result_native['boot']['romSha256']
assert retire_native['fixtureFiles']==result_native['fixtureFiles'] and retire_native['phonebookFixture']['sha256']==result_native['phonebookFixture']['sha256']
assert retire_native['resourceManifestSHA256']==result_native['resourceManifestSHA256'] and retire_native['grammarManifestSHA256']==result_native['grammarManifestSHA256']
for font in retire_native['externalVoiceFonts'].values():
    assert digest(Path(font['source']))==font['sha256']==digest(Path(font['copy']))
assert not retire_native['physicalHardwareTested'] and not retire_native['controllerIntegrated']
assert retire_native['nativeJoinedTurnCollectionEvidence'] and retire_native['nativeOwnedResultFrameMappingInvoked']
assert retire_native['nativeCeWorkerJoinEvidence'] and retire_native['nativeJoinedTurnCollectionEvidence']
assert retire_native['nativeCeResultCollectionWorkerEvidence']
assert retire_native['nativeCoordinatedVoiceControllerEvidence']
assert retire_native['nativeSdkRetirementWorkerEvidence']
retire_arm=read('speech-retire-arm-validation.json')
assert retire_arm['passed'] and retire_arm['compiledARM'] and retire_arm['caseCount']==22
assert retire_arm['producerSHA256']==digest(HERE/'validate-speech-retire.py')
for name,value in retire_arm['sourceFilesSHA256'].items():assert value==digest(HERE/name),name
assert not retire_arm['physicalHardwareTested'] and not retire_arm['controllerIntegrated']
voice_controller_native=read('speech-controller-native-validation.json')
voice_controller_build=read('speech-controller-test-build-validation.json')
for name,value in voice_controller_native['sourceFilesSHA256'].items():assert value==digest(HERE/name),name
assert voice_controller_native['nativeFactoryEntryPromptEvidence']
assert voice_controller_native['passed'] and voice_controller_native['nativeQdcPhoneMenuEvidence'] and voice_controller_native['nativeSyntheticListeningEvidence']
assert voice_controller_native['nativeCleanupVerified'] and voice_controller_native['nativeRunStopJoinedEvidence'] and voice_controller_native['nativeOwnedResultEvidence']
assert voice_controller_native['nativeChoiceCopyEvidence'] and voice_controller_native['nativeEmptySlotQueryEvidence'] and not voice_controller_native['nativePopulatedSlotsVerified']
assert voice_controller_native['outcome'].startswith('PASS controller native T295 S0 E0 K0 ')
assert voice_controller_native['syntheticADCEnabledTrace'] and voice_controller_native['syntheticADCDeliveryTrace'] and voice_controller_native['boot']['syntheticMicrophoneFixture']
assert voice_controller_native['counters']['outputOpen']>=5 and voice_controller_native['counters']['outputClose']==voice_controller_native['counters']['outputOpen']
assert voice_controller_native['counters']['outputSamples']>0
assert voice_controller_native['counters']['inputStart']==1 and voice_controller_native['counters']['inputFrames']>=4
assert voice_controller_native['counters']['inputFrames']==voice_controller_native['counters']['inputReturns'] and voice_controller_native['counters']['inputSamples']>0
assert voice_controller_native['stableBytesVerified'] and voice_controller_native['boot']['stoppedOnPrivateCompletion']
assert not voice_controller_native['privateExceptions'] and not voice_controller_native['boot']['fatalReported'] and not voice_controller_native['boot']['stoppedAfterDeadline']
assert voice_controller_native['probeSHA256']==voice_controller_build['sha256']==digest(OUT/'GMarketSpeechControllerTest.exe')
assert voice_controller_native['sourceFilesSHA256']==voice_controller_build['sourceFilesSHA256']
assert voice_controller_native['producerSHA256']==digest(HERE/'run-speech-controller-native.py')
assert voice_controller_native['bootHarnessSHA256']==result_native['bootHarnessSHA256'] and voice_controller_native['nativeHost']['helperSHA256']==digest(HERE/'native_host.py')
assert voice_controller_native['emulatorSHA256']==result_native['emulatorSHA256'] and voice_controller_native['boot']['romSha256']==result_native['boot']['romSha256']
assert voice_controller_native['fixtureFiles']==result_native['fixtureFiles'] and voice_controller_native['phonebookFixture']['sha256']==result_native['phonebookFixture']['sha256']
assert voice_controller_native['resourceManifestSHA256']==result_native['resourceManifestSHA256'] and voice_controller_native['grammarManifestSHA256']==result_native['grammarManifestSHA256']
for font in voice_controller_native['externalVoiceFonts'].values():
    assert digest(Path(font['source']))==font['sha256']==digest(Path(font['copy']))
assert not voice_controller_native['physicalHardwareTested'] and not voice_controller_native['controllerIntegrated']
assert voice_controller_native['nativeJoinedTurnCollectionEvidence'] and voice_controller_native['nativeOwnedResultFrameMappingInvoked']
assert voice_controller_native['nativeCeWorkerJoinEvidence'] and voice_controller_native['nativeJoinedTurnCollectionEvidence']
assert voice_controller_native['nativeCeResultCollectionWorkerEvidence']
assert voice_controller_native['nativeCoordinatedVoiceControllerEvidence']
voice_controller_arm=read('speech-controller-arm-validation.json')
assert voice_controller_arm['passed'] and voice_controller_arm['compiledARM'] and voice_controller_arm['caseCount']==24
assert voice_controller_arm['producerSHA256']==digest(HERE/'validate-speech-controller.py')
for name,value in voice_controller_arm['sourceFilesSHA256'].items():assert value==digest(HERE/name),name
assert not voice_controller_arm['physicalHardwareTested'] and not voice_controller_arm['controllerIntegrated']
collection_native=read('speech-collection-native-validation.json')
collection_build=read('speech-collection-test-build-validation.json')
for name,value in collection_native['sourceFilesSHA256'].items():assert value==digest(HERE/name),name
assert collection_native['nativeFactoryEntryPromptEvidence']
assert collection_native['passed'] and collection_native['nativeQdcPhoneMenuEvidence'] and collection_native['nativeSyntheticListeningEvidence']
assert collection_native['nativeCleanupVerified'] and collection_native['nativeRunStopJoinedEvidence'] and collection_native['nativeOwnedResultEvidence']
assert collection_native['nativeChoiceCopyEvidence'] and collection_native['nativeEmptySlotQueryEvidence'] and not collection_native['nativePopulatedSlotsVerified']
assert collection_native['outcome'].startswith('PASS collection native T294 S0 E0 K0 ')
assert collection_native['syntheticADCEnabledTrace'] and collection_native['syntheticADCDeliveryTrace'] and collection_native['boot']['syntheticMicrophoneFixture']
assert collection_native['counters']['outputOpen']>=5 and collection_native['counters']['outputClose']==collection_native['counters']['outputOpen']
assert collection_native['counters']['outputSamples']>0
assert collection_native['counters']['inputStart']==1 and collection_native['counters']['inputFrames']>=4
assert collection_native['counters']['inputFrames']==collection_native['counters']['inputReturns'] and collection_native['counters']['inputSamples']>0
assert collection_native['stableBytesVerified'] and collection_native['boot']['stoppedOnPrivateCompletion']
assert not collection_native['privateExceptions'] and not collection_native['boot']['fatalReported'] and not collection_native['boot']['stoppedAfterDeadline']
assert collection_native['probeSHA256']==collection_build['sha256']==digest(OUT/'GMarketSpeechCollectionTest.exe')
assert collection_native['sourceFilesSHA256']==collection_build['sourceFilesSHA256']
assert collection_native['producerSHA256']==digest(HERE/'run-speech-collection-native.py')
assert collection_native['bootHarnessSHA256']==result_native['bootHarnessSHA256'] and collection_native['nativeHost']['helperSHA256']==digest(HERE/'native_host.py')
assert collection_native['emulatorSHA256']==result_native['emulatorSHA256'] and collection_native['boot']['romSha256']==result_native['boot']['romSha256']
assert collection_native['fixtureFiles']==result_native['fixtureFiles'] and collection_native['phonebookFixture']['sha256']==result_native['phonebookFixture']['sha256']
assert collection_native['resourceManifestSHA256']==result_native['resourceManifestSHA256'] and collection_native['grammarManifestSHA256']==result_native['grammarManifestSHA256']
for font in collection_native['externalVoiceFonts'].values():
    assert digest(Path(font['source']))==font['sha256']==digest(Path(font['copy']))
assert not collection_native['physicalHardwareTested'] and not collection_native['controllerIntegrated']
assert collection_native['nativeJoinedTurnCollectionEvidence'] and collection_native['nativeOwnedResultFrameMappingInvoked']
assert collection_native['nativeCeWorkerJoinEvidence'] and collection_native['nativeJoinedTurnCollectionEvidence']
assert collection_native['nativeCeResultCollectionWorkerEvidence']
collection_arm=read('speech-collection-arm-validation.json')
assert collection_arm['passed'] and collection_arm['compiledARM'] and collection_arm['caseCount']==14
assert collection_arm['producerSHA256']==digest(HERE/'validate-speech-collection.py')
for name,value in collection_arm['sourceFilesSHA256'].items():assert value==digest(HERE/name),name
assert not collection_arm['physicalHardwareTested'] and not collection_arm['controllerIntegrated']
worker_native=read('speech-worker-native-validation.json')
worker_build=read('speech-worker-test-build-validation.json')
for name,value in worker_native['sourceFilesSHA256'].items():assert value==digest(HERE/name),name
assert worker_native['nativeFactoryEntryPromptEvidence']
assert worker_native['passed'] and worker_native['nativeQdcPhoneMenuEvidence'] and worker_native['nativeSyntheticListeningEvidence']
assert worker_native['nativeCleanupVerified'] and worker_native['nativeRunStopJoinedEvidence'] and worker_native['nativeOwnedResultEvidence']
assert worker_native['nativeChoiceCopyEvidence'] and worker_native['nativeEmptySlotQueryEvidence'] and not worker_native['nativePopulatedSlotsVerified']
assert worker_native['outcome'].startswith('PASS worker native T291 S0 E0 K0 ')
assert worker_native['syntheticADCEnabledTrace'] and worker_native['syntheticADCDeliveryTrace'] and worker_native['boot']['syntheticMicrophoneFixture']
assert worker_native['counters']['outputOpen']>=5 and worker_native['counters']['outputClose']==worker_native['counters']['outputOpen']
assert worker_native['counters']['outputSamples']>0
assert worker_native['counters']['inputStart']==1 and worker_native['counters']['inputFrames']>=4
assert worker_native['counters']['inputFrames']==worker_native['counters']['inputReturns'] and worker_native['counters']['inputSamples']>0
assert worker_native['stableBytesVerified'] and worker_native['boot']['stoppedOnPrivateCompletion']
assert not worker_native['privateExceptions'] and not worker_native['boot']['fatalReported'] and not worker_native['boot']['stoppedAfterDeadline']
assert worker_native['probeSHA256']==worker_build['sha256']==digest(OUT/'GMarketSpeechWorkerTest.exe')
assert worker_native['sourceFilesSHA256']==worker_build['sourceFilesSHA256']
assert worker_native['producerSHA256']==digest(HERE/'run-speech-worker-native.py')
assert worker_native['bootHarnessSHA256']==result_native['bootHarnessSHA256'] and worker_native['nativeHost']['helperSHA256']==digest(HERE/'native_host.py')
assert worker_native['emulatorSHA256']==result_native['emulatorSHA256'] and worker_native['boot']['romSha256']==result_native['boot']['romSha256']
assert worker_native['fixtureFiles']==result_native['fixtureFiles'] and worker_native['phonebookFixture']['sha256']==result_native['phonebookFixture']['sha256']
assert worker_native['resourceManifestSHA256']==result_native['resourceManifestSHA256'] and worker_native['grammarManifestSHA256']==result_native['grammarManifestSHA256']
for font in worker_native['externalVoiceFonts'].values():
    assert digest(Path(font['source']))==font['sha256']==digest(Path(font['copy']))
assert not worker_native['physicalHardwareTested'] and not worker_native['controllerIntegrated']
assert worker_native['nativeJoinedTurnCollectionEvidence'] and worker_native['nativeOwnedResultFrameMappingInvoked']
assert worker_native['nativeCeWorkerJoinEvidence'] and worker_native['nativeJoinedTurnCollectionEvidence']
worker_ce_arm=read('speech-worker-ce-arm-validation.json')
assert worker_ce_arm['passed'] and worker_ce_arm['compiledARM'] and worker_ce_arm['caseCount']==13
assert worker_ce_arm['producerSHA256']==digest(HERE/'validate-speech-worker-ce.py')
for name,value in worker_ce_arm['sourceFilesSHA256'].items():assert value==digest(HERE/name),name
assert not worker_ce_arm['nativeThreadTested'] and not worker_ce_arm['controllerIntegrated'] and not worker_ce_arm['physicalHardwareTested']
worker_arm=read('speech-worker-arm-validation.json')
assert worker_arm['passed'] and worker_arm['compiledARM'] and worker_arm['caseCount']==28
assert worker_arm['producerSHA256']==digest(HERE/'validate-speech-worker.py')
for name,value in worker_arm['sourceFilesSHA256'].items():assert value==digest(HERE/name),name
assert not worker_arm['nativeThreadTested'] and not worker_arm['controllerIntegrated'] and not worker_arm['physicalHardwareTested']
source_files=[p for p in HERE.rglob('*') if p.is_file() and 'build' not in p.relative_to(HERE).parts and '__pycache__' not in p.relative_to(HERE).parts and p.name!='payload.h']
files={p.name:p for p in OUT.iterdir() if p.is_file() and p.name not in ('manifest.json','package-validation.json','GMarketMimTest.exe','GMarketNavTest.exe','GMarketControllerTest.exe','GMarketDisplayTest.exe','GMarketPcmTest.exe','GMarketPcmInTest.exe','GMarketSpeechAssetsTest.exe','GMarketSpeechLibraryTest.exe','GMarketSpeechStoreTest.exe') and p.suffix.lower() in ('.exe','.json','.md','.txt')}
for name in brightness_driver['sourceFilesSHA256']:
    files['BrightnessEmulator/'+name]=ROOT/name
for name in ('brightness-native-boot.log','brightness-timeout-native-boot.log'):
    files['BrightnessEmulator/'+name]=OUT/name
files['BrightnessEmulator/brightness-build-validation.json']=ROOT/'analysis/emulator-tools/brightness-host/brightness-build-validation.json'
files['BrightnessEmulator/brightness-bootstrap-build-validation.json']=HERE/'build/brightness-bootstrap/brightness-bootstrap-build-validation.json'
files['BrightnessEmulator/original-display-boot.log']=OUT/'original-display-boot.log'
files['BrightnessEmulator/original-display-native-frame.png']=OUT/'original-display-native-frame.png'
files['BrightnessEmulator/standalone-brightness-native-boot.log']=OUT/'standalone-brightness-native-boot.log'
files['BrightnessEmulator/brightness-ui-native-frame.png']=OUT/'brightness-ui-native-frame.png'
files['BrightnessEmulator/brightness-settings-native-boot.log']=OUT/'brightness-settings-native-boot.log'
files['BrightnessEmulator/brightness-settings-native-frame.png']=OUT/'brightness-settings-native-frame.png'
files['BrightnessEmulator/brightness-settings-invalid-native-frame.png']=OUT/'brightness-settings-invalid-native-frame.png'
files['DimmerContract/dimmer-validation.json']=dimmer_path
files['DimmerContract/dimmer-control-validation.json']=dimmer_control_path
files['DimmerEmulator/dimmer-ui-native-boot.log']=dimmer_log_path
files['DimmerEmulator/dimmer-ui-native-frame.png']=OUT/'dimmer-ui-native-frame.png'
files['DimmerEmulator/dimmer-ui-unavailable-native-frame.png']=OUT/'dimmer-ui-unavailable-native-frame.png'
for path in dimmer_frames:files['DimmerEmulator/Frames/'+path.name]=path
files.pop('GMarketDimmerUiTest.exe',None)
files['RadioContract/radio-arm-validation.json']=OUT/'radio-arm-validation.json'
files['RadioContract/original-radio-arm-validation.json']=radio_re_path
files['RadioContract/verify-original-radio.py']=ROOT/'analysis/radio-re/verify-original-radio.py'
files['RadioContract/RADIO-ADAPTER-EVIDENCE.md']=ROOT/'analysis/radio-re/RADIO-ADAPTER-EVIDENCE.md'
files['RadioContract/original-system-arm-validation.json']=system_re_path
files['RadioContract/verify-original-system.py']=ROOT/'analysis/radio-re/verify-original-system.py'
files['RadioContract/mode-arm-validation.json']=OUT/'mode-arm-validation.json'
files['RadioEmulator/radio-ui-native-validation.json']=OUT/'radio-ui-native-validation.json'
files['RadioEmulator/radio-ui-native-boot.log']=OUT/'radio-ui-native-boot.log'
files['RadioEmulator/radio-build-validation.json']=radio_host_path
files['RadioEmulator/build-radio-cerf.ps1']=ROOT/'analysis/emulator-tools/build-radio-cerf.ps1'
files['RadioEmulator/azera_micom_preview.h']=ROOT/'analysis/emulator-tools/radio-source/cerf/socs/omap3530/azera_micom_preview.h'
files['RadioEmulator/omap3530_uart.cpp']=ROOT/'analysis/emulator-tools/radio-source/cerf/socs/omap3530/omap3530_uart.cpp'
for name in ('radio-ui-ready-native-frame.png','radio-ui-observed-native-frame.png','radio-ui-presets-native-frame.png','radio-ui-unavailable-native-frame.png'):files['RadioEmulator/'+name]=OUT/name
for path in radio_frames:files['RadioEmulator/Frames/'+path.name]=path
files['RadioContract/ordinal-maps.json']=ROOT/'analysis/bluetooth-re/ordinal-maps.json'
files['BluetoothContract/bluetooth-host-arm-validation.json']=OUT/'bluetooth-host-arm-validation.json'
files['BluetoothContract/protocol.h']=ROOT/'analysis/prototypes/bt-owner-bridge/protocol.h'
files['BluetoothContract/owner.c']=ROOT/'analysis/prototypes/bt-owner-bridge/owner.c'
files['BluetoothContract/STANDALONE-REUSE.md']=ROOT/'analysis/bluetooth-re/STANDALONE-REUSE.md'
files['PhoneEmulator/phone-ui-native-boot.log']=phone_log_path
files['PhoneEmulator/phone-ui-native-frame.png']=OUT/'phone-ui-native-frame.png'
files['PhoneEmulator/phone-ui-unmanaged-native-frame.png']=OUT/'phone-ui-unmanaged-native-frame.png'
for path in phone_frames:files['PhoneEmulator/Frames/'+path.name]=path
files.pop('GMarketPhoneUiTest.exe',None)
files.pop('GMarketBrightnessSettingsTest.exe',None)
for name in vehicle_host['sourceFilesSHA256']:
    files['VehicleEmulator/'+name]=ROOT/'analysis/emulator-tools'/name
files['VehicleEmulator/vehicle-build-validation.json']=vehicle_host_path
files['VehicleEmulator/build-vehicle-cerf.ps1']=ROOT/'analysis/emulator-tools/build-vehicle-cerf.ps1'
files['VehicleEmulator/test-vehicle-peer.py']=ROOT/'analysis/emulator-tools/test-vehicle-peer.py'
files['VehicleEmulator/vehicle-peer-tests-validation.json']=vehicle_peer_path
files['VehicleEmulator/vehicle-ui-app-build-validation.json']=vehicle_app_path
files['VehicleEmulator/vehicle-ui-native-boot.log']=OUT/'vehicle-ui-native-boot.log'
files['VehicleEmulator/vehicle-ui-native-frame.png']=OUT/'vehicle-ui-native-frame.png'
files['VehicleEmulator/vehicle-ui-disconnected-native-frame.png']=OUT/'vehicle-ui-disconnected-native-frame.png'
files.pop('GMarketVehicleUiTest.exe',None)
files.pop('GMarketVehicleUiApp.exe',None)
files.pop('GMarketSpeechOutputTest.exe',None)
files.pop('GMarketSpeechVadTest.exe',None)
files.pop('GMarketSpeechNameTest.exe',None)
files.pop('GMarketSpeechRootTest.exe',None)
files.pop('GMarketSpeechPplTest.exe',None)
files.pop('GMarketSpeechDialogueTest.exe',None)
files.pop('GMarketSpeechEngineTest.exe',None)
files.pop('GMarketSpeechSessionTest.exe',None)
files.pop('GMarketSpeechRunTest.exe',None)
files.pop('GMarketSpeechStopTest.exe',None)
files.pop('GMarketSpeechResultTest.exe',None)
files.pop('GMarketSpeechListenTest.exe',None)
files.pop('GMarketSpeechQdcTest.exe',None)
files.pop('GMarketSpeechEntryTest.exe',None)
files.pop('GMarketSpeechFlowTest.exe',None)
files.pop('GMarketSpeechNextTest.exe',None)
files.pop('GMarketSpeechHistoryTest.exe',None)
files.pop('GMarketSpeechRenderTest.exe',None)
files.pop('GMarketSpeechPlayTest.exe',None)
files.pop('GMarketSpeechFrameTest.exe',None)
files.pop('GMarketSpeechTurnTest.exe',None)
files.pop('GMarketSpeechWorkerTest.exe',None)
files.pop('GMarketSpeechCollectionTest.exe',None)
files.pop('GMarketSpeechControllerTest.exe',None)
files.pop('GMarketSpeechShutdownTest.exe',None)
files.pop('GMarketSpeechCollectShutdownTest.exe',None)
files.pop('GMarketSpeechRetireTest.exe',None)
files.pop('GMarketVuiRouteTest.exe',None)
files.pop('GMarketVuiShutdownTest.exe',None)
files['vui-route-native-boot.log']=OUT/'vui-route-native-boot.log'
files['controller-native-boot.log']=OUT/'controller-native-boot.log'
files['vui-shutdown-native-boot.log']=OUT/'vui-shutdown-native-boot.log'
for path in source_files:files['Source/'+path.relative_to(HERE).as_posix()]=path
files['StreamContract/speech-stream-contract-validation.json']=event_contract_path
files['StreamContract/validate_speech_stream_contract.py']=ROOT/'analysis/bluetooth-re/validate_speech_stream_contract.py'
files['VadContract/speech-vad-contract-validation.json']=vad_contract_path
files['VadContract/validate_speech_vad_contract.py']=ROOT/'analysis/bluetooth-re/validate_speech_vad_contract.py'
files['DialogueContract/speech-dialogue-contract-validation.json']=dialogue_contract_path
files['DialogueContract/validate_speech_dialogue_contract.py']=ROOT/'analysis/bluetooth-re/validate_speech_dialogue_contract.py'
files['GenericContract/speech-generic-contract-validation.json']=generic_contract_path
files['GenericContract/validate_speech_generic_contract.py']=ROOT/'analysis/bluetooth-re/validate_speech_generic_contract.py'
files['NameContract/speech-name-contract-validation.json']=name_contract_path
files['NameContract/validate_speech_name_contract.py']=ROOT/'analysis/bluetooth-re/validate_speech_name_contract.py'
files['RootContract/speech-file-contract-validation.json']=file_contract_path
files['RootContract/validate_speech_file_contract.py']=ROOT/'analysis/bluetooth-re/validate_speech_file_contract.py'
files['EmulatorFixture/test_azera_boot.py']=ROOT/'analysis/emulator-tools/test_azera_boot.py'
trace=read('speech-engine-trace-validation.json')
assert trace['passed'] and trace['attributedCallback'] is None
assert trace['probeSHA256']==engine_native['probeSHA256']
assert trace['outcome']==engine_native['outcome']
assert not trace['boundedSpeechTraceLines']
assert trace['producerSHA256']==digest(HERE/'run-speech-engine-native.py')
assert trace['sourceFilesSHA256']==engine_native['sourceFilesSHA256']
assert trace['normalHostUnchanged'] and trace['diagnosticSourceStable'] and trace['stableBytesVerified']
assert not trace['privateExceptions'] and trace['boot']['stoppedOnPrivateCompletion'] and not trace['boot']['fatalReported']
assert trace['diagnosticWrapperSHA256']==digest(HERE/'run-speech-engine-trace.py')
assert trace['diagnosticSourceSHA256']==digest(ROOT/'analysis/emulator-tools/cerf-source/cerf/socs/omap3530/azera_speech_trace.h')
assert trace['traceRegistrationSHA256']==digest(ROOT/'analysis/emulator-tools/cerf-source/cerf/socs/omap3530/azera_controller_trace.h')
assert trace['diagnosticBuildScriptSHA256']==digest(ROOT/'analysis/emulator-tools/build-speech-trace-cerf.ps1')
assert trace['emulatorSHA256']==digest(ROOT/'analysis/emulator-tools/speech-trace-host/cerf.exe')
sdk_input_path=ROOT/'analysis/bluetooth-re/speech-sdk-input-contract-validation.json'
sdk_input=json.loads(sdk_input_path.read_text())
assert sdk_input['passed'] and sdk_input['caseCount']==9
assert sdk_input['producerSHA256']==digest(ROOT/'analysis/bluetooth-re/validate_speech_sdk_input_contract.py')
assert sdk_input['originalSHA256']==digest(ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/speechpak_hyundai_api.dll')
files['SdkInputContract/speech-sdk-input-contract-validation.json']=sdk_input_path
files['SdkInputContract/validate_speech_sdk_input_contract.py']=ROOT/'analysis/bluetooth-re/validate_speech_sdk_input_contract.py'

for name in ('build-speech-trace-cerf.ps1','cerf-source/cerf/socs/omap3530/azera_speech_trace.h','cerf-source/cerf/socs/omap3530/azera_controller_trace.h'):
    files['EmulatorDiagnostic/'+Path(name).name]=ROOT/'analysis/emulator-tools'/name
for name in capture_fixture['emulatorSourceFilesSHA256']:
    files['EmulatorFixture/'+Path(name).name]=ROOT/name
manifest={'title':'G Market standalone replacement development candidate','completeReplacementReady':False,'startupTakeoverEnabled':False,
    'scope':contract['scope'],
    'physicalCarTested':False,'files':[{'path':name,'bytes':path.stat().st_size,'sha256':digest(path)} for name,path in sorted(files.items())]}
(OUT/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n');files['manifest.json']=OUT/'manifest.json'
archive=OUT.parent/'GMarket-replacement-v1-development.zip'
with zipfile.ZipFile(archive,'w',zipfile.ZIP_DEFLATED) as z:
    for name,path in sorted(files.items()):z.write(path,OUT.name+'/'+name)
with zipfile.ZipFile(archive) as z:
    for name,path in files.items():assert z.read(OUT.name+'/'+name)==path.read_bytes(),name
report={'passed':True,'zip':str(archive),'sha256':digest(archive),'files':len(files),'zipReadbackVerified':True,
    'completeReplacementReady':False,'startupTakeoverEnabled':False,'physicalCarTested':False}
(OUT/'package-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))

