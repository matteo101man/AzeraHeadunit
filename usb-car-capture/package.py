"""Seal media-safe recorder builds and matching offline evidence."""
from pathlib import Path
import hashlib,json,zipfile,shutil
HERE=Path(__file__).resolve().parent;OUT=HERE/'AzeraCarCapture'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
snap=json.loads((HERE/'snapshot-validation.json').read_text())
assert snap['passed'] and snap['internal_sha256']==sha(OUT/'InternalRecorder/AzeraCarCapture.exe')
assert snap['usb_test_sha256']==sha(HERE/'source/build/test/AzeraCarCaptureTest.exe')
reports=[]
for p in (HERE/'runs').glob('capture-bt-*/native-validation.json'):
 d=json.loads(p.read_text())
 if d['passed'] and d['testExeSha256']==snap['usb_test_sha256']:reports.append(p)
assert reports,'No passing native Bluetooth logging report for the current test build'
native=max(reports,key=lambda p:p.stat().st_mtime)
for build,exe in ((HERE/'build-validation.json',OUT/'AzeraCarCapture.exe'),(OUT/'InternalRecorder/build-validation.json',OUT/'InternalRecorder/AzeraCarCapture.exe')):
 d=json.loads(build.read_text());assert d['sha256']==sha(exe)
shutil.copyfile(HERE/'source/README-v2.txt',OUT/'README.txt')
shutil.copyfile(HERE/'source/README-v2.txt',OUT/'InternalRecorder/README.txt')
shutil.copyfile(HERE/'snapshot-validation.json',OUT/'snapshot-validation.json')
shutil.copyfile(native,OUT/'native-validation.json')
names=['AzeraCarCapture.exe','README.txt','InternalRecorder/AzeraCarCapture.exe','InternalRecorder/README.txt','InternalRecorder/build-validation.json','snapshot-validation.json','native-validation.json']
manifest=dict(tool='AzeraCarCapture',version=2,revision='focused-20261013',steps=9,snapshotSuffix='.azcap',usbFreeRecorder=True,files={name:dict(bytes=(OUT/name).stat().st_size,sha256=sha(OUT/name)) for name in names},physicalCarTested=False,nativeScope='USB-path test build: original CE basic debug/Bluetooth toggles and guided UI; internal no-USB/storage behavior tested with compiled ARM CE fixtures')
(OUT/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
archive=HERE/'AzeraCarCapture-USB.zip'
with zipfile.ZipFile(archive,'w',zipfile.ZIP_DEFLATED) as z:
 for name in names+['manifest.json']:z.write(OUT/name,'AzeraCarCapture/'+name)
with zipfile.ZipFile(archive) as z:
 assert z.testzip() is None
 for name in names+['manifest.json']:assert z.read('AzeraCarCapture/'+name)==(OUT/name).read_bytes()
report=dict(passed=True,archiveSHA256=sha(archive),nativeReport=str(native),files=len(names)+1,zipReadbackVerified=True)
(HERE/'package-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
