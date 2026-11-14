"""Original-ROM asset ownership test, private RAM fixtures, no factory apps."""
from pathlib import Path
import hashlib,json,shutil,sys,time,re,zlib
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
OUT=HERE.parent/'GMarket-replacement-v1-candidate'
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
producer=digest(Path(__file__))
report_file=OUT/'speech-assets-native-validation.json';console_file=OUT/'speech-assets-native-console.txt'
archive=OUT/'speech-assets-native-runs'/str(time.time_ns());archive.mkdir(parents=True,exist_ok=True)
for p in (report_file,console_file):
 if p.exists():shutil.copyfile(p,archive/p.name)
share=ROOT/'analysis/prototypes/usb-startup/gmarket-speech-assets-test/share';share.mkdir(parents=True,exist_ok=True)
binary=OUT/'GMarketSpeechAssetsTest.exe';expected=digest(binary)
build=json.loads((OUT/'speech-assets-test-build-validation.json').read_text());assert build['sha256']==expected
hashes=build['sourceFilesSHA256'];assert all(digest(HERE/n)==v for n,v in hashes.items())
shutil.copyfile(binary,share/'AzeraUsbStartupProbe.exe')
(share/'GM-ASSETS-EMULATOR-ONLY.marker').write_text('Private original-ROM RAM fixtures. Never deploy this test to a headunit.\n')
fixture_root=ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/data/enu/speechpak/cnc'
fixture_names=['utf8lew2config.bin','utf8leprompts.bin','utf8lew2config_FRC.bin','utf8leprompts_FRC.bin','utf8lew2config_SPM.bin','utf8leprompts_SPM.bin']
fixtures={n:{'sha256':digest(fixture_root/n),'bytes':(fixture_root/n).stat().st_size,'crc32':zlib.crc32((fixture_root/n).read_bytes())} for n in fixture_names}
header='/* Exact original fixture lengths and CRC32; SHA256 is sealed by runner. */\nstatic const GM_U32 gm_asset_expected[3][2][2]={\n'+',\n'.join('{'+','.join('{%du,0x%08xu}'%(fixtures[fixture_names[i+j]]['bytes'],fixtures[fixture_names[i+j]]['crc32']) for j in (0,1))+'}' for i in (0,2,4))+'\n};\n'
assert (HERE/'speech-assets-fixtures.h').read_text()==header,'Fixture metadata must match exact originals'
(share/'fixtures').mkdir(exist_ok=True)
for n in fixture_names:shutil.copyfile(fixture_root/n,share/'fixtures'/n)
result_file=share/'assets-result.txt'
if result_file.exists():result_file.rename(share/f'assets-result.previous-{time.time_ns()}.txt')
sys.path.insert(0,str(ROOT/'analysis/emulator-tools'));import test_azera_boot as boot
host=HERE/'build/speech-assets-native-host';host.mkdir(parents=True,exist_ok=True)
for n in ('cerf.exe','db.json'):shutil.copyfile(boot.HOST/n,host/n)
boot.HOST=host;boot.DEVICE=host/'devices/azera-test'
result=boot.run(tag='gmarket-speech-assets-worker',guest_additions=True,application=False,seconds=100,
 micom_preview=False,usb_startup_test_root=share,usb_startup_positive_control=True,
 private_completion_marker=(result_file,'speech assets native'))
console=ROOT/'analysis/emulator-tools/azera-gmarket-speech-assets-worker-console.txt';text=console.read_text(errors='replace')
exceptions=[l for l in text.splitlines() if "Exception '" in l and "'AzeraUsbStartupProbe.exe'" in l]
outcome=result_file.read_text(encoding='utf-16') if result_file.exists() else 'NO COMPLETION'
passed=outcome=='PASS speech assets native T61 S0 E0 K0 A2 G0' and result.get('stoppedOnPrivateCompletion',False) and not result['fatalReported'] and not exceptions
stable=digest(Path(__file__))==producer and digest(binary)==expected and digest(share/'AzeraUsbStartupProbe.exe')==expected and all(digest(HERE/n)==v for n,v in hashes.items())
stable=stable and all(digest(fixture_root/n)==v['sha256'] and digest(share/'fixtures'/n)==v['sha256'] for n,v in fixtures.items())
passed=passed and stable
report={'passed':passed,'outcome':outcome,'scope':'Original CE ROM actual file, LocalAlloc/LocalFree and cleanup paths. Exact original ENU/FRC/SPM config and prompt bytes staged only into disposable RAM; optional files absent and synthetic seven-byte user data present; missing required-file refusal and retained allocation cleanup. No engine creation, synthesis or physical readiness proof.',
 'physicalHardwareTested':False,'controllerIntegrated':False,'speechEngineInitialized':False,'sourceFilesSHA256':hashes,'producerSHA256':producer,'probeSHA256':expected,'fixtureFiles':fixtures,'stableBytesVerified':stable,'privateExceptions':exceptions,'boot':result}
shutil.copyfile(console,console_file);report_file.write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','outcome','scope')},indent=2))
if not passed:raise SystemExit(1)
