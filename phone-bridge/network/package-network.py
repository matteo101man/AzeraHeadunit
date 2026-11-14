"""Create a hash-checked local lab bundle; never install, upload or flash."""
from pathlib import Path
import hashlib,json,shutil,subprocess,sys,time,zipfile
ROOT=Path(__file__).resolve().parents[2];HERE=Path(__file__).resolve().parent
for script in ['verify-file-transfer-checkpoint.py']:
 subprocess.run([sys.executable,str(ROOT/'integration-lab'/script)],check=True,stdout=subprocess.DEVNULL)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
phone=ROOT/'phone-bridge';iphone=json.loads((phone/'iphone/build-validation.json').read_text())
files={
 'README.md':HERE/'PACKAGE-README.md',
 'headunit/GMarket.exe':ROOT/'usb-sky-menu/GMarket-replacement-v1-candidate/GMarket.exe',
 'headunit/AzeraBridgeNet.dll':HERE/'dist/usb-client/AzeraBridgeNet.dll',
 'headunit/AzeraNetwork.dll':HERE/'dist/service/AzeraNetwork.dll',
 'headunit/AzeraNetStream.dll':HERE/'dist/AzeraNetStream.dll',
 'headunit/AzeraNetworkSetup.dll':HERE/'dist/setup/AzeraNetworkSetup.dll',
 'headunit/AzeraNetworkSetup.exe':HERE/'dist/setup/AzeraNetworkSetup.exe',
 'phones/AzeraBridgeLab.apk':phone/'android/dist/AzeraBridgeLab.apk',
 'phones/AzeraBridgeLab.ipa':Path(iphone['ipa']),
 'docs/network-status.md':ROOT/'integration-lab/STATUS-network.md',
 'docs/sdk-napt-packets.md':HERE/'SDK-NAPT-PACKETS.md',
 'docs/radio-controls.md':ROOT/'usb-sky-menu/source-replacement/RADIO-NOTES.md',
 'docs/sound-controls.md':ROOT/'usb-sky-menu/source-replacement/SOUND-NOTES.md',
 'docs/storage-and-icons.md':ROOT/'usb-sky-menu/source-replacement/STORAGE-AERO-NOTES.md',
 'artwork/prompts.json':ROOT/'usb-sky-menu/source-replacement/assets/aero-v2/generation.json',
}
for name in ['home','radio','phone','settings','car','microphone','storage']:files['artwork/'+name+'.png']=ROOT/'usb-sky-menu/source-replacement/assets/aero-v2'/(name+'.png')
for name in ['firmware.bin','bootloader.bin','partitions.bin']:files['firmware/'+name]=HERE/'dist/esp32-network'/name
run=HERE/'dist/packages'/str(time.time_ns());run.mkdir(parents=True);stage=run/'AzeraHeadunit-network-lab';stage.mkdir()
manifest=dict(format=1,experimental=True,physicalCarTested=False,physicalWiFiTested=False,fullFactoryReplacementComplete=False,autorun=False,flashed=False,
 producerSHA256=sha(Path(__file__)),proofSHA256={name:sha(ROOT/'integration-lab'/name) for name in ['checkpoint-validation.json','network-setup-checkpoint.json','network-checkpoint-validation.json','esp32-network-checkpoint-validation.json','radio-controls-checkpoint.json','sound-controls-checkpoint.json','storage-aero-checkpoint.json']},files={})
for name,source in files.items():
 digest=sha(source);destination=stage/name;destination.parent.mkdir(parents=True,exist_ok=True);shutil.copyfile(source,destination);assert sha(destination)==digest
 manifest['files'][name]=dict(bytes=source.stat().st_size,sha256=digest)
(stage/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
archive=run/'AzeraHeadunit-network-lab.zip'
with zipfile.ZipFile(archive,'w',zipfile.ZIP_DEFLATED) as z:
 for path in sorted(stage.rglob('*')):
  if path.is_file():z.write(path,'AzeraHeadunit-network-lab/'+path.relative_to(stage).as_posix())
with zipfile.ZipFile(archive) as z:
 assert len(z.namelist())==len(files)+1
 for name,record in manifest['files'].items():
  data=z.read('AzeraHeadunit-network-lab/'+name);assert len(data)==record['bytes'] and hashlib.sha256(data).hexdigest()==record['sha256']
report=dict(packaged=True,archive=str(archive),archiveSHA256=sha(archive),bytes=archive.stat().st_size,manifest=str(stage/'manifest.json'),manifestSHA256=sha(stage/'manifest.json'),producerSHA256=sha(Path(__file__)),readmeSHA256=sha(HERE/'PACKAGE-README.md'),files=manifest['files'],physicalCarTested=False,flashed=False,autorun=False,fullFactoryReplacementComplete=False)
(run/'validation.json').write_text(json.dumps(report,indent=2)+'\n');(HERE/'dist/network-package-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='files'},indent=2))
