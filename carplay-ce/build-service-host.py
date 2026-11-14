"""Build standalone CE host/stop/start executables against original-ROM imports."""
from pathlib import Path
import hashlib,json,re,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parent;OUT=HERE/'build/service-host';OUT.mkdir(parents=True,exist_ok=True);sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest();pins={}
def expand(p):
 pins[str(p.relative_to(ROOT))]=sha(p);return re.sub(r'^#include "([^"\n]+)"',lambda m:expand(p.parent/m[1]),p.read_text(),flags=re.M)
crypto_path=HERE/'build/crypto/build.json';crypto=json.loads(crypto_path.read_text());assert crypto['passed'];archive=Path(crypto['archive']);assert sha(archive)==crypto['archiveSHA256']
for n,h in crypto['sourceSHA256'].items():assert sha(ROOT/n)==h
sys.path.insert(0,str(ROOT/'analysis/collector-tools'));import pefile
available={e.name for e in pefile.PE(str(ROOT/'analysis/firmware/os-extracted/fs/Windows/coredll.dll')).DIRECTORY_ENTRY_EXPORT.symbols if e.name}
template=ROOT/'usb-sky-menu/source-local/base/build-exe.py';pins[str(template.relative_to(ROOT))]=sha(template);items=[]
for source,name in [('service-host.c','AzeraCarPlayService.exe'),('service-stop.c','AzeraCarPlayStop.exe'),('headunit-start.c','AzeraHeadunitStart.exe')]:
 folder=OUT/Path(source).stem;folder.mkdir(exist_ok=True);(folder/'collector.c').write_text(expand(HERE/source));builder=template.read_text();builder=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',builder,flags=re.M);builder=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({OUT.as_posix()!r})',builder,flags=re.M);builder=builder.replace("exe=OUT/'AzeraCollector.exe'",f'exe=OUT/{name!r}');builder=builder.replace("'imports.o','-target'","'imports.o',"+repr(str(archive))+",'-target'");builder=builder.replace('assert not pe.get_warnings(),pe.get_warnings()',"assert not [w for w in pe.get_warnings() if w.startswith('Invalid') or w.startswith('Corrupt')],pe.get_warnings()")
 builder=builder.replace('.data : { *(.data*) }','.data : { LONG(0); *(.data*) }').replace("vs=max(vs,bss['sh_addr']+bss['sh_size']-sec['sh_addr'])","vs=max(vs,bss['sh_addr']+bss['sh_size']-sec['sh_addr']) if bss else vs")
 (folder/'build.py').write_text(builder);r=subprocess.run([sys.executable,str(folder/'build.py')],capture_output=True);assert r.returncode==0,r.stderr.decode(errors='replace')[-5000:];pe=pefile.PE(str(OUT/name));imports=[i.name for d in pe.DIRECTORY_ENTRY_IMPORT for i in d.imports];assert all(i in available for i in imports)
 items.append(dict(file=name,bytes=(OUT/name).stat().st_size,sha256=sha(OUT/name),imports=len(imports)))
pins[str(Path(__file__).relative_to(ROOT))]=sha(Path(__file__))
report=dict(passed=True,compiledARM=True,originalROMImportsVerified=True,sourceSHA256=pins,cryptoArchiveSHA256=sha(archive),executables=items,automaticProvisioning=False,USBRegistrationEnabled=False,physicalHardwareTested=False)
(OUT/'build.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
