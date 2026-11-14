"""Seal this release and write/read-verify its files on the identified USB only."""
from pathlib import Path
import json,hashlib,os,zipfile,subprocess
ROOT=Path(__file__).resolve().parents[2]
OUT=ROOT/'usb-sky-menu/AzeraSafeMenu-v1'
def sha(data):return hashlib.sha256(data).hexdigest()
manifest={'package':'AzeraSafeMenu-v1','revision':'bluetooth-responsive-status-20261007','date':'2026-10-07','files':[]}
for p in sorted(OUT.iterdir()):
    if p.is_file() and p.name!='FILES-SHA256.json':
        data=p.read_bytes();manifest['files'].append({'file':p.name,'bytes':len(data),'sha256':sha(data)})
(OUT/'FILES-SHA256.json').write_text(json.dumps(manifest,indent=2)+'\n',encoding='utf-8')
# Fresh identity check immediately before writes. No partitions/formats/deletes.
command="Get-Partition -DriveLetter E | Get-Disk | Select-Object SerialNumber,Size,BusType,IsBoot,IsSystem | ConvertTo-Json -Compress"
disk=json.loads(subprocess.check_output(['powershell','-NoProfile','-Command',command],text=True))
assert str(disk['SerialNumber']).strip()=='0169321297915182619'
assert disk['Size']==31457280000 and disk['BusType'] in (7,'USB') and not disk['IsBoot'] and not disk['IsSystem'],disk
dest=Path('E:/AzeraSafeMenu-v1');dest.mkdir(exist_ok=True)
rows=[]
for p in sorted(OUT.iterdir()):
    if not p.is_file():continue
    data=p.read_bytes();pending=dest/(p.name+'.update-pending')
    assert not pending.exists(),str(pending)
    with pending.open('xb') as f:f.write(data);f.flush();os.fsync(f.fileno())
    assert pending.read_bytes()==data
    os.replace(pending,dest/p.name)
    assert (dest/p.name).read_bytes()==data
    rows.append({'file':p.name,'bytes':len(data),'sha256':sha(data),'usbReadbackVerified':True})
archive=ROOT/'usb-sky-menu/AzeraSafeMenu-v1-USB.zip'
with zipfile.ZipFile(archive,'w',zipfile.ZIP_DEFLATED) as z:
    for p in sorted(OUT.iterdir()):
        if p.is_file():z.write(p,'AzeraSafeMenu-v1/'+p.name)
with zipfile.ZipFile(archive) as z:
    for row in rows:assert sha(z.read('AzeraSafeMenu-v1/'+row['file']))==row['sha256']
report={'passed':True,'package':manifest,'usbIdentity':disk,'usbDirectory':str(dest),'usbFiles':rows,'zip':str(archive),'zipVerified':True,'carInstalled':False}
(ROOT/'usb-sky-menu/safe-package-validation.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
print(json.dumps({'passed':True,'usbFiles':len(rows),'zipVerified':True,'revision':manifest['revision']}))
