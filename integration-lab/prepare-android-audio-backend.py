"""Keep an older official emulator beside the SDK for audio-injection regression.
Never replaces the installed SDK or existing AVD/userdata.
"""
from pathlib import Path
import hashlib,json,subprocess,urllib.request,zipfile
ROOT=Path('D:/AzeraEmulators');URL='https://dl.google.com/android/repository/emulator-windows_x64-15261927.zip'
archive=ROOT/'downloads/emulator-windows_x64-15261927.zip';size=418625872
target=ROOT/'audio-backend-15261927';target.mkdir(exist_ok=True);archive.parent.mkdir(exist_ok=True)
if not archive.exists():
 partial=archive.with_suffix('.partial')
 if partial.exists():raise RuntimeError('A partial download exists; inspect/resume it instead of starting another')
 with urllib.request.urlopen(URL,timeout=40) as source,partial.open('wb') as output:
  total=0
  while True:
   block=source.read(1024*1024)
   if not block:break
   output.write(block);total+=len(block)
   if total%(64*1024*1024)==0:print('Downloaded',total,'of',size,flush=True)
 assert partial.stat().st_size==size;partial.rename(archive)
assert archive.stat().st_size==size
if not (target/'emulator/emulator.exe').is_file():
 with zipfile.ZipFile(archive) as package:
  for entry in package.infolist():assert (target/entry.filename).resolve().is_relative_to(target.resolve()),entry.filename
  package.extractall(target)
exe=target/'emulator/emulator.exe';version=subprocess.run([str(exe),'-version'],capture_output=True,text=True,check=True).stdout
report=dict(officialURL=URL,archive=str(archive),bytes=size,archiveSHA256=hashlib.sha256(archive.read_bytes()).hexdigest(),
 executable=str(exe),executableSHA256=hashlib.sha256(exe.read_bytes()).hexdigest(),version=version,installedSDKOverwritten=False)
(target/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
