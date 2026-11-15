"""Preserve the shared boot harness; allow this task's named D: fixture root."""
from pathlib import Path
from types import ModuleType

def load(root):
 path=root/'analysis/emulator-tools/test_azera_boot.py';source=path.read_text()
 for var in ['fixture_root','usb_fixture']:
  old=f"{var}.is_relative_to(TOOLS.parent/'prototypes/usb-startup')"
  assert source.count(old)==1,(old,source.count(old))
  source=source.replace(old,f"({old} or {var}.is_relative_to(Path('D:/AzeraEmulators/usb-audio-runs').resolve()))")
 module=ModuleType('azera_external_usb_boot');module.__file__=str(path)
 exec(compile(source,str(path),'exec'),module.__dict__)
 return module
