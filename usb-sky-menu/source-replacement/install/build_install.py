"""Build GMarketBoot.exe and GMarketSetup.exe for the head unit (ARMv4T CE PE).

  python build_install.py            # both
  python build_install.py boot       # one

Uses iphone-usb/decoder/ce_build.py (freestanding, coredll imports only). Imports
declared in the headers are passed explicitly, and every import is checked
against the car's ROM coredll.dll so nothing can fail to load on the unit.
"""
from pathlib import Path
import os, re, subprocess, sys
HERE = Path(__file__).resolve().parent; ROOT = HERE.parents[2]
sys.path.insert(0, str(ROOT / 'analysis' / 'collector-tools'))
import pefile
CE_BUILD = ROOT / 'iphone-usb/decoder/ce_build.py'
TARGETS = {'boot': ('boot.c', 'GMarketBoot.exe'), 'setup': ('setup.c', 'GMarketSetup.exe')}
EXTERN = re.compile(r'extern\s+[^;\n]*?\b(\w+)\s*\(')

def externs(path, seen=None):
    seen = set() if seen is None else seen
    if path in seen: return []
    seen.add(path); text = path.read_text(encoding='utf-8')
    names = EXTERN.findall(text)
    for inc in re.findall(r'^#include "([^"]+)"', text, re.M):
        names += externs((path.parent / inc).resolve(), seen)
    return names

rom = pefile.PE(str(ROOT / 'analysis/firmware/os-extracted/fs/Windows/coredll.dll'))
rom_exports = {e.name.decode() for e in rom.DIRECTORY_ENTRY_EXPORT.symbols if e.name}
want = sys.argv[1:] or list(TARGETS)
(HERE / 'build').mkdir(exist_ok=True)
for key in want:
    src, exe = TARGETS[key]
    names = sorted(set(externs((HERE / src).resolve())) - {'CollectorEntry'})
    missing = [n for n in names if n not in rom_exports]
    if missing: sys.exit(f'{exe}: not exported by the car coredll: {missing}')
    out = HERE / 'build' / exe
    # ce_build.py reuses an object while it is newer than its .c file and does not
    # look at #includes; give the .c the newest time of its include tree so a
    # header-only edit (common.h, update.h, ...) always recompiles.
    tree, seen = [(HERE / src).resolve()], set()
    while tree:
        p = tree.pop()
        if p in seen: continue
        seen.add(p); tree += [(p.parent / i).resolve() for i in re.findall(r'^#include "([^"]+)"', p.read_text(encoding='utf-8'), re.M)]
    newest = max(p.stat().st_mtime for p in seen)
    if newest > (HERE / src).stat().st_mtime: os.utime(HERE / src, (newest, newest))
    r = subprocess.run([sys.executable, str(CE_BUILD), '--out', str(out), '-O', 's', '--extra-imports', ','.join(names), str(HERE / src)],
                       capture_output=True, text=True)
    if r.returncode: sys.exit(r.stdout[-3000:] + r.stderr[-3000:])
    pe = pefile.PE(str(out))
    imported = [i.name.decode() for d in pe.DIRECTORY_ENTRY_IMPORT for i in d.imports]
    assert all(n in rom_exports for n in imported), imported
    assert all(d.dll.lower() == b'coredll.dll' for d in pe.DIRECTORY_ENTRY_IMPORT)
    print(r.stdout.strip().splitlines()[-1])
