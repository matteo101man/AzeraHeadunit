from pathlib import Path
import sys,json
ROOT=Path(__file__).resolve().parents[3];sys.path.insert(0,str(ROOT/'analysis/collector-tools'));import pefile
source=ROOT/'analysis/firmware/os-extracted/fs/Windows/coredll.dll'
pe=pefile.PE(str(source));exports={s.name.decode():s.ordinal for s in pe.DIRECTORY_ENTRY_EXPORT.symbols if s.name}
app=pefile.PE(str(ROOT/'usb-splash-recovery/AzeraSplashCheck-v2/AzeraSplashCheck.exe'))
imports=[s.name.decode() for d in app.DIRECTORY_ENTRY_IMPORT for s in d.imports]
missing=[n for n in imports if n not in exports];assert not missing,missing
tool=pefile.PE(str(ROOT/'analysis/firmware/os-extracted/fs/Windows/toolhelp.dll'));texports={s.name.decode():s.ordinal for s in tool.DIRECTORY_ENTRY_EXPORT.symbols if s.name}
names=['CreateToolhelp32Snapshot','Process32First','Process32Next','CloseToolhelp32Snapshot']
assert all(n in texports for n in names)
result={'passed':True,'coredll_imports':{n:exports[n] for n in imports},'optional_toolhelp':{n:texports[n] for n in names},'read_only_registry_apis':{n:exports[n] for n in ['RegOpenKeyExW','RegEnumValueW','RegEnumKeyExW','RegCloseKey']}}
(ROOT/'usb-splash-recovery/import-validation-v2.json').write_text(json.dumps(result,indent=2)+'\n');print('All',len(imports),'imports resolve in original COREDLL')
