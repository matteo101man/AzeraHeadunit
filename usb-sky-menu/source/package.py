"""Package the current native app and preserve exact previous-version removal tools."""
from pathlib import Path
import hashlib, json, zipfile

ROOT=Path(__file__).resolve().parents[2]
OUT=ROOT/'usb-sky-menu'
REMOVAL=OUT/'PreviousVersionRemoval'
REMOVAL.mkdir(exist_ok=True)
rows=[]
for version in ('v1','v2'):
    archive=ROOT/f'usb-menu-app/AzeraMenuApp-{version}-USB.zip'
    target=REMOVAL/f'RemovePrevious-{version}.exe'
    if archive.exists():
        with zipfile.ZipFile(archive) as z:
            names=[n for n in z.namelist() if n.replace('\\','/').endswith('/AzeraMenuInstall.exe')]
            assert len(names)==1, names
            target.write_bytes(z.read(names[0]))
    assert target.exists(), f'Missing exact original {version} removal tool'
    rows.append({'version':version,'file':target.name,'sha256':hashlib.sha256(target.read_bytes()).hexdigest()})
(REMOVAL/'README.txt').write_text('''REMOVE THE PREVIOUS HOMEBREW VERSION FIRST

These are the original installers retained only to remove the earlier plugin.
On your existing CE desktop, run RemovePrevious-v1.exe and choose NO, then YES
to confirm removal. If it says the installed file differs, nothing is deleted:
try RemovePrevious-v2.exe with NO, then YES instead. Do not choose install YES
in either of these old installers.

After removal, run AzeraSkyMenu/AzeraMenuInstall.exe and choose YES to install
the current app. To remove the current app later, use that CURRENT installer
and choose NO, then YES to confirm. Use the CE desktop so the DLL is not loaded.
Keep this package for later removal. No firmware flashing or map edits.
''',encoding='utf-8')
(REMOVAL/'original-installer-hashes.json').write_text(json.dumps(rows,indent=2)+'\n')
archive=OUT/'AzeraSkyMenu-USB.zip'
with zipfile.ZipFile(archive,'w',zipfile.ZIP_DEFLATED) as z:
    for folder in (OUT/'AzeraSkyMenu',REMOVAL):
        for file in sorted(folder.rglob('*')):
            if file.is_file(): z.write(file,file.relative_to(OUT).as_posix())
with zipfile.ZipFile(archive) as z:
    assert z.testzip() is None
    for name in ('AzeraSkyMenu/AzeraSkyMenu.exe','AzeraSkyMenu/MatMessage.dll','AzeraSkyMenu/AzeraMenuInstall.exe'):
        assert z.read(name)==(OUT/name).read_bytes()
print(json.dumps({'package':str(archive),'bytes':archive.stat().st_size,'sha256':hashlib.sha256(archive.read_bytes()).hexdigest(),'previousRemovalTools':rows},indent=2))
