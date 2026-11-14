"""Verify native ARM animation, inert menu selection and GDI lifetime."""
import hashlib, json
from pathlib import Path
from animated_build import DLL, build, ROOT
from animated_runtime import AnimatedRuntime
import pefile

def verify():
    build()
    pe = pefile.PE(str(DLL))
    exports = {row['name'] for row in json.loads((ROOT/'analysis/firmware/coredll-exports.json').read_text())}
    imports = {imp.name.decode() for mod in pe.DIRECTORY_ENTRY_IMPORT for imp in mod.imports}
    assert imports <= exports
    assert pe.FILE_HEADER.Machine == 0x1c2 and pe.OPTIONAL_HEADER.Subsystem == 9
    assert pe.FILE_HEADER.Characteristics & 0x2000
    pe.close()
    runtime = AnimatedRuntime()
    initial = runtime.scene_snapshot()
    assert initial['selected'] == 1 and initial['open'] and not initial['actionsEnabled']
    assert len(initial['commands']) >= 100 and 40 <= initial['liveGdiObjects'] <= 130
    baseline_windows = set(runtime.windows)
    windows_copy = [dict(w) for w in runtime.windows.values()]
    for index in range(5):
        result = runtime.touch(116, 72+index*82)
        assert result['selected'] == index
        assert set(runtime.windows) == baseline_windows
        assert [dict(w) for w in runtime.windows.values()] == windows_copy
        assert result['open'] and 40 <= result['liveGdiObjects'] <= 130
    before = runtime.scene_snapshot()['commands']
    after = runtime.advance(8)['commands']
    old_letters = [c for c in before if c['kind'] == 'text' and len(c['text']) == 1]
    new_letters = [c for c in after if c['kind'] == 'text' and len(c['text']) == 1]
    assert any(a['rect'] != b['rect'] for a,b in zip(old_letters,new_letters))
    assert any(a['font']['height'] != b['font']['height'] for a,b in zip(old_letters,new_letters))
    assert before != after
    for _ in range(24):
        state = runtime.advance(8)
        assert 40 <= state['liveGdiObjects'] <= 130
        assert len(runtime.calls) <= 2048
    for _ in range(48): runtime.advance(1)
    warm_objects = len(runtime.objects)
    warm_apis = runtime.api_total
    runtime.calls.clear()
    for _ in range(12): runtime.advance(4)
    assert len(runtime.objects) == warm_objects
    assert not set(runtime.calls) & {'CreateSolidBrush','CreatePen','CreateFontIndirectW','CreateCompatibleBitmap','Polygon','DrawTextW'}
    assert (runtime.api_total-warm_apis)/12 < 80
    runtime.touch(700, 420)
    assert runtime.scene_snapshot()['selected'] == 4
    w = runtime.window()
    runtime.touch(700, 450)
    assert not runtime.window() and not runtime.timers and len(runtime.objects) == 4
    assert len(runtime.windows) == 1
    home = next(iter(runtime.windows.values()))
    runtime.click(home['hwnd']); runtime.paint()
    assert runtime.scene_snapshot()['selected'] == 1
    assert 40 <= runtime.scene_snapshot()['liveGdiObjects'] <= 130
    assert all(runtime.files[path] == value for path,value in runtime.original.items())
    unsafe = imports & {'DeviceIoControl', 'CreateProcessW', 'SetSystemPowerState', 'RegSetValueExW'}
    assert not unsafe
    report = {'passed': True, 'deviceTested': False, 'fullFirmwareBoot': False,
        'sha256': hashlib.sha256(DLL.read_bytes()).hexdigest(),
        'cases': ['ARM CE DLL imports all exist in recovered device COREDLL',
            'Real ARM touch callbacks select all five highlights without creating windows or menu actions',
            'Real ARM timer callbacks change RADIO letter positions and font sizes',
            '200 timer frames warm a bounded cache; steady-state frames allocate no GDI objects and draw no text or triangles',
            'Close kills timer and frees all GDI resources; reopen restores FM highlight',
            'No device-control imports; virtual original files remain unchanged'],
        'limitations': ['Desktop supplies virtual WM_TIMER messages',
            'Unicorn supplies CE GDI API fixtures; firmware-native rendering tested separately',
            'Native USB package produced separately; physical headunit trial pending']}
    (ROOT/'desktop-emulator/native/animated/validation.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))

if __name__ == '__main__': verify()
