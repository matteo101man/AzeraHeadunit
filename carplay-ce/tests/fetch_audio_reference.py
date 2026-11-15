"""Fetch pinned audio reference sources without modifying earlier research caches."""
from pathlib import Path
import json,hashlib,urllib.request
ROOT=Path(__file__).resolve().parents[2];manifest=ROOT/'carplay-ce/tests/reference/audio-reference.json';data=json.loads(manifest.read_text());out=ROOT/'analysis/carplay-research/audio-reference'
for name,item in data['files'].items():
 p=out/name
 if not p.exists() or hashlib.sha256(p.read_bytes()).hexdigest()!=item['sha256']:
  b=urllib.request.urlopen(item['url'],timeout=30).read();assert hashlib.sha256(b).hexdigest()==item['sha256'],name;p.parent.mkdir(parents=True,exist_ok=True);p.write_bytes(b)
print('Pinned audio reference sources match')
