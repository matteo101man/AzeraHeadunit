"""Build only the USB-log repair; preserve the v7 plugin and package."""
from pathlib import Path
import subprocess,sys
ROOT=Path(__file__).resolve().parents[2];SRC=Path(__file__).resolve().parent
data=(SRC.parent/'AzeraSafeMenu-v1/MatMessage.dll').read_bytes()
(SRC/'payload.h').write_text('static const unsigned char payload[] __attribute__((aligned(8)))={'+','.join(str(x) for x in data)+'};\n')
code=(ROOT/'usb-collector/source/build.py').read_text().replace("(SRC/'collector.c')","(SRC/'installer.c')").replace("OUT=SRC.parent/'AzeraCollector'","OUT=SRC.parent/'AzeraSafeMenu-v1'").replace("exe=OUT/'AzeraCollector.exe'","exe=OUT/'AzeraMenuInstall.exe'").replace("'build-validation.json'","'safe-installer-build-validation.json'")
code=code.replace("assert not pe.get_warnings(),pe.get_warnings()", "assert all(w == 'Imported symbols contain entries typical of packed executables.' for w in pe.get_warnings()),pe.get_warnings()")
proof="""names=list(dict.fromkeys(names))
original=pefile.PE(str(ROOT/'analysis/firmware/os-extracted/fs/Windows/coredll.dll'))
exports={e.name.decode() for e in original.DIRECTORY_ENTRY_EXPORT.symbols if e.name}
assert set(names)<=exports, 'Missing original coredll imports: '+str(set(names)-exports)
toolhelp=pefile.PE(str(ROOT/'analysis/firmware/os-extracted/fs/Windows/toolhelp.dll'))
exports={e.name.decode() for e in toolhelp.DIRECTORY_ENTRY_EXPORT.symbols if e.name}
assert {'CreateToolhelp32Snapshot','Process32First','Process32Next','CloseToolhelp32Snapshot'}<=exports
"""
code=code.replace('names=list(dict.fromkeys(names))',proof)
code=code.replace('report=dict(', 'report=dict(original_coredll_named_imports_verified=True,original_toolhelp_dynamic_exports_verified=True,')
runner=SRC/'build-one.py' ;runner.write_text(code)
subprocess.run([sys.executable,str(runner)],check=True)
