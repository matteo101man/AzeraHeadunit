"""Versioned v7 package with exact-byte previous-version removal tools."""
from pathlib import Path
import json,hashlib,shutil,zipfile
ROOT=Path(__file__).resolve().parents[2];BASE=ROOT/'usb-sky-menu';OUT=BASE/'AzeraSkyMenu-v7'
REM=BASE/'PreviousVersionRemoval-v7';REM.mkdir(exist_ok=True)
for file in (BASE/'PreviousVersionRemoval-v6').glob('*.exe'):shutil.copyfile(file,REM/file.name)
shutil.copyfile(BASE/'AzeraSkyMenu-v6/AzeraMenuInstall.exe',REM/'RemovePrevious-v6.exe')

rows=[dict(file=f.name,sha256=hashlib.sha256(f.read_bytes()).hexdigest()) for f in sorted(REM.glob('*.exe'))]
(REM/'original-installer-hashes.json').write_text(json.dumps(rows,indent=2)+'\n')
(REM/'README.txt').write_text('''EXACT PREVIOUS VERSION REMOVAL TOOLS
On the CE desktop use the removal tool matching your installed version.
Choose NO, then YES to remove the exact old plugin. If the bytes differ, it
refuses to remove anything; try the next version tool. Do not choose install
YES in these old tools. The v3 tool is an exact copy of the previous package's
AzeraMenuInstall.exe. Existing v1/v2 tools are preserved byte for byte. RemovePrevious-v4-radio.exe
removes the exact earlier radio-only v4 candidate; it is also an original copy.
RemovePrevious-v4.exe removes the final radio + Bluetooth v4 plugin.
RemovePrevious-v5.exe removes the Wi-Fi diagnostic v5 plugin.
RemovePrevious-v6.exe removes the button-sound v6 plugin.

After removal, run AzeraSkyMenu-v7/AzeraMenuInstall.exe and choose YES.
To remove v7 later, use the v7 installer and choose NO, then YES.
''')
required={'MatMessage.dll','AzeraSkyMenu.exe','AzeraMenuInstall.exe','AzeraWifiCheck.exe','README.txt'}
assert required <= {p.name for p in OUT.iterdir()}
archive=BASE/'AzeraSkyMenu-v7-USB.zip'
with zipfile.ZipFile(archive,'w',zipfile.ZIP_DEFLATED) as z:
 for folder in (OUT,REM):
  for f in sorted(folder.rglob('*')):
   if f.is_file():z.write(f,f.relative_to(BASE).as_posix())
with zipfile.ZipFile(archive) as z:
 assert z.testzip() is None
 for f in OUT.glob('*.exe'):assert z.read(f.relative_to(BASE).as_posix())==f.read_bytes()
 assert z.read('AzeraSkyMenu-v7/MatMessage.dll')==(OUT/'MatMessage.dll').read_bytes()
report=dict(package=str(archive),sha256=hashlib.sha256(archive.read_bytes()).hexdigest(),bytes=archive.stat().st_size,previousRemovalTools=rows)
(BASE/'v7-package-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
