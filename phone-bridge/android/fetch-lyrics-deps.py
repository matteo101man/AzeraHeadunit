"""Fetch only the pinned phone PCM recognizer artifacts; all caches stay on D:."""
from pathlib import Path,PurePosixPath
import hashlib,json,urllib.request,zipfile
OUT=Path('D:/AzeraEmulators/lyrics-phone-deps');OUT.mkdir(parents=True,exist_ok=True)
items=[('vosk-android-0.3.75.aar','https://repo.maven.apache.org/maven2/com/alphacephei/vosk-android/0.3.75/vosk-android-0.3.75.aar','sha256','ab2f8b91ac8051561aa325546b35fed9a68b36b8121bac5c6fb927525c4adfad'),('jna-5.18.1.aar','https://repo.maven.apache.org/maven2/net/java/dev/jna/jna/5.18.1/jna-5.18.1.aar','sha256','7f053e3ec99e14dd71259c82c1c8a02738d64a13c31226b2acc170f3060951e0'),('vosk-model-small-en-us-0.15.zip','https://alphacephei.com/vosk/models/vosk-model-small-en-us-0.15.zip','sha256','30f26242c4eb449f948e42cb302dd7a686cb29a3423a8367f99ff41780942498')]
old=json.loads((OUT/'manifest.json').read_text()) if (OUT/'manifest.json').is_file() else {}
artifacts={};jars=[];libraries={}
for name,url,algorithm,expected in items:
 dest=OUT/name
 if not dest.exists():
  tmp=dest.with_suffix(dest.suffix+'.part')
  with urllib.request.urlopen(url,timeout=30) as response,tmp.open('xb') as target:
   total=0
   while chunk:=response.read(256*1024):
    total+=len(chunk)
    if total>160*1024*1024:raise ValueError('Dependency exceeds download bound')
    target.write(chunk)
  tmp.rename(dest)
 data=dest.read_bytes();digest=hashlib.sha256(data).hexdigest()
 if expected:assert hashlib.new(algorithm,data).hexdigest()==expected,name+' upstream digest mismatch'
 previous=old.get('artifacts',{}).get(name,{}).get('sha256')
 if previous:assert previous==digest,name+' changed from local lock'
 artifacts[name]=dict(url=url,sha256=digest,bytes=len(data),pinnedChecksumAlgorithm=algorithm)
 if name.endswith('.aar'):
  folder=OUT/name[:-4];folder.mkdir(exist_ok=True)
  with zipfile.ZipFile(dest) as archive:
   for entry in archive.infolist():
    if entry.filename!='classes.jar' and not(entry.filename.startswith('jni/') and entry.filename.endswith('.so')):continue
    parts=PurePosixPath(entry.filename).parts;assert not any(p in ('..','') for p in parts) and not PurePosixPath(entry.filename).is_absolute()
    assert entry.file_size<160*1024*1024
    target=folder.joinpath(*parts);target.parent.mkdir(parents=True,exist_ok=True);target.write_bytes(archive.read(entry))
    if entry.filename=='classes.jar':jars.append(str(target))
    else:libraries['lib/'+entry.filename[4:]]=str(target)
 print(json.dumps(dict(name=name,sha256=digest,bytes=len(data))),flush=True)
report=dict(artifacts=artifacts,jars=jars,libraries=libraries,modelZip=str(OUT/'vosk-model-small-en-us-0.15.zip'),offlinePCMOnly=True,extractedSHA256={p:hashlib.sha256(Path(p).read_bytes()).hexdigest() for p in jars+list(libraries.values())})
(OUT/'manifest.json').write_text(json.dumps(report,indent=2)+'\n')
