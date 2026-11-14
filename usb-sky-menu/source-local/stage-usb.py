"""Stage the sealed installer onto the known AZERA USB, preserving its old copy."""
from pathlib import Path
import datetime
import hashlib
import json
import os
import shutil
import subprocess
import zipfile
import time

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / 'GMarket-v2-candidate'
ARCHIVE = ROOT / 'GMarket-v2-candidate.zip'
USB = Path('E:/')

def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def identity():
    result = subprocess.run(['powershell', '-NoProfile', '-Command',
        "Get-Partition -DriveLetter E | Get-Disk | Select-Object SerialNumber,Size,BusType,IsBoot,IsSystem | ConvertTo-Json -Compress"],
        check=True, capture_output=True, text=True)
    disk = json.loads(result.stdout)
    assert disk['BusType'] == 'USB' and not disk['IsBoot'] and not disk['IsSystem']
    assert disk['SerialNumber'].strip() == '0169321297915182619'
    return disk

disk = identity()
validation = json.loads((OUT / 'package-validation.json').read_text())
assert validation['passed'] and validation['zipReadbackVerified']
assert sha(ARCHIVE) == validation['archiveSHA256']
assert sha(OUT / 'GMarketManage.exe') == validation['managerSHA256']
assert sha(OUT / 'AzeraScene.dll') == validation['sceneSHA256']
manifest = json.loads((OUT / 'FILES-SHA256.json').read_text())
for row in manifest['files']:
    assert sha(OUT / row['name']) == row['sha256']

stamp = datetime.datetime.now().strftime('%Y%m%d-%H%M%S')
stage = USB / ('GMarket-stage-' + stamp)
target = USB / OUT.name
backup = USB / (OUT.name + '-before-' + stamp)
assert target.resolve().parent == USB.resolve()
assert stage.resolve().parent == USB.resolve()
assert backup.resolve().parent == USB.resolve()
stage.mkdir()
records = []
with zipfile.ZipFile(ARCHIVE) as archive:
    assert archive.testzip() is None
    for member in archive.infolist():
        rel = Path(member.filename)
        assert not rel.is_absolute() and '..' not in rel.parts and rel.parts[0] == OUT.name
        if member.is_dir():
            continue
        name = Path(*rel.parts[1:])
        data = archive.read(member)
        assert data == (OUT / name).read_bytes()
        dest = stage / name
        dest.parent.mkdir(parents=True, exist_ok=True)
        with dest.open('xb') as stream:
            stream.write(data)
            stream.flush()
            os.fsync(stream.fileno())
        digest = hashlib.sha256(data).hexdigest()
        assert sha(dest) == digest
        records.append({'file': name.as_posix(), 'bytes': len(data), 'sha256': digest})
assert identity() == disk
if target.exists():
    target.rename(backup)
stage.rename(target)
for row in records:
    assert sha(target / row['file']) == row['sha256']
archive_target = USB / ARCHIVE.name
archive_stage = USB / ('GMarket-archive-stage-' + stamp + '.zip')
with ARCHIVE.open('rb') as source, archive_stage.open('xb') as dest:
    shutil.copyfileobj(source, dest)
    dest.flush()
    os.fsync(dest.fileno())
assert sha(archive_stage) == validation['archiveSHA256']
if archive_target.exists():
    archive_target.rename(USB / ('GMarket-v2-candidate-before-' + stamp + '.zip'))
for attempt in range(10):
    try:
        archive_stage.rename(archive_target)
        break
    except PermissionError:
        if attempt == 9:
            raise
        time.sleep(1)
assert sha(archive_target) == validation['archiveSHA256']
report = {'passed': True, 'usbDirectory': str(target), 'usbIdentity': disk,
          'files': records, 'allFilesReadbackVerified': True,
          'archiveSHA256': sha(archive_target), 'managerSHA256': validation['managerSHA256'],
          'sceneSHA256': validation['sceneSHA256'], 'previousPackagePreservedAt': str(backup),
          'carInstalled': False, 'stagedAt': datetime.datetime.now().astimezone().isoformat()}
report_text = json.dumps(report, indent=2) + '\n'
(OUT / 'usb-copy-validation.json').write_text(report_text)
with (target / 'usb-copy-validation.json').open('w') as stream:
    stream.write(report_text)
    stream.flush()
    os.fsync(stream.fileno())
assert (target / 'usb-copy-validation.json').read_text() == report_text
validation['usbStaged'] = True
validation['usbDirectory'] = str(target)
validation['usbCopyReport'] = str(OUT / 'usb-copy-validation.json')
(OUT / 'package-validation.json').write_text(json.dumps(validation, indent=2) + '\n')
print(json.dumps({k: v for k, v in report.items() if k != 'files'}, indent=2))
print('Verified', len(records), 'package files and the archive.')
