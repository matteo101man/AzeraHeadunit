"""Build the explicitly started CE maintenance agent, verify original-ROM imports."""
from pathlib import Path
import hashlib, json, re, subprocess, sys
HERE=Path(__file__).resolve().parent; ROOT=HERE.parent; OUT=HERE/'build/agent';OUT.mkdir(parents=True,exist_ok=True)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
pins={}
def expand(p):
    pins[str(p.relative_to(ROOT))]=sha(p)
    return re.sub(r'^#include "([^"\n]+)"',lambda m:expand(p.parent/m[1]),p.read_text(),flags=re.M)
(OUT/'collector.c').write_text(expand(HERE/'ce-main.c')+'\n'+expand(HERE/'ce-files.c'))
archive=ROOT/'carplay-ce/build/crypto/libazera-crypto.a'
if not archive.exists():subprocess.run([sys.executable,str(ROOT/'carplay-ce/build-crypto.py')],check=True)
pins[str(archive.relative_to(ROOT))]=sha(archive)
template=ROOT/'usb-sky-menu/source-local/base/build-exe.py';code=template.read_text()
code=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',code,flags=re.M)
code=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({OUT.as_posix()!r})',code,flags=re.M)
code=code.replace("exe=OUT/'AzeraCollector.exe'","exe=OUT/'AzeraPC.exe'").replace('.data : { *(.data*) }','.data : { LONG(0); *(.data*) }')
code=code.replace("'imports.o','-target'","'imports.o',"+repr(str(archive))+",'-target'")
(OUT/'build.py').write_text(code)
r=subprocess.run([sys.executable,str(OUT/'build.py')],capture_output=True,text=True)
(OUT/'build.log').write_text(r.stdout+r.stderr)
if r.returncode:raise RuntimeError((r.stdout+r.stderr)[-7000:])
sys.path.insert(0,str(ROOT/'analysis/collector-tools'));import pefile
exe=OUT/'AzeraPC.exe';pe=pefile.PE(str(exe));exports={e.name for e in pefile.PE(str(ROOT/'analysis/firmware/os-extracted/fs/Windows/coredll.dll')).DIRECTORY_ENTRY_EXPORT.symbols if e.name}
imports=[i.name.decode() for d in pe.DIRECTORY_ENTRY_IMPORT for i in d.imports]
assert all(d.dll.lower()==b'coredll.dll' and all(i.name in exports for i in d.imports) for d in pe.DIRECTORY_ENTRY_IMPORT)
report=dict(compiled=True,originalROMImportsVerified=True,exeSHA256=sha(exe),exeBytes=exe.stat().st_size,imports=imports,sourceSHA256=pins,physicalUSBTested=False,physicalHIDTested=False)
(OUT/'build-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ['sourceSHA256','imports']},indent=2))
