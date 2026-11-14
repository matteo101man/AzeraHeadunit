"""Checks real ARM transitions, decoded originals and explicit rejection cases."""
from pathlib import Path
import hashlib, json
import pefile
from runtime import Runtime, ROOT
import project

def click_named(runtime, title):
    window = next(w for w in runtime.windows.values() if w['title']==title)
    runtime.click(window['hwnd'])

def verify():
    cases = []
    dll = ROOT/'desktop-emulator'/'native'/'MatMessage.dll'
    if not dll.exists(): dll=project.build(project.load())
    pe = pefile.PE(str(dll))
    assert pe.FILE_HEADER.Machine==0x1c2 and pe.OPTIONAL_HEADER.Subsystem==9
    assert pe.FILE_HEADER.Characteristics & 0x2000
    exports={row['name'] for row in json.loads((ROOT/'analysis/firmware/coredll-exports.json').read_text())}
    imports={imp.name.decode() for mod in pe.DIRECTORY_ENTRY_IMPORT for imp in mod.imports}
    assert imports<=exports
    pe.close()
    cases.append('ARM CE DLL; all imports exist in the actual device COREDLL')
    runtime = Runtime(dll)
    click_named(runtime, 'Homebrew')
    assert any(w['title']=='Azera Homebrew' and w['class']=='STATIC' for w in runtime.windows.values())
    old=set(runtime.windows)-{1001}
    click_named(runtime, 'Open settings')
    assert not old.intersection(runtime.windows)
    assert any(w['title']=='Homebrew settings' for w in runtime.windows.values())
    click_named(runtime, 'Back')
    click_named(runtime, 'Return to Hyundai')
    assert len(runtime.windows)==1
    click_named(runtime, 'Homebrew')
    assert any(w['title']=='Open settings' for w in runtime.windows.values())
    assert all(runtime.files[path]==value for path,value in runtime.original.items())
    cases.append('Generated ARM callbacks: open, settings, back, close, reopen; child cleanup')
    # A live preview must not hold a Windows file mapping on the build output.
    project.build(project.load())
    click_named(runtime, 'Return to Hyundai')
    click_named(runtime, 'Homebrew')
    cases.append('Rebuild while old ARM instance is alive; no Windows DLL output lock')
    original=Runtime(ROOT/'usb-menu-app'/'AzeraMenuApp'/'MatMessage.dll')
    click_named(original,'Homebrew')
    assert any(w['title']=='Azera Homebrew App' for w in original.windows.values())
    click_named(original,'Return to Hyundai')
    assert len(original.windows)==1
    cases.append('Existing menu DLL: real ARM open/close callbacks')
    data=json.loads((ROOT/'desktop-emulator/web/data/catalog.json').read_text())
    assert data['screenCount']==188 and data['imageCount']==1792
    assert sum(s['layout']=='resource' for g in data['groups'] for s in g['shots'])==106
    for group in data['groups']:
        assert hashlib.sha256((ROOT/group['file']).read_bytes()).hexdigest()==group['sha256']
        for resource in group['images'].values():
            assert (ROOT/'desktop-emulator/web'/resource['url']).is_file()
    cases.append('All 188 GCF screen records and 1792 images; original source hashes checked')
    bad=json.loads(json.dumps(project.DEFAULT))
    bad['screens'][0]['controls'][0]['rect']=[790,0,30,30]
    try: project.validate(bad)
    except ValueError: pass
    else: raise AssertionError('Out-of-display control accepted')
    cases.append('Out-of-display project rejected before compilation')
    report={'passed':True,'cases':cases,'fullFirmwareBoot':False,'deviceTested':False,
            'nativeSha256':hashlib.sha256(dll.read_bytes()).hexdigest(),
            'method':'Actual ARM DLL instruction execution with strict alignment and simulated CE APIs; resource structural and checksum validation'}
    (ROOT/'desktop-emulator/validation.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))

if __name__=='__main__': verify()
