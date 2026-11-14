"""Read-only import coverage of installed native SpeechPAK dependency graph."""
import hashlib,json,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[3];HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile
ASSETS=ROOT/'analysis/emulator-tools/virtual-DiskA/application/ASR/Nuance/SpeechPAK'
CORE=ROOT/'analysis/firmware/os-extracted/fs/Windows/coredll.dll'
rows=[]
for filename in ['vocon3200rsrc.dll','comrsrc.dll','combrk.dll','rssoloapi.dll','vocon3200api.dll','speechpak_hyundai_api.dll']:
 source=ASSETS/filename;p=pefile.PE(str(source));deps=[]
 for d in getattr(p,'DIRECTORY_ENTRY_IMPORT',[]):
  name=d.dll.decode();target=CORE if name.lower()=='coredll.dll' else ASSETS/name
  assert target.exists(),str(target)
  q=pefile.PE(str(target));names={s.name for s in q.DIRECTORY_ENTRY_EXPORT.symbols};ordinals={s.ordinal for s in q.DIRECTORY_ENTRY_EXPORT.symbols}
  missing=[s.name.decode() if s.name else '#'+str(s.ordinal) for s in d.imports if (s.name not in names if s.name else s.ordinal not in ordinals)]
  deps.append(dict(module=name,imports=len(d.imports),missing=missing));assert not missing,(filename,name,missing)
 rows.append(dict(module=filename,sha256=hashlib.sha256(source.read_bytes()).hexdigest(),dependencies=deps))
report=dict(scope='Supplied PE import/export coverage only; DLL initialization and model loading require native runtime.',modules=rows)
(HERE/'dependency-validation.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
print(json.dumps(report,indent=2))
