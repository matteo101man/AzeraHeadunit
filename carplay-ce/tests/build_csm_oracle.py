"""Build directly from the unchanged, hash-pinned LIVI CSM crate (no downloads)."""
from pathlib import Path
import hashlib,json,subprocess
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;OUT=HERE/'build/csm-tests';OUT.mkdir(parents=True,exist_ok=True)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
up=ROOT/'analysis/carplay-research/livi';manifest_path=up.parent/'livi-sources.json';manifest=json.loads(manifest_path.read_text());crate=up/'native/crates/iap2-csm/src'
files=sorted(crate.rglob('*.rs'))
for p in files:assert sha(p)==manifest['files'][p.relative_to(up).as_posix()]['sha256'],str(p)
rlib=OUT/'libiap2_csm.rlib';exe=OUT/'csm-oracle.exe';wrapper=HERE/'tests/csm-oracle.rs'
for cmd in [['rustc','--edition=2024','--crate-name=iap2_csm','--crate-type=rlib','-O','-Awarnings',str(crate/'lib.rs'),'-o',str(rlib)],['rustc','--edition=2024','-O','-Awarnings',str(wrapper),'--extern','iap2_csm='+str(rlib),'-o',str(exe)]]:
 r=subprocess.run(cmd,capture_output=True);assert not r.returncode,r.stderr.decode(errors='replace')
files += [manifest_path,wrapper,Path(__file__)]
report=dict(passed=True,upstreamCommit=manifest['commit'],sourceSHA256={str(p.relative_to(ROOT)):sha(p) for p in files},executableSHA256=sha(exe),librarySHA256=sha(rlib),upstreamUnmodified=True)
(OUT/'oracle-build.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
