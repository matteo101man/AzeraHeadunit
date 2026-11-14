"""Fetch only the pinned Monocypher sources needed by the CE pairing backend."""
from pathlib import Path
import hashlib,json,urllib.request
HERE=Path(__file__).resolve().parent
OUT=HERE/'third_party/monocypher';OUT.mkdir(parents=True,exist_ok=True)
COMMIT='ab2b16dd619ad5f6979a4fbe69cfa324a6fcc35f'
NAMES=['LICENCE.md','src/monocypher.c','src/monocypher.h','src/optional/monocypher-ed25519.c','src/optional/monocypher-ed25519.h']
path=OUT/'manifest.json'
if path.exists():
 meta=json.loads(path.read_text());assert meta['commit']==COMMIT and set(meta['files'])==set(NAMES)
 for name,record in meta['files'].items():assert hashlib.sha256((OUT/name).read_bytes()).hexdigest()==record['sha256'],name
else:
 files={}
 for name in NAMES:
  url=f'https://raw.githubusercontent.com/LoupVaillant/Monocypher/{COMMIT}/{name}'
  p=urllib.request.urlopen(url,timeout=60).read();assert 100<len(p)<250000
  target=OUT/name;target.parent.mkdir(parents=True,exist_ok=True)
  if target.exists():assert target.read_bytes()==p,name
  else:target.write_bytes(p)
  files[name]=dict(url=url,bytes=len(p),sha256=hashlib.sha256(p).hexdigest())
 meta=dict(repo='https://github.com/LoupVaillant/Monocypher',version='4.0.3',commit=COMMIT,files=files)
 path.write_text(json.dumps(meta,indent=2)+'\n')
print(json.dumps(dict(version=meta['version'],commit=COMMIT,files=len(meta['files']),bytes=sum(v['bytes'] for v in meta['files'].values())),indent=2))
