"""Package exact tested manual-start bytes; no registry/boot/device activation."""
from pathlib import Path
import hashlib,json,shutil,subprocess,sys,time,zipfile
HERE=Path(__file__).resolve().parent;ROOT=HERE.parent;sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
subprocess.run([sys.executable,str(HERE/'verify-service-host.py')],check=True,stdout=subprocess.DEVNULL)
build_path=HERE/'build/service-host/build.json';build=json.loads(build_path.read_text());checkpoint_path=HERE/'build/host-native-tests/checkpoint.json';checkpoint=json.loads(checkpoint_path.read_text());assert checkpoint['passed']
app=ROOT/'usb-sky-menu/GMarket-replacement-v1-candidate';app_meta=json.loads((app/'build-validation.json').read_text());assert app_meta['originalROMImportsVerified'] and not app_meta['takeoverEnabled'] and sha(app/'GMarket.exe')==app_meta['sha256']
for n,h in app_meta['sourceFilesSHA256'].items():assert sha(ROOT/'usb-sky-menu/source-replacement'/n)==h,n
out=HERE/'build/service-host-package';out.mkdir(parents=True,exist_ok=True);stage=out/('stage-'+str(time.time_ns()));stage.mkdir()
for item in build['executables']:shutil.copyfile(HERE/'build/service-host'/item['file'],stage/item['file'])
shutil.copyfile(app/'GMarket.exe',stage/'GMarket.exe')
for src,name in [(HERE/'STARTUP.md','STARTUP.md'),(HERE/'LICENSE','LICENSE'),(HERE/'NOTICE','NOTICE'),(HERE/'third_party/monocypher/LICENCE.md','MONOCYPHER-LICENCE.md')]:shutil.copyfile(src,stage/name)
source_pins=dict(build['sourceSHA256']);source_pins.update({str(Path('usb-sky-menu/source-replacement')/n):h for n,h in app_meta['sourceFilesSHA256'].items()})
source_pins[str(Path(__file__).relative_to(ROOT))]=sha(Path(__file__));source_pins[str((HERE/'STARTUP.md').relative_to(ROOT))]=sha(HERE/'STARTUP.md')
manifest=dict(kind='manual-start development bundle',hostCheckpointSHA256=sha(checkpoint_path),hostBuildSHA256=sha(build_path),appSHA256=app_meta['sha256'],sourceSHA256=source_pins,files={p.name:sha(p) for p in sorted(stage.iterdir())},defaultEnabled=False,bootInstallationEnabled=False,USBRegistrationEnabled=False,actualCarPlayProjectionTested=False,physicalPhoneTested=False)
(stage/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n');archive=out/'AzeraHeadunit-startup-dev.zip';temporary=out/'bundle.tmp.zip'
with zipfile.ZipFile(temporary,'w',zipfile.ZIP_DEFLATED) as z:
 for p in sorted(stage.iterdir()):z.write(p,p.name)
temporary.replace(archive)
with zipfile.ZipFile(archive) as z:
 assert z.testzip() is None
 for name,h in manifest['files'].items():assert hashlib.sha256(z.read(name)).hexdigest()==h,name
report=dict(passed=True,file=str(archive),bytes=archive.stat().st_size,sha256=sha(archive),manifestSHA256=sha(stage/'manifest.json'),producerSHA256=sha(Path(__file__)),hostCheckpointSHA256=sha(checkpoint_path),manualStartupOnly=True,defaultEnabled=False,bootInstallationEnabled=False,USBRegistrationEnabled=False,credentialsIncluded=False)
(out/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
