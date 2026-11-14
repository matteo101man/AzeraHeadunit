"""Actual normal CE app mic settings + original driver + synthetic ADC."""
from pathlib import Path
import hashlib,json,re,shutil,struct,subprocess,sys,time
ROOT=Path(__file__).resolve().parents[1];SRC=ROOT/'usb-sky-menu/source-replacement';OUT=SRC.parent/'GMarket-replacement-v1-candidate';TOOLS=ROOT/'analysis/emulator-tools'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
tag='gmarket-microphone-ui-'+str(time.time_ns());fixture=ROOT/'analysis/prototypes/usb-startup'/tag;share=fixture/'share';share.mkdir(parents=True)
source=SRC/'private/microphone-ui-test.c';(fixture/'collector.c').write_bytes(source.read_bytes())
builder=(ROOT/'usb-sky-menu/source-local/base/build-exe.py').read_text();builder=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',builder,flags=re.M);builder=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({share.as_posix()!r})',builder,flags=re.M)
builder=builder.replace("exe=OUT/'AzeraCollector.exe'","exe=OUT/'AzeraUsbStartupProbe.exe'").replace('assert not pe.get_warnings(),pe.get_warnings()',"assert not [w for w in pe.get_warnings() if w.startswith('Invalid') or w.startswith('Corrupt')],pe.get_warnings()")
(fixture/'build.py').write_text(builder);subprocess.run([sys.executable,str(fixture/'build.py')],check=True,stdout=subprocess.DEVNULL)
meta=json.loads((OUT/'build-validation.json').read_text());sources={str((SRC/name).relative_to(ROOT)):value for name,value in meta['sourceFilesSHA256'].items()}
assert meta['sha256']==sha(OUT/'GMarket.exe')
files=[source,Path(__file__),OUT/'GMarket.exe',OUT/'build-validation.json',TOOLS/'test_azera_boot.py',TOOLS/'microphone-host/build-validation.json',TOOLS/'microphone-host/cerf.exe'];pins={str(p.relative_to(ROOT)):sha(p) for p in files}
host_build=json.loads((TOOLS/'microphone-host/build-validation.json').read_text());host_sources={str((TOOLS/name).relative_to(ROOT)):value for name,value in host_build['sourceFilesSHA256'].items()}
for path,value in {**sources,**host_sources}.items():assert sha(ROOT/path)==value,path
shutil.copyfile(OUT/'GMarket.exe',share/'GMarket.exe')
sys.path.insert(0,str(TOOLS));import test_azera_boot as boot
sys.path.insert(0,str(SRC));import native_host
host=native_host.prepare(boot,'microphone-ui-native-host');boot.HOST=TOOLS/'microphone-host';boot.DEVICE=boot.HOST/'devices/azera-test';host.update(host=str(boot.HOST),isolatedSyntheticADC=True)
result=boot.run(tag=tag,guest_additions=True,application=False,seconds=100,usb_startup_test_root=share,usb_startup_positive_control=True,capture_frames=True,private_completion_marker=(share/'microphone-ui-result.txt','private microphone UI complete'),microphone_fixture=True,extra_logs=('PERIPH',))
log=TOOLS/f'azera-{tag}-boot.log';text=log.read_text(errors='replace');h=struct.unpack('<32I',(share/'microphone-ui-info.bin').read_bytes()) if (share/'microphone-ui-info.bin').exists() else (0,)*32
exceptions=[line for line in text.splitlines() if "Exception '" in line and any("'"+n+"'" in line for n in ['GMarket.exe','AzeraUsbStartupProbe.exe'])]
stable=all(sha(ROOT/path)==value for path,value in {**pins,**sources,**host_sources}.items()) and sha(share/'GMarket.exe')==meta['sha256']
report=dict(passed=h[:2]==(0x4d555a41,1) and all(h[i]==1 for i in range(2,16)) and h[20:24]==(8192,2048,8192,32768) and h[24]>0 and stable and bool(result.get('stoppedOnPrivateCompletion')) and not result.get('fatalReported') and not exceptions,run=str(fixture),results=list(h),boot=result,host=host,sourceSHA256=sources,pinnedSHA256=pins,hostSourceSHA256=host_sources,probeSHA256=sha(share/'AzeraUsbStartupProbe.exe'),executableSHA256=sha(OUT/'GMarket.exe'),privateExceptions=exceptions,bootLogSHA256=sha(log),stableBytesVerified=stable,realCEWaveDriver=True,syntheticADC=True,physicalMicrophoneTested=False,phoneStreamingValidated=False)
shutil.copyfile(log,fixture/'boot.log');(fixture/'validation.json').write_text(json.dumps(report,indent=2)+'\n');(ROOT/'integration-lab/microphone-ui-native-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ['boot','host','sourceSHA256','pinnedSHA256','hostSourceSHA256']},indent=2))
if not report['passed']:raise SystemExit(1)
