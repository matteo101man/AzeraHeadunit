"""Stage the sealed recorder on the known USB, retaining its previous folder."""
from pathlib import Path
import datetime,hashlib,json,os,subprocess,zipfile
HERE=Path(__file__).resolve().parent;USB=Path('E:/');target=USB/'AzeraCarCapture'
def identity():
 r=subprocess.run(['powershell','-NoProfile','-Command',"Get-Partition -DriveLetter E | Get-Disk | Select-Object SerialNumber,Size,BusType,IsBoot,IsSystem | ConvertTo-Json -Compress"],check=True,capture_output=True,text=True)
 d=json.loads(r.stdout);assert d['BusType']=='USB' and not d['IsBoot'] and not d['IsSystem'] and d['SerialNumber'].strip()=='0169321297915182619';return d
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
disk=identity();v=json.loads((HERE/'package-validation.json').read_text());archive=HERE/'AzeraCarCapture-USB.zip'
assert v['passed'] and v['archiveSHA256']==sha(archive)
stamp=datetime.datetime.now().strftime('%Y%m%d-%H%M%S-%f');stage=USB/('AzeraCarCapture-stage-'+stamp);backup=USB/('AzeraCarCapture-before-'+stamp)
assert all(p.resolve().parent==USB.resolve() for p in (stage,backup,target))
stage.mkdir();records=[]
with zipfile.ZipFile(archive) as z:
 assert z.testzip() is None
 for member in z.infolist():
  rel=Path(member.filename);assert not rel.is_absolute() and '..' not in rel.parts and rel.parts[0]=='AzeraCarCapture'
  if member.is_dir():continue
  name=Path(*rel.parts[1:]);data=z.read(member);assert data==(HERE/'AzeraCarCapture'/name).read_bytes()
  dest=stage/name;dest.parent.mkdir(parents=True,exist_ok=True)
  with dest.open('xb') as f:f.write(data);f.flush();os.fsync(f.fileno())
  assert dest.read_bytes()==data;records.append(dict(file=name.as_posix(),sha256=hashlib.sha256(data).hexdigest(),bytes=len(data)))
assert identity()==disk
if target.exists():target.rename(backup)
stage.rename(target)
for r in records:assert sha(target/r['file'])==r['sha256']
report=dict(passed=True,disk=disk,files=records,previousFolder=str(backup),savedCapturesTouched=False)
text=json.dumps(report,indent=2)+'\n';(HERE/'usb-copy-validation.json').write_text(text);(target/'usb-copy-validation.json').write_text(text)
assert (target/'usb-copy-validation.json').read_text()==text
print('Verified',len(records),'recorder files on E:, previous folder retained; saved captures unchanged.')
