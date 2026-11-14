"""Build the animated homebrew prototype separately from the user's app project."""
import json, subprocess, sys
from pathlib import Path
import project

ROOT = project.ROOT
HERE = Path(__file__).resolve().parent
DLL = ROOT/'desktop-emulator/native/animated/MatMessage.dll'

def build():
    source = HERE/'animated'
    source.mkdir(exist_ok=True)
    hook = ROOT/'usb-sky-menu/source/menu-hook.c'
    original = (hook if hook.exists() else ROOT/'usb-menu-app/source/plugin.c').read_text(encoding='utf-8')
    body = (source/'scene.c').read_text(encoding='utf-8')
    start, end = original.index('static int appproc('), original.index('static int buttonproc(')
    (source/'plugin.c').write_text(original[:start].replace('menu_app_version=2', 'menu_app_version=3')+body+'\n'+original[end:], encoding='utf-8')
    # Use the existing verified PE packager without replacing project source or output.
    code = (HERE/'build-one.py').read_text(encoding='utf-8')
    old = next(line for line in code.splitlines() if line.startswith('SRC=Path('))
    code = code.replace(old, f'SRC=Path({str(source)!r})')
    code = code.replace("OUT=ROOT/'desktop-emulator'/'native'", "OUT=ROOT/'desktop-emulator'/'native'/'animated'")
    code = code.replace("ROOT/'desktop-emulator'/'native'/'build-validation.json'", "ROOT/'desktop-emulator'/'native'/'animated'/'build-validation.json'")
    script = HERE/'build-animated-one.py'
    script.write_text(code, encoding='utf-8')
    result = subprocess.run([sys.executable, str(script)], capture_output=True, text=True, timeout=120)
    if result.returncode: raise RuntimeError(result.stderr or result.stdout)
    return DLL

if __name__ == '__main__':
    print(build())
