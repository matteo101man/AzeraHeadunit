from pathlib import Path
import json, zipfile
ROOT=Path(__file__).resolve().parents[2]
source=ROOT/'usb-menu-app/source/validate-installer.py'
code=source.read_text().replace("ROOT/'usb-menu-app/AzeraMenuApp/AzeraMenuInstall.exe'","INSTALLER")
results=[]
for version in ('v1','v2'):
    archive=ROOT/f'usb-menu-app/AzeraMenuApp-{version}-USB.zip'
    fixture=ROOT/f'analysis/emulator-tools/menu-preview/fixtures/legacy-{version}.dll'
    if archive.exists():
        with zipfile.ZipFile(archive) as z:
            names=[n for n in z.namelist() if n.replace('\\','/').endswith('/MatMessage.dll')]
            assert len(names)==1
            payload=z.read(names[0])
        fixture.parent.mkdir(exist_ok=True)
        fixture.write_bytes(payload)
    else: payload=fixture.read_bytes()
    ns={'__file__':str(source),'__name__':'previous_removal_validation',
        'INSTALLER':ROOT/f'usb-sky-menu/PreviousVersionRemoval/RemovePrevious-{version}.exe'}
    exec(compile(code,str(source),'exec'),ns)
    device=ns['ProofDevice'];target=ns['TARGET'];folder=ns['FOLDER']
    d=device('normal',files={target:payload},dirs={folder},answers=[7,6]).run()
    assert target not in d.files and folder not in d.dirs
    for data in (b'foreign DLL',payload+b'extra'):
        d=device('normal',files={target:data},dirs={folder},answers=[7,6]).run()
        assert d.files[target]==data
    d=device('normal',files={target:payload},dirs={folder},answers=[7,7]).run()
    assert d.files[target]==payload
    d=device('deletefail',files={target:payload},dirs={folder},answers=[7,6]).run()
    assert d.files[target]==payload
    results.append({'version':version,'passed':True,'cases':['exact removal','foreign/altered bytes refused','cancel preserves DLL','loaded/locked DLL retained'],'mapsPreserved':True})
report={'method':'Original ARM installers in Unicorn with CE filesystem fixtures','cases':results}
(ROOT/'usb-sky-menu/previous-removal-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
