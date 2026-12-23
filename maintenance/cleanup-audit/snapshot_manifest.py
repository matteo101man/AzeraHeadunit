"""Capture exact metadata of the already-reviewed, static targets; never delete."""
import json, os, stat, collections, gzip
from pathlib import Path
from datetime import datetime, timezone
OUT=Path(__file__).resolve().parent
manifest=json.loads((OUT/'manifest.json').read_text())
with gzip.open(OUT/'inventory.json.gz','rt',encoding='utf-8') as source:data=json.load(source)
original={f['path']:f for f in data['files']}
for target in manifest['targets']:
 root=Path(target['path']); entries=[]
 pending=[root]
 while pending:
  p=pending.pop(); s=p.lstat()
  if s.st_file_attributes & stat.FILE_ATTRIBUTE_REPARSE_POINT:raise RuntimeError('Reparse: '+str(p))
  directory=p.is_dir()
  if not directory and (str(p) not in original or s.st_mtime_ns!=original[str(p)]['mtimeNs'] or s.st_size!=original[str(p)]['bytes']):raise RuntimeError('Modified since initial scan: '+str(p))
  entries.append({'relative':str(p)[len(str(root)):], 'directory':directory, 'bytes':0 if directory else s.st_size,
    'lastWriteTicks':str(s.st_mtime_ns//100+621355968000000000), 'creationTicks':str(s.st_ctime_ns//100+621355968000000000), 'attributes':s.st_file_attributes})
  if directory:pending.extend(p.iterdir())
 target['entries']=entries
 if sum(e['bytes'] for e in entries)!=target['bytes']:raise RuntimeError('Changed while auditing '+str(root))
manifest['snapshotUtc']=datetime.now(timezone.utc).isoformat()
(OUT/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
c=collections.Counter()
for f in data['files']:
 if '\\prototypes\\usb-startup\\' in f['path']:c[Path(f['path']).name]+=f['bytes']
print('Startup largest filename aggregates:',c.most_common(20))
print('Snapshot targets',len(manifest['targets']),'entries',sum(len(t['entries']) for t in manifest['targets']))
