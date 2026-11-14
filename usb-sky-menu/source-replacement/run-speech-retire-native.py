"""Real root/PPL creation dependency probe; no recognition or command dispatch."""
from pathlib import Path
import hashlib,json,shutil,sys,time,re
import native_host
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1];sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile
OUT=HERE.parent/'GMarket-replacement-v1-candidate'
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
producer=digest(Path(__file__));report_file=OUT/'speech-retire-native-validation.json';console_file=OUT/'speech-retire-native-console.txt'
archive=OUT/'speech-retire-native-runs'/str(time.time_ns())
if report_file.exists() or console_file.exists():
 archive.mkdir(parents=True,exist_ok=True)
 for p in (report_file,console_file):
  if p.exists():shutil.copyfile(p,archive/p.name)
binary=OUT/'GMarketSpeechRetireTest.exe';expected=digest(binary)
build=json.loads((OUT/'speech-retire-test-build-validation.json').read_text());assert build['sha256']==expected
hashes=build['sourceFilesSHA256'];assert all(digest(HERE/n)==v for n,v in hashes.items())
sys.path.insert(0,str(ROOT/'analysis/emulator-tools'));import test_azera_boot as boot
boot_hash=digest(Path(boot.__file__))
host=native_host.prepare(boot,'speech-retire-native-host');host_binary=boot.HOST/'cerf.exe';host_hash=digest(host_binary)
share=ROOT/'analysis/prototypes/usb-startup/gmarket-speech-retire-test/share';share.mkdir(parents=True,exist_ok=True)
shutil.copyfile(binary,share/'AzeraUsbStartupProbe.exe')
(share/'GM-ENGINE-EMULATOR-ONLY.marker').write_text('Private original-ROM root/PPL dependency probe. Never deploy to a headunit.\n')
factory=ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK';rom=ROOT/'analysis/firmware/os-extracted/fs/Windows'
files={p.name.lower():p for p in factory.iterdir() if p.is_file()};romfiles={p.name.lower():p for p in rom.iterdir() if p.is_file()}
fixtures={};dependencies={};todo=['speechpak_hyundai_api.dll','vocon3200g2penu.dll'];seen=set()
external_root=share.parent/'readonly-ASR';external_fixtures={};mapped_headers={}
for name in ('ps_vf_samantha_dri_40plus_vssq5_f22.dat','ps_vf_samanthaslow_dri40s_vssq5_f22.dat'):
 source=ROOT/'RealSpeakSolov4/speech/components'/name
 destination=external_root/'ASR_DB/RealSpeakSolov4/speech/components'/name
 destination.parent.mkdir(parents=True,exist_ok=True)
 source_hash=digest(source)
 if not destination.is_file() or digest(destination)!=source_hash:shutil.copyfile(source,destination)
 external_fixtures[name]={'source':str(source),'copy':str(destination),'sha256':source_hash,'bytes':source.stat().st_size}
while todo:
 name=todo.pop().lower()
 if name in seen:continue
 seen.add(name);source=files.get(name) or romfiles.get(name);assert source,name
 pe=pefile.PE(str(source));imports=[d.dll.decode().lower() for d in getattr(pe,'DIRECTORY_ENTRY_IMPORT',[])];dependencies[name]=imports
 if source.parent==factory:
  fixtures[source.relative_to(factory).as_posix()]={'sha256':digest(source),'bytes':source.stat().st_size};shutil.copyfile(source,share/source.name);todo.extend(imports)
(share/'fixtures').mkdir(exist_ok=True)
for name in ('utf8lew2config.bin','utf8leprompts.bin'):
 source=factory/'data/enu/speechpak/cnc'/name;key=source.relative_to(factory).as_posix()
 fixtures[key]={'sha256':digest(source),'bytes':source.stat().st_size,'stagedPath':'fixtures/'+name};shutil.copyfile(source,share/'fixtures'/name)
for path in ('data/ENU/models/acmod3200_car_enu_f16_compact_lew2.dat','data/ENU/models/ddg2p_enu_vadvde_ttsasr_large_char_lew2.dat','data/enu/speechpak/vad/spawords.dcb'):
 source=factory/path;fixtures[path]={'sha256':digest(source),'bytes':source.stat().st_size,'stagedPath':'fixtures/'+source.name};shutil.copyfile(source,share/'fixtures'/source.name)
resource_manifest=OUT/'speech-ppl-fixtures.json';resource_hash=digest(resource_manifest)
resources=json.loads(resource_manifest.read_text());assert resources['producerSHA256']==digest(HERE/'prepare-speech-ppl-fixtures.py');assert resources['headerSHA256']==digest(HERE/'speech-ppl-fixtures.h')
for path,info in resources['files'].items():
 source=factory/path;assert digest(source)==info['sha256'] and source.stat().st_size==info['bytes']
 destination=share/'resources'/path;destination.parent.mkdir(parents=True,exist_ok=True);shutil.copyfile(source,destination)
 fixtures[path]={**info,'stagedPath':'resources/'+path}
 if source.suffix.lower()=='.hdr':
  original=source.read_bytes();mapped=original.replace(b'DATA.FILE:\\DiskA2\\ASR_DB\\',b'DATA.FILE:\\DiskB\\__maps_DiskA2\\ASR_DB\\')
  if mapped!=original:
   destination.write_bytes(mapped);fixtures[path]['stagedSHA256']=digest(destination)
   mapped_headers[path]={'originalSHA256':info['sha256'],'stagedSHA256':digest(destination)}
grammar_manifest=OUT/'speech-dialogue-fixtures.json';grammar_hash=digest(grammar_manifest);grammar=json.loads(grammar_manifest.read_text())
assert grammar['producerSHA256']==digest(HERE/'prepare-speech-dialogue-fixtures.py') and grammar['headerSHA256']==digest(HERE/'speech-dialogue-fixtures.h')
for path,info in grammar['files'].items():
 source=factory/path;assert digest(source)==info['sha256'];destination=share/'grammar'/path;destination.parent.mkdir(parents=True,exist_ok=True);shutil.copyfile(source,destination)
 fixtures[path]={**info,'stagedPath':'grammar/'+path}
result_file=share/'retire-result.txt';progress_file=share/'retire-progress.txt'
phonebook_source=ROOT/'My Device/DiskA3/ASR/PhoneBook.asr';phonebook_hash=digest(phonebook_source)
shutil.copyfile(phonebook_source,share/'fixtures/PhoneBook.asr')
for p in (result_file,progress_file):
 if p.exists():p.rename(share/f'{p.stem}.previous-{time.time_ns()}.txt')
result=boot.run(tag='gmarket-speech-retire-worker',guest_additions=True,application=False,seconds=150,
 micom_preview=False,usb_startup_test_root=share,usb_startup_positive_control=True,stop_on_private_exception=True,
 private_completion_marker=(result_file,'retire native'),readonly_asr_root=external_root,microphone_fixture=True,extra_logs=('PERIPH',))
console=ROOT/'analysis/emulator-tools/azera-gmarket-speech-retire-worker-console.txt'
full_log=ROOT/'analysis/emulator-tools/azera-gmarket-speech-retire-worker-boot.log';text=full_log.read_text(errors='replace')
exceptions=[l for l in text.splitlines() if "Exception '" in l and "'AzeraUsbStartupProbe.exe'" in l]
outcome=result_file.read_text(encoding='utf-16') if result_file.exists() else 'NO COMPLETION'
progress=progress_file.read_text(encoding='utf-16') if progress_file.exists() else 'NO PROGRESS'
stable=(digest(Path(__file__))==producer and digest(binary)==expected and digest(share/'AzeraUsbStartupProbe.exe')==expected
 and digest(host_binary)==host_hash and all(digest(HERE/n)==v for n,v in hashes.items())
 and all(digest(factory/n)==v['sha256'] and digest(share/v.get('stagedPath',Path(n).name))==v.get('stagedSHA256',v['sha256']) for n,v in fixtures.items())
 and all(digest(Path(v['source']))==v['sha256']==digest(Path(v['copy'])) for v in external_fixtures.values())
 and digest(Path(boot.__file__))==boot_hash and digest(resource_manifest)==resource_hash
 and digest(HERE/'prepare-speech-ppl-fixtures.py')==resources['producerSHA256']
 and digest(grammar_manifest)==grammar_hash and digest(HERE/'prepare-speech-dialogue-fixtures.py')==grammar['producerSHA256']
 and digest(phonebook_source)==phonebook_hash==digest(share/'fixtures/PhoneBook.asr'))
counter_pattern=r' a([0-9]+) b([0-9]+) c([0-9]+) d([0-9]+) e([0-9]+) f([0-9]+) g([0-9]+) h([0-9]+) i([0-9]+) j([0-9]+)'
counter_match=re.search(counter_pattern+'$',outcome)
counters=dict(zip(('inputOpen','inputStart','inputFrames','inputReturns','inputSamples','outputOpen','outputPuts','outputSamples','outputClose','outputCloseEntered'),map(int,counter_match.groups()))) if counter_match else {}
fixture_enabled='[Azera-Microphone-Fixture] SYNTHETIC zero ADC input enabled;' in text
fixture_delivery='[Azera-Microphone-Fixture] delivered zero ADC half' in text
passed=bool(re.fullmatch(r'PASS retire native T299 S0 E0 K0 R1 N1 P1 A0 I0 O0 F0 B[0-9]+ Z4096 G0 V0 Q0 J[0-9]+ U[0-9]+ H0 D0 L0 C0 X[01] M0 W0 Z0'+counter_pattern,outcome)) and stable and result['stoppedOnPrivateCompletion'] and not result['fatalReported'] and not exceptions and fixture_enabled and fixture_delivery and counters['inputFrames']>=4 and counters['inputReturns']>=4
cleanup_checkpoint=bool(re.fullmatch(r'FAIL retire native T243 S72 E0 K0 R1 N1 P1 A0 I0 O0 F0 B5120 Z4096 G0 V0 Q0 J2 U0 H0 D0 L0 C0 X0 M0 W0 Z0'+counter_pattern,outcome)) and stable and result['stoppedOnPrivateCompletion'] and not result['fatalReported'] and not exceptions
observed_run_error=bool(re.fullmatch(r'FAIL retire native T221 S61 E0 K2 R1 N1 P1 A0 I0 O11 F0 B5120 Z4096 G0 V0 Q0 J1 U0 H0 D0 L2271224064 C0 X7 M4 W0 Z0',outcome))
joined=bool((passed or observed_run_error) and stable and result['stoppedOnPrivateCompletion'] and not result['fatalReported'] and not exceptions)
report={'passed':passed,'outcome':outcome,'progress':progress,'nativeHost':host,'emulatorSHA256':host_hash,'counters':counters,'syntheticADCEnabledTrace':fixture_enabled,'syntheticADCDeliveryTrace':fixture_delivery,'nativeConstructorRunStopResultCleanupCheckpoint':cleanup_checkpoint or passed,
 'scope':'Private synthetic zero-ADC listening experiment, observed maintained input open/start/get/return counters; requires at least four frame leases and returns before Stop. No physical microphone or recognized phrase proof. Original-ROM full engine, configured PPL <F_say_command> entry prompt before capture, and owned CNC MainMenuVAD Run/Stop/join, coordinated voice controller automatically advances CE Run/Stop workers polled with zero-timeout terminal-handle confirmation and joined reusable turn result create/copy/close on a separately polled CE collection worker with duplicate guard and clear, followed by separate SDK result creation, nonempty terminated bounded choice copy, actual cancellation-result-to-frame adapter invocation with owned plan/arguments or explicitly cleared unsupported choice, cleared slot scratch, and guarded non-navigation planner invocation, explicit radio/map fixture planning, empty/missing slot query after cancellation, result close and retained owned copy, followed by replacing MainMenuVAD with CNC Phone and then VAD DialogDialNumber using explicit owned choice fixtures, exact borrowed-name checks, Back and Repeat restoring Phone through owned history and real SDK replacements, owned restored-prompt and slotted AM-frequency fixture preparation, missing-slot rejection, history clear, then coordinated idle shutdown reaches QUIESCED, revokes the session, and asynchronous dialogue/engine/result-binding/session-loader retirement on a separately joined CE worker followed by input attachment/name/library/services/assets cleanup. Slotted AM-frequency PlayPrompt and XM-category SpeakText then PlayPrompt execute through the production owner with synthetic authority and explicit fixture values; output samples must increase after each job. This does not prove audible playback, recognition or a valid hardware command. Subsequent Phone/DialNumber Run and commands are not tested. Listening evidence requires the entire 299-check probe to pass with stable sources/resources/host/ROM. Cancellation uses synthetic audio authority and no supplied speech; no recognized phrase, populated native slot values, command dispatch, controller integration or physical proof.',
 'nativeDialogueDeviceEvidence':joined,'nativeRootCreationEvidence':joined,'nativeRunStopJoinedEvidence':joined,'nativeRunStopCleanCompletionEvidence':passed,'nativeOwnedResultEvidence':passed,'nativeChoiceCopyEvidence':passed,'nativeEmptySlotQueryEvidence':passed,'nativeSyntheticListeningEvidence':passed,'nativeQdcPhoneMenuEvidence':passed,'nativeFactoryEntryPromptEvidence':passed,'nativeOwnedFlowPlannerEvidence':passed,'nativeNextDialogueCreationEvidence':passed,'nativeCncToVadTransitionEvidence':passed,'nativeHistoryRestoreEvidence':passed,'nativeOwnedRenderPreparationEvidence':passed,'nativeOwnedPromptTextPlaybackEvidence':passed,'nativeOwnedResultFrameMappingInvoked':passed,'nativeJoinedTurnCollectionEvidence':passed,'nativeCeWorkerJoinEvidence':passed,'nativeCeResultCollectionWorkerEvidence':passed,'nativeCoordinatedVoiceControllerEvidence':passed,'nativeSdkRetirementWorkerEvidence':passed,'nativePopulatedSlotsVerified':False,'nativeStopReturnedSuccessfully':joined,'nativeRunError':2271224064 if joined and observed_run_error else (0 if passed else None),'nativeCleanupVerified':passed,
 'nativeNameFunctionInvoked':joined,'nativeDialogueHandleEvidence':joined,'nativePlainPromptHandleEvidence':joined,'nativeConfiguredPromptHandleEvidence':joined,'partialRootNameGuardEvidence':joined,
 'syntheticADCInput':True,'physicalHardwareTested':False,'controllerIntegrated':False,'speechEngineInitialized':joined,'syntheticSoundUseGrant':True,
 'sourceFilesSHA256':hashes,'producerSHA256':producer,'probeSHA256':expected,'fixtureFiles':fixtures,'dependencies':dependencies,
 'externalVoiceFonts':external_fixtures,'mappedHeaders':mapped_headers,'bootHarnessSHA256':boot_hash,
 'resourceManifestSHA256':resource_hash,'resourceProducerSHA256':resources['producerSHA256'],
 'grammarManifestSHA256':grammar_hash,'grammarProducerSHA256':grammar['producerSHA256'],
 'phonebookFixture':{'source':str(phonebook_source),'sha256':phonebook_hash,'bytes':phonebook_source.stat().st_size,'contentsLogged':False},
 'stableBytesVerified':stable,'privateExceptions':exceptions,'boot':result}
shutil.copyfile(full_log,console_file);report_file.write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','outcome','progress','scope')},indent=2))
if not passed:raise SystemExit(1)
