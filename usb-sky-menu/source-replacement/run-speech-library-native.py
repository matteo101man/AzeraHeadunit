"""Actual retained DLL export binding on original CE ROM; no engine creation."""
from pathlib import Path
import hashlib,json,shutil,sys,time,re
import pefile
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
OUT=HERE.parent/'GMarket-replacement-v1-candidate'
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
producer=digest(Path(__file__));report_file=OUT/'speech-library-native-validation.json';console_file=OUT/'speech-library-native-console.txt'
archive=OUT/'speech-library-native-runs'/str(time.time_ns());archive.mkdir(parents=True,exist_ok=True)
for p in (report_file,console_file):
 if p.exists():shutil.copyfile(p,archive/p.name)
share=ROOT/'analysis/prototypes/usb-startup/gmarket-speech-library-test/share';share.mkdir(parents=True,exist_ok=True)
binary=OUT/'GMarketSpeechLibraryTest.exe';expected=digest(binary)
build=json.loads((OUT/'speech-library-test-build-validation.json').read_text());assert build['sha256']==expected
hashes=build['sourceFilesSHA256'];assert all(digest(HERE/n)==v for n,v in hashes.items())
shutil.copyfile(binary,share/'AzeraUsbStartupProbe.exe')
(share/'GM-LIBRARY-EMULATOR-ONLY.marker').write_text('Private original-ROM DLL loader fixture. Never deploy this test to a headunit.\n')
factory=ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK';rom=ROOT/'analysis/firmware/os-extracted/fs/Windows'
files={p.name.lower():p for p in factory.iterdir() if p.is_file()};romfiles={p.name.lower():p for p in rom.iterdir() if p.is_file()}
fixtures={};dependencies={};todo=['speechpak_hyundai_api.dll'];seen=set()
while todo:
 name=todo.pop().lower()
 if name in seen:continue
 seen.add(name);source=files.get(name) or romfiles.get(name);assert source,name
 pe=pefile.PE(str(source));imports=[d.dll.decode().lower() for d in getattr(pe,'DIRECTORY_ENTRY_IMPORT',[])]
 dependencies[name]=imports
 if source.parent==factory:
  fixtures[source.name]={'sha256':digest(source),'bytes':source.stat().st_size};shutil.copyfile(source,share/source.name)
  todo.extend(imports)
 # OEM ROM modules have loader-specific implicit dependencies already present.
result_file=share/'library-result.txt'
if result_file.exists():result_file.rename(share/f'library-result.previous-{time.time_ns()}.txt')
sys.path.insert(0,str(ROOT/'analysis/emulator-tools'));import test_azera_boot as boot
host=HERE/'build/speech-library-native-host';host.mkdir(parents=True,exist_ok=True)
for n in ('cerf.exe','db.json'):shutil.copyfile(boot.HOST/n,host/n)
boot.HOST=host;boot.DEVICE=host/'devices/azera-test'
result=boot.run(tag='gmarket-speech-library-worker',guest_additions=True,application=False,seconds=100,
 micom_preview=False,usb_startup_test_root=share,usb_startup_positive_control=True,
 private_completion_marker=(result_file,'speech library native'))
console=ROOT/'analysis/emulator-tools/azera-gmarket-speech-library-worker-console.txt';text=console.read_text(errors='replace')
exceptions=[l for l in text.splitlines() if "Exception '" in l and "'AzeraUsbStartupProbe.exe'" in l]
outcome=result_file.read_text(encoding='utf-16') if result_file.exists() else 'NO COMPLETION'
passed=bool(re.fullmatch(r'PASS speech library native T48 S0 E[1-9][0-9]* K0 A[1-9][0-9]*',outcome)) and result.get('stoppedOnPrivateCompletion',False) and not result['fatalReported'] and not exceptions
stable=digest(Path(__file__))==producer and digest(binary)==expected and digest(share/'AzeraUsbStartupProbe.exe')==expected and all(digest(HERE/n)==v for n,v in hashes.items())
stable=stable and all(digest(factory/n)==v['sha256'] and digest(share/n)==v['sha256'] for n,v in fixtures.items())
passed=passed and stable
report={'passed':passed,'outcome':outcome,'scope':'Actual original CE loader resolves ten retained speech exports and dependencies, three load/unload rounds, refusal while synthetic engine state/handle is live, missing DLL refusal. No engine creation or callback execution, synthesis, recognition or physical readiness proof.',
 'physicalHardwareTested':False,'controllerIntegrated':False,'speechEngineInitialized':False,'sourceFilesSHA256':hashes,'producerSHA256':producer,'probeSHA256':expected,'fixtureFiles':fixtures,'dependencies':dependencies,'stableBytesVerified':stable,'privateExceptions':exceptions,'boot':result}
shutil.copyfile(console,console_file);report_file.write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','outcome','scope','dependencies')},indent=2))
if not passed:raise SystemExit(1)
