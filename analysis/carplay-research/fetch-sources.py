"""Pin public receiver source metadata for CE port feasibility; execute no upstream code."""
from pathlib import Path
import hashlib,json,urllib.request
ROOT=Path(__file__).resolve().parent
def get(url):
 req=urllib.request.Request(url,headers={'User-Agent':'Azera-headunit-research'})
 with urllib.request.urlopen(req,timeout=45) as r:return r.read()
repo='f-io/LIVI';meta=json.loads(get('https://api.github.com/repos/'+repo+'/commits/main'));commit=meta['sha']
tree=json.loads(get('https://api.github.com/repos/'+repo+'/git/trees/'+commit+'?recursive=1'))
(ROOT/'livi-tree.json').write_text(json.dumps(tree,indent=2)+'\n')
paths=[p['path'] for p in tree['tree'] if p['type']=='blob'];selected=['README.md','LICENSE','native/Cargo.toml']
selected += [p for p in paths if any(x in p.lower() for x in ['iap2','usbmux','carplay']) and p.endswith(('.rs','.toml'))]
record={'repo':repo,'commit':commit,'files':{}}
for path in selected:
 if path not in paths:continue
 url=f'https://raw.githubusercontent.com/{repo}/{commit}/{path}';data=get(url)
 dest=ROOT/'livi'/path;dest.parent.mkdir(parents=True,exist_ok=True);dest.write_bytes(data)
 record['files'][path]={'url':url,'bytes':len(data),'sha256':hashlib.sha256(data).hexdigest()}
(ROOT/'livi-sources.json').write_text(json.dumps(record,indent=2)+'\n');print(json.dumps({'commit':commit,'files':len(record['files'])},indent=2))
