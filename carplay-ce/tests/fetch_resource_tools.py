"""Cache a checksum-pinned Kotlin compiler; never downloads an iOS/Xcode SDK."""
from pathlib import Path
import json,hashlib,urllib.request
HERE=Path(__file__).resolve().parent;spec=json.loads((HERE/'reference/resource-toolchain.json').read_text());OUT=Path('D:/AzeraEmulators/kotlin-'+spec['version']);OUT.mkdir(parents=True,exist_ok=True);files=[]
for item in spec['files']:
 p=OUT/item['file']
 if not p.exists() or hashlib.sha256(p.read_bytes()).hexdigest()!=item['sha256']:
  tmp=p.with_suffix('.jar.partial')
  with urllib.request.urlopen(item['url'],timeout=60) as r,tmp.open('wb') as f:
   while True:
    b=r.read(1048576)
    if not b:break
    f.write(b)
  assert hashlib.sha256(tmp.read_bytes()).hexdigest()==item['sha256'],p.name;tmp.replace(p)
 files.append(dict(path=str(p),url=item['url'],sha256=item['sha256']))
(OUT/'download.json').write_text(json.dumps(dict(version=spec['version'],files=files),indent=2))
print('Pinned Kotlin tools match')
