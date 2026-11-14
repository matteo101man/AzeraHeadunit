from pathlib import Path
import json,hashlib,shutil,zipfile
ROOT=Path(__file__).resolve().parents[2];BASE=ROOT/'usb-sky-menu';OUT=BASE/'AzeraSkyMenu-v10';REM=BASE/'PreviousVersionRemoval-v10';REM.mkdir(exist_ok=True)
for f in (BASE/'PreviousVersionRemoval-v7').glob('*.exe'):shutil.copyfile(f,REM/f.name)
shutil.copyfile(BASE/'AzeraSkyMenu-v7.1/AzeraMenuInstall.exe',REM/'RemovePrevious-v7.exe')
shutil.copyfile(BASE/'AzeraSkyMenu-v8/AzeraMenuInstall.exe',REM/'RemovePrevious-v8.exe')
shutil.copyfile(BASE/'AzeraSkyMenu-v9/AzeraMenuInstall.exe',REM/'RemovePrevious-v9.exe')
(REM/'README.txt').write_text('Use the exact old-version remover from the CE desktop while the plugin is unloaded. Choose NO then YES. The v7 remover also covers v7.1 because the plugin bytes are identical. Then run AzeraSkyMenu-v10/AzeraMenuInstall.exe and choose YES. Keep prior packages. Do not use the Hyundai updater.\n')
rows=[dict(file=f.name,sha256=hashlib.sha256(f.read_bytes()).hexdigest()) for f in sorted(REM.glob('*.exe'))]
(REM/'original-installer-hashes.json').write_text(json.dumps(rows,indent=2)+'\n')
assert {'MatMessage.dll','AzeraSkyMenu.exe','AzeraMenuInstall.exe','AzeraWifiCheck.exe','README.txt'} <= {f.name for f in OUT.iterdir()}
archive=BASE/'AzeraSkyMenu-v10-USB.zip'
with zipfile.ZipFile(archive,'w',zipfile.ZIP_DEFLATED) as z:
 for directory in (OUT,REM):
  for f in sorted(directory.iterdir()):
   if f.is_file():z.write(f,f.relative_to(BASE).as_posix())
with zipfile.ZipFile(archive) as z:
 assert z.testzip() is None
 for f in OUT.iterdir():
  if f.is_file():assert z.read(f.relative_to(BASE).as_posix())==f.read_bytes()
report={'package':str(archive),'sha256':hashlib.sha256(archive.read_bytes()).hexdigest(),'bytes':archive.stat().st_size,'previousRemovalTools':rows}
(BASE/'v10-package-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
