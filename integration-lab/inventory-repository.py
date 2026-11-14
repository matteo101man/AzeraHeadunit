"""Summarize local workspace sizes without reading file contents."""
from pathlib import Path
import json,os
root=Path(__file__).resolve().parent.parent;totals={};large=[]
for folder,dirs,files in os.walk(root):
 dirs[:]=[d for d in dirs if d!='.git']
 for name in files:
  p=Path(folder)/name
  try:n=p.stat().st_size
  except OSError:continue
  relative=p.relative_to(root);key=relative.parts[0];record=totals.setdefault(key,dict(files=0,bytes=0));record['files']+=1;record['bytes']+=n
  if n>=100000000:large.append(dict(path=relative.as_posix(),bytes=n))
print(json.dumps(dict(totals=totals,large=large),indent=2))
