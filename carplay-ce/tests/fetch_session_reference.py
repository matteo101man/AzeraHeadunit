"""Fetch session-flow source separately, without altering prior pinned proofs."""
from pathlib import Path
import hashlib,json,urllib.request
ROOT=Path(__file__).resolve().parents[2]
COMMIT='dc1a302909f754c86be7c3e56bf36871f6aa382b'
OUT=ROOT/'analysis/carplay-research/session-reference'
tree=json.load(urllib.request.urlopen('https://api.github.com/repos/f-io/LIVI/git/trees/'+COMMIT+'?recursive=1'))
assert not tree.get('truncated')
paths=[v['path'] for v in tree['tree'] if v['type']=='blob' and (v['path'].startswith('native/crates/livi-helper-stack/') or v['path'].startswith('native/crates/livi-helper/')) and (v['path'].endswith('.rs') or v['path'].endswith('Cargo.toml'))]
paths += ['LICENSE','NOTICE']
manifest=dict(commit=COMMIT,repo='https://github.com/f-io/LIVI',files={})
for path in paths:
 url='https://raw.githubusercontent.com/f-io/LIVI/'+COMMIT+'/'+path
 data=urllib.request.urlopen(url).read();target=OUT/path
 if target.exists():assert target.read_bytes()==data,path
 else:target.parent.mkdir(parents=True,exist_ok=True);target.write_bytes(data)
 manifest['files'][path]=dict(url=url,bytes=len(data),sha256=hashlib.sha256(data).hexdigest())
(OUT/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
print(json.dumps(dict(commit=COMMIT,files=len(paths),bytes=sum(v['bytes'] for v in manifest['files'].values()))))
