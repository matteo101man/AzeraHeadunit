"""Real root/PPL creation dependency probe; no recognizer/dialogue dispatch."""
from pathlib import Path
import hashlib,json,shutil,sys,time,re
import native_host
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1];sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile
OUT=HERE.parent/'GMarket-replacement-v1-candidate'
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
producer=digest(Path(__file__));report_file=OUT/'speech-root-native-validation.json';console_file=OUT/'speech-root-native-console.txt'
archive=OUT/'speech-root-native-runs'/str(time.time_ns())
if report_file.exists() or console_file.exists():
 archive.mkdir(parents=True,exist_ok=True)
 for p in (report_file,console_file):
  if p.exists():shutil.copyfile(p,archive/p.name)
binary=OUT/'GMarketSpeechRootTest.exe';expected=digest(binary)
build=json.loads((OUT/'speech-root-test-build-validation.json').read_text());assert build['sha256']==expected
hashes=build['sourceFilesSHA256'];assert all(digest(HERE/n)==v for n,v in hashes.items())
sys.path.insert(0,str(ROOT/'analysis/emulator-tools'));import test_azera_boot as boot
host=native_host.prepare(boot,'speech-root-native-host');host_binary=boot.HOST/'cerf.exe';host_hash=digest(host_binary)
share=ROOT/'analysis/prototypes/usb-startup/gmarket-speech-root-test/share';share.mkdir(parents=True,exist_ok=True)
shutil.copyfile(binary,share/'AzeraUsbStartupProbe.exe')
(share/'GM-ROOT-EMULATOR-ONLY.marker').write_text('Private original-ROM root/PPL dependency probe. Never deploy to a headunit.\n')
factory=ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK';rom=ROOT/'analysis/firmware/os-extracted/fs/Windows'
files={p.name.lower():p for p in factory.iterdir() if p.is_file()};romfiles={p.name.lower():p for p in rom.iterdir() if p.is_file()}
fixtures={};dependencies={};todo=['speechpak_hyundai_api.dll'];seen=set()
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
result_file=share/'root-result.txt';progress_file=share/'root-progress.txt'
for p in (result_file,progress_file):
 if p.exists():p.rename(share/f'{p.stem}.previous-{time.time_ns()}.txt')
result=boot.run(tag='gmarket-speech-root-worker',guest_additions=True,application=False,seconds=100,
 micom_preview=False,usb_startup_test_root=share,usb_startup_positive_control=True,stop_on_private_exception=True,
 private_completion_marker=(result_file,'root native'))
console=ROOT/'analysis/emulator-tools/azera-gmarket-speech-root-worker-console.txt'
full_log=ROOT/'analysis/emulator-tools/azera-gmarket-speech-root-worker-boot.log';text=full_log.read_text(errors='replace')
exceptions=[l for l in text.splitlines() if "Exception '" in l and "'AzeraUsbStartupProbe.exe'" in l]
outcome=result_file.read_text(encoding='utf-16') if result_file.exists() else 'NO COMPLETION'
progress=progress_file.read_text(encoding='utf-16') if progress_file.exists() else 'NO PROGRESS'
stable=(digest(Path(__file__))==producer and digest(binary)==expected and digest(share/'AzeraUsbStartupProbe.exe')==expected
 and digest(host_binary)==host_hash and all(digest(HERE/n)==v for n,v in hashes.items())
 and all(digest(factory/n)==v['sha256'] and digest(share/v.get('stagedPath',Path(n).name))==v['sha256'] for n,v in fixtures.items()))
passed=bool(re.fullmatch(r'PASS root native T25 S0 E0 K0 R1 N0 P1 A0 I0 O0 F0 B[0-9]+ Z4096',outcome)) and stable and result['stoppedOnPrivateCompletion'] and not result['fatalReported'] and not exceptions
report={'passed':passed,'outcome':outcome,'progress':progress,'nativeHost':host,'emulatorSHA256':host_hash,
 'scope':'Dependency probe invokes retained root and plain PPL creation with maintained service/audio callbacks, exact ENU config/prompts/models and private 8MiB object store. Getter is refused for partial root. Production cleanup closes handles. No configured PPL, VAD/VDE/CNC, native name invocation, synthesis, actual audio grant, recognition, controller integration or physical readiness proof.',
 'nativeRootCreationEvidence':passed,'nativeNameFunctionInvoked':False,'nativePlainPromptHandleEvidence':passed,'nativeConfiguredPromptHandleEvidence':False,'partialRootNameGuardEvidence':passed,
 'physicalHardwareTested':False,'controllerIntegrated':False,'speechEngineInitialized':False,'syntheticSoundUseGrant':True,
 'sourceFilesSHA256':hashes,'producerSHA256':producer,'probeSHA256':expected,'fixtureFiles':fixtures,'dependencies':dependencies,
 'stableBytesVerified':stable,'privateExceptions':exceptions,'boot':result}
shutil.copyfile(full_log,console_file);report_file.write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','outcome','progress','scope')},indent=2))
if not passed:raise SystemExit(1)
