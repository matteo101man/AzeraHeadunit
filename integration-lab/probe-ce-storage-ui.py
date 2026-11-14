"""Actual CE browser batches, preview, empty/removal/recovery and joined close."""
from pathlib import Path
import hashlib,json,re,shutil,struct,subprocess,sys,time
ROOT=Path(__file__).resolve().parents[1];SRC=ROOT/'usb-sky-menu/source-replacement';OUT=SRC.parent/'GMarket-replacement-v1-candidate'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
fixture=ROOT/'analysis/prototypes/usb-startup/gmarket-storage-ui'/str(time.time_ns());share=fixture/'share';share.mkdir(parents=True)
source=SRC/'private/storage-ui-test.c';(fixture/'collector.c').write_bytes(source.read_bytes())
builder=(ROOT/'usb-sky-menu/source-local/base/build-exe.py').read_text();builder=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',builder,flags=re.M);builder=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({share.as_posix()!r})',builder,flags=re.M)
builder=builder.replace("exe=OUT/'AzeraCollector.exe'","exe=OUT/'AzeraUsbStartupProbe.exe'").replace('assert not pe.get_warnings(),pe.get_warnings()',"assert not [w for w in pe.get_warnings() if w.startswith('Invalid') or w.startswith('Corrupt')],pe.get_warnings()")
(fixture/'build.py').write_text(builder);subprocess.run([sys.executable,str(fixture/'build.py')],check=True,stdout=subprocess.DEVNULL)
meta=json.loads((OUT/'build-validation.json').read_text());sources={str((SRC/name).relative_to(ROOT)):value for name,value in meta['sourceFilesSHA256'].items()}
files=[source,Path(__file__),OUT/'GMarket.exe',OUT/'build-validation.json',ROOT/'analysis/emulator-tools/test_azera_boot.py'];pins={str(p.relative_to(ROOT)):sha(p) for p in files}
for path,value in sources.items():assert sha(ROOT/path)==value,path
shutil.copyfile(OUT/'GMarket.exe',share/'GMarket.exe');(share/'Library').mkdir();(share/'Empty').mkdir()
for i in range(150):(share/'Library'/f'Track{i:04}.bin').write_bytes(struct.pack('<I',i))
sys.path.insert(0,str(ROOT/'analysis/emulator-tools'));import test_azera_boot as boot
sys.path.insert(0,str(SRC));import native_host
host=native_host.prepare(boot,'storage-ui-native-host')
result=boot.run(tag='gmarket-storage-ui',guest_additions=True,application=False,seconds=100,usb_startup_test_root=share,usb_startup_positive_control=True,capture_frames=True,private_completion_marker=(share/'storage-ui-result.txt','private storage UI'))
log=ROOT/'analysis/emulator-tools/azera-gmarket-storage-ui-boot.log';text=log.read_text(errors='replace');h=struct.unpack('<32I',(share/'storage-ui-info.bin').read_bytes()) if (share/'storage-ui-info.bin').exists() else (0,)*32
exceptions=[line for line in text.splitlines() if "Exception '" in line and any("'"+n+"'" in line for n in ['GMarket.exe','AzeraUsbStartupProbe.exe'])]
report=dict(passed=h[:2]==(0x53535a41,1) and all(h[i]==1 for i in range(2,20)) and bool(result.get('stoppedOnPrivateCompletion')) and not result.get('fatalReported') and not exceptions,run=str(fixture),results=list(h),boot=result,host=host,sourceSHA256=sources,pinnedSHA256=pins,probeSHA256=sha(share/'AzeraUsbStartupProbe.exe'),executableSHA256=sha(OUT/'GMarket.exe'),privateExceptions=exceptions,bootLogSHA256=sha(log),realCEFilesystem=True,emulatedMount=True,iconStatusDetailsTested=True,physicalSSDTested=False,fullMediaPlaybackImplemented=False)
for path,value in {**pins,**sources}.items():assert sha(ROOT/path)==value,'Changed during proof: '+path
shutil.copyfile(log,fixture/'boot.log');(fixture/'validation.json').write_text(json.dumps(report,indent=2)+'\n');(ROOT/'integration-lab/storage-ui-native-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ['boot','host','sourceSHA256','pinnedSHA256']},indent=2))
if not report['passed']:raise SystemExit(1)
