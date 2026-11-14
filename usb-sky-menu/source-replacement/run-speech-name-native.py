"""Native CE exact-module name export binding and secondary reference lifetime."""
from pathlib import Path
import hashlib,json,re,shutil,sys,time
import native_host
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1];sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile
OUT=HERE.parent/'GMarket-replacement-v1-candidate'
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
producer=digest(Path(__file__));report_file=OUT/'speech-name-native-validation.json';console_file=OUT/'speech-name-native-console.txt'
archive=OUT/'speech-name-native-runs'/str(time.time_ns())
if report_file.exists() or console_file.exists():
 archive.mkdir(parents=True,exist_ok=True)
 for p in (report_file,console_file):
  if p.exists():shutil.copyfile(p,archive/p.name)
binary=OUT/'GMarketSpeechNameTest.exe';expected=digest(binary)
build=json.loads((OUT/'speech-name-test-build-validation.json').read_text());assert build['sha256']==expected
hashes=build['sourceFilesSHA256'];assert all(digest(HERE/n)==v for n,v in hashes.items())
sys.path.insert(0,str(ROOT/'analysis/emulator-tools'));import test_azera_boot as boot
host=native_host.prepare(boot,'speech-name-native-host');host_binary=boot.HOST/'cerf.exe';host_hash=digest(host_binary)
share=ROOT/'analysis/prototypes/usb-startup/gmarket-speech-name-test/share';share.mkdir(parents=True,exist_ok=True)
shutil.copyfile(binary,share/'AzeraUsbStartupProbe.exe')
(share/'GM-NAME-EMULATOR-ONLY.marker').write_text('Private original-ROM DLL/name binding probe only. Never deploy to a headunit.\n')
factory=ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK';rom=ROOT/'analysis/firmware/os-extracted/fs/Windows'
files={p.name.lower():p for p in factory.iterdir() if p.is_file()};romfiles={p.name.lower():p for p in rom.iterdir() if p.is_file()}
fixtures={};dependencies={};todo=['speechpak_hyundai_api.dll'];seen=set()
while todo:
 name=todo.pop().lower()
 if name in seen:continue
 seen.add(name);source=files.get(name) or romfiles.get(name);assert source,name
 pe=pefile.PE(str(source));imports=[d.dll.decode().lower() for d in getattr(pe,'DIRECTORY_ENTRY_IMPORT',[])];dependencies[name]=imports
 if source.parent==factory:
  fixtures[source.name]={'sha256':digest(source),'bytes':source.stat().st_size};shutil.copyfile(source,share/source.name);todo.extend(imports)
result_file=share/'name-result.txt'
if result_file.exists():result_file.rename(share/f'name-result.previous-{time.time_ns()}.txt')
result=boot.run(tag='gmarket-speech-name-worker',guest_additions=True,application=False,seconds=100,
 micom_preview=False,usb_startup_test_root=share,usb_startup_positive_control=True,
 private_completion_marker=(result_file,'name native binding'))
console=ROOT/'analysis/emulator-tools/azera-gmarket-speech-name-worker-boot.log';text=console.read_text(errors='replace')
exceptions=[l for l in text.splitlines() if "Exception '" in l and "'AzeraUsbStartupProbe.exe'" in l]
outcome=result_file.read_text(encoding='utf-16') if result_file.exists() else 'NO COMPLETION'
stable=(digest(Path(__file__))==producer and digest(binary)==expected and digest(share/'AzeraUsbStartupProbe.exe')==expected
 and digest(host_binary)==host_hash and all(digest(HERE/n)==v for n,v in hashes.items())
 and all(digest(factory/n)==v['sha256'] and digest(share/n)==v['sha256'] for n,v in fixtures.items()))
passed=outcome=='PASS name native binding T42 S0 E0 K0' and stable and result['stoppedOnPrivateCompletion'] and not result['fatalReported'] and not exceptions
report={'passed':passed,'outcome':outcome,'nativeHost':host,'emulatorSHA256':host_hash,
 'scope':'Original CE loader pins the exact speech module, resolves lhs_pakDlgBorrowName and retains its second reference after primary library close, three complete rounds. Empty/synthetic-state guards refuse calls; no native SDK name function invocation, initialized engine, recognition or physical readiness evidence.',
 'nativeExportBindingEvidence':passed,'secondaryReferenceEvidence':passed,'nativeNameFunctionInvoked':False,
 'physicalHardwareTested':False,'controllerIntegrated':False,'speechEngineInitialized':False,
 'sourceFilesSHA256':hashes,'producerSHA256':producer,'probeSHA256':expected,'fixtureFiles':fixtures,'dependencies':dependencies,
 'stableBytesVerified':stable,'privateExceptions':exceptions,'boot':result}
shutil.copyfile(console,console_file);report_file.write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','outcome','scope')},indent=2))
if not passed:raise SystemExit(1)
