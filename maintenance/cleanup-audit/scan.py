"""Read-only inventory; never deletes or downloads anything."""
import os, json, stat, subprocess, gzip
from pathlib import Path
from datetime import datetime, timezone

ROOT = Path(__file__).resolve().parents[2]
OUT = Path(__file__).resolve().parent
errors, links, files = [], [], []
for base in (ROOT, Path('D:/AzeraEmulators')):
    for folder, dirs, names in os.walk(base, followlinks=False):
        keep = []
        for name in dirs:
            p = Path(folder)/name
            try:
                if p.lstat().st_file_attributes & stat.FILE_ATTRIBUTE_REPARSE_POINT:
                    links.append(str(p))
                elif p != ROOT/'.git' and p != OUT:
                    keep.append(name)
            except OSError as e: errors.append(str(e))
        dirs[:] = keep
        for name in names:
            p = Path(folder)/name
            try:
                s = p.lstat()
                if s.st_file_attributes & stat.FILE_ATTRIBUTE_REPARSE_POINT:
                    links.append(str(p)); continue
                files.append({'path':str(p), 'bytes':s.st_size, 'mtimeNs':s.st_mtime_ns})
            except OSError as e: errors.append(str(e))
summary = {}
for f in files:
    p=Path(f['path'])
    base = ROOT if p.is_relative_to(ROOT) else Path('D:/AzeraEmulators')
    rel=p.relative_to(base)
    key=str(base/rel.parts[0])
    summary[key]=summary.get(key,0)+f['bytes']
data={'auditedUtc':datetime.now(timezone.utc).isoformat(), 'files':files, 'reparsePoints':links, 'errors':errors, 'topLevelBytes':summary}
with gzip.open(OUT/'inventory.json.gz','wt',encoding='utf-8') as output:
    json.dump(data,output,indent=2)
print(json.dumps({'fileCount':len(files),'errors':errors,'reparsePoints':links,'topLevelBytes':dict(sorted(summary.items(),key=lambda x:-x[1]))},indent=2))
