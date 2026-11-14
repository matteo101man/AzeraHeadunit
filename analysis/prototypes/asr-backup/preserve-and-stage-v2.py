"""Preserve the interrupted physical run; stage only a fresh v2 USB directory."""
from pathlib import Path
import hashlib,json,shutil,sys
ROOT=Path(__file__).resolve().parents[3]
src=Path('E:/AzeraASRBackup-v1/Azera-ASR-backup/Run00000001')
dst=ROOT/'analysis/device-results/asr-backup-interrupted-20261007/Run00000001'
dst.parent.mkdir(parents=True,exist_ok=True)
if not dst.exists():shutil.copytree(src,dst)
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
files=[]
for p in sorted(src.rglob('*')):
    if not p.is_file():continue
    rel=p.relative_to(src);q=dst/rel
    assert digest(p)==digest(q)
    files.append({'relative_path':str(rel),'bytes':q.stat().st_size,'sha256':digest(q)})
(dst.parent/'preservation.json').write_text(json.dumps({'source':str(src),'copy':str(dst),'user_report':'Collector remained busy; interrupted before completion. V7 removed; normal screen/camera not yet checked.','files':files},indent=2)+'\n')
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile
matches=[ROOT/'analysis/firmware/os-extracted/fs/Windows/coredll.dll']
exports=None;export_file=None
for p in matches:
    try:
        pe=pefile.PE(str(p));exports={s.name.decode():s.ordinal for s in pe.DIRECTORY_ENTRY_EXPORT.symbols if s.name}
        if 'GetTickCount' in exports:export_file=p;break
    except Exception:continue
assert export_file,'Original COREDLL export table not found'
pe=pefile.PE(str(ROOT/'usb-asr-backup/AzeraASRBackup-v2/AzeraASRBackup.exe'))
imports=[s.name.decode() for d in pe.DIRECTORY_ENTRY_IMPORT for s in d.imports]
assert all(n in exports for n in imports)
(ROOT/'usb-asr-backup/import-validation-v2.json').write_text(json.dumps({'source':str(export_file),'source_sha256':digest(export_file),'imports':{n:exports[n] for n in imports}},indent=2)+'\n')
package=ROOT/'usb-asr-backup/AzeraASRBackup-v2';usb=Path('E:/AzeraASRBackup-v2')
if not usb.exists():shutil.copytree(package,usb)
copied=[]
for p in package.iterdir():
    assert p.is_file() and digest(p)==digest(usb/p.name)
    copied.append({'file':p.name,'sha256':digest(p),'bytes':p.stat().st_size})
(ROOT/'usb-asr-backup/usb-copy-validation-v2.json').write_text(json.dumps({'destination':str(usb),'files':copied},indent=2)+'\n')
print(json.dumps({'preserved_files':len(files),'usb':str(usb),'imports_resolved':len(imports)},indent=2))
