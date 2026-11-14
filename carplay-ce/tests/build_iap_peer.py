"""Build an independent host peer directly from the unchanged pinned Rust code."""
from pathlib import Path
import hashlib,json,subprocess
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;OUT=HERE/'build/iap-tests';OUT.mkdir(parents=True,exist_ok=True)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
up=ROOT/'analysis/carplay-research/livi/native/crates/iap2-link/src/lib.rs';manifest=json.loads((ROOT/'analysis/carplay-research/livi-sources.json').read_text())
assert manifest['files']['native/crates/iap2-link/src/lib.rs']['sha256']==sha(up)
source=HERE/'tests/iap-link-peer.rs';(OUT/'peer.rs').write_text(source.read_text().replace('@@UPSTREAM@@',up.as_posix()))
r=subprocess.run(['rustc','--edition=2024','-O','-Awarnings',str(OUT/'peer.rs'),'-o',str(OUT/'iap-peer.exe')],capture_output=True);assert not r.returncode,r.stderr.decode(errors='replace')
files=[source,up,ROOT/'analysis/carplay-research/livi-sources.json',Path(__file__)]
report=dict(passed=True,upstreamCommit=manifest['commit'],sourceSHA256={str(p.relative_to(ROOT)):sha(p) for p in files},executableSHA256=sha(OUT/'iap-peer.exe'))
(OUT/'peer-build.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
