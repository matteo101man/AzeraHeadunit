"""Report candidate Git paths/sizes and possible secrets, never secret values."""
from pathlib import Path
import collections,json,re,subprocess
root=Path(__file__).resolve().parent.parent
paths=[Path(p.decode('utf-8')) for p in subprocess.check_output(['git','ls-files','--others','--exclude-standard','-z'],cwd=root).split(b'\0') if p]
totals=collections.defaultdict(lambda:dict(files=0,bytes=0));large=[];findings=[];nested=[]
pattern=re.compile(rb'-----BEGIN (?:RSA |EC |OPENSSH )?PRIVATE KEY-----|gh[pousr]_[A-Za-z0-9]{30,}|github_pat_[A-Za-z0-9_]{30,}|sk-proj-[A-Za-z0-9_-]{30,}|<key>(?:HostPrivateKey|RootPrivateKey|EscrowBag)</key>')
for p in paths:
 full=root/p
 if full.is_dir():nested.append(p.as_posix());continue
 n=full.stat().st_size;key=p.parts[0];totals[key]['files']+=1;totals[key]['bytes']+=n;large.append((n,p.as_posix()))
 if n<30000000 and pattern.search(full.read_bytes()):findings.append(p.as_posix())
print(json.dumps(dict(files=len(paths),bytes=sum(t['bytes'] for t in totals.values()),totals=totals,largest=sorted(large,reverse=True)[:12],possibleSecretFiles=findings,nestedRepositories=nested),indent=2))
