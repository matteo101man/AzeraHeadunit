"""Update only navigation app/data on the verified existing Azera repair USB.
Preserve all replaced files locally; fsync and read back every staged file.
"""
from pathlib import Path
from datetime import datetime,timezone
import hashlib,json,os,shutil,subprocess
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[2];SRC=HERE.parent
USB=Path('E:/');SETUP=USB/'GMarketSetup';MAPS=USB/'Maps'
def sha(p):
 h=hashlib.sha256()
 with Path(p).open('rb') as f:
  for b in iter(lambda:f.read(1024*1024),b''):h.update(b)
 return h.hexdigest()
def identity():
 r=subprocess.run(['powershell','-NoProfile','-Command','Get-Partition -DriveLetter E | Get-Disk | Select-Object SerialNumber,BusType,IsBoot,IsSystem,Size | ConvertTo-Json -Compress'],check=True,capture_output=True,text=True);d=json.loads(r.stdout)
 assert d['BusType']=='USB' and not d['IsBoot'] and not d['IsSystem'] and d['SerialNumber'].strip()=='0169321297915182619',d
 return d
disk=identity();assert SETUP.is_dir() and MAPS.is_dir()
build=json.loads((ROOT/'usb-sky-menu/GMarket-replacement-v1-candidate/build-validation.json').read_text());app=ROOT/'usb-sky-menu/GMarket-replacement-v1-candidate/GMarket.exe'
assert build['originalROMImportsVerified'] and sha(app)==build['sha256']
for name,digest in build['sourceFilesSHA256'].items():assert sha(SRC/name)==digest,('App build out of date',name)
for p in [SRC/'build/nav-map/toggle-tests/validation.json',SRC/'build/nav-map/favorites-tests/validation.json',SRC/'build/nav-map/route-visual/hybrid/validation.json',SRC/'nav-map-ui-validation.json']:assert json.loads(p.read_text())['passed'],p
old=(SETUP/'manifest.txt').read_text('ascii');entries=[]
for line in old.splitlines():
 if not line or line.startswith('version='):continue
 name,size,digest=line.split();assert Path(name).name==name and '..' not in name
 f=SETUP/name;assert f.stat().st_size==int(size) and sha(f)==digest,('Existing USB manifest mismatch',name)
 entries.append((name,int(size),digest))
assert any(n=='GMarket.exe' for n,s,d in entries) and len(entries)<24
stamp=datetime.now(timezone.utc).strftime('%Y%m%dT%H%M%SZ');backup=ROOT/'analysis/usb-navigation-backups'/stamp;backup.mkdir(parents=True)
local=SRC/'build/usb-navigation';local.mkdir(parents=True,exist_ok=True)
new=['version=2.0.23']+[f'{n} {app.stat().st_size} {sha(app)}' if n=='GMarket.exe' else f'{n} {s} {d}' for n,s,d in entries]
manifest=local/'manifest.txt';manifest.write_bytes(('\r\n'.join(new)+'\r\n').encode('ascii'))
notes=local/'NAVIGATION-TEST.txt';notes.write_text('G Market navigation test - 2.0.23\n\nOn the CE desktop run \\DiskB\\GMarketSetup\\GMarketSetup.exe.\nChoose Repair G Market, confirm, then restart the head unit.\nKeep this USB inserted: the offline map, route, place names and imagery are in Maps.\n\nNavigation is the sixth bottom tab. Wait for an actual GPS fix outdoors.\nFavorites contains Candlewood Suites, DFAC 13 and Fisher Hall.\nSatellite (lower right) toggles offline imagery in BOTH 2D and 3D.\nBlue means imagery is enabled. Tap again to return to the vector map.\nImagery covers these three favorites and surrounding central Fort Gordon;\noutside this cache the vector map remains. It is historical aerial photography,\nnot a live satellite feed. No phone or internet is needed for navigation.\nThe layer defaults to vector after restarting the app.\n\nFisher Hall routes to connected Rice Road about 164 metres from the facility.\nThe pin stays on Fisher Hall; missing driveway data has not been invented.\nOn-device GPS and frame rate must be verified in your real test.\n\nThe existing installer, launcher, drivers, music and phone components are retained.\nUpdated app and maps were read back from USB and SHA-256 verified.\nPrior replaced files were saved locally under D:/AzeraHeadunit/analysis/usb-navigation-backups.\n',encoding='ascii')
files=[(app,SETUP/'GMarket.exe'),(manifest,SETUP/'manifest.txt'),(notes,USB/'NAVIGATION-TEST.txt')]
for name in ['GA.azmap','GA.azroute']:files.append((Path('D:/AzeraMapBuild/out/fort-gordon')/name,MAPS/name))
for name in ['places.azpoi','fort-gordon-aerial.azr']:files.append((Path('D:/AzeraMapBuild/out/surfaces')/name,MAPS/name))
records=[]
for source,target in files:
 assert USB.resolve() in target.resolve().parents and target.parent.is_dir()
 rel=target.relative_to(USB);oldhash=None
 if target.exists():
  saved=backup/rel;saved.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(target,saved);oldhash=sha(target);assert sha(saved)==oldhash
 stage=target.with_name(target.name+'.navstage');assert not stage.exists(),stage
 with source.open('rb') as fi,stage.open('xb') as fo:shutil.copyfileobj(fi,fo,1024*1024);fo.flush();os.fsync(fo.fileno())
 digest=sha(source);assert sha(stage)==digest;assert identity()==disk;os.replace(stage,target);assert sha(target)==digest
 records.append(dict(file=str(rel),bytes=target.stat().st_size,sha256=digest,priorSHA256=oldhash))
for name,size,digest in entries:
 if name=='GMarket.exe':continue
 assert (SETUP/name).stat().st_size==size and sha(SETUP/name)==digest
for row in records:assert sha(USB/row['file'])==row['sha256']
assert identity()==disk
report=dict(passed=True,usbDrive='E:',disk=disk,version='2.0.23',backup=str(backup),files=records,readbackSHA256Verified=True,existingInstallerAndCompanionsUnchanged=True,physicalCarTested=False)
(backup/'staging-validation.json').write_text(json.dumps(report,indent=2));(local/'staging-validation.json').write_text(json.dumps(report,indent=2))
print(json.dumps({k:v for k,v in report.items() if k!='disk'},indent=2))
