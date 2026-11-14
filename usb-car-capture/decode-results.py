"""Restore opaque recorder filenames into a NEW PC evidence directory.
Never restores playable media on the USB. Original captures are read only.
"""
from pathlib import Path
import argparse,hashlib,json,datetime
ROOT=Path(__file__).resolve().parent.parent
p=argparse.ArgumentParser();p.add_argument('source',type=Path);p.add_argument('--output',type=Path)
a=p.parse_args();source=a.source.resolve();base=(ROOT/'analysis/device-results').resolve()
output=(a.output or base/('capture-import-'+datetime.datetime.now().strftime('%Y%m%d-%H%M%S'))).resolve()
assert source.is_dir() and output.is_relative_to(base) and not output.is_relative_to(source),'Output must be a separate PC directory under analysis/device-results'
records=[]
for path in sorted(source.rglob('*')):
 if not path.is_file():continue
 assert path.resolve().is_relative_to(source),'Capture contains an external file link'
 rel=path.relative_to(source)
 if rel.name.endswith('.azcap'):rel=rel.with_name(rel.name[:-6])
 dest=output/rel;assert dest.resolve().is_relative_to(output)
 data=path.read_bytes();dest.parent.mkdir(parents=True,exist_ok=True)
 if dest.exists():assert dest.read_bytes()==data,'Refusing changed existing evidence: '+str(dest)
 else:dest.write_bytes(data)
 assert dest.read_bytes()==data
 records.append(dict(stored=path.relative_to(source).as_posix(),restored=rel.as_posix(),bytes=len(data),sha256=hashlib.sha256(data).hexdigest()))
(output/'import-manifest.json').write_text(json.dumps(records,indent=2),encoding='utf-8')
print(json.dumps(dict(output=str(output),files=len(records),bytes=sum(r['bytes'] for r in records))))
