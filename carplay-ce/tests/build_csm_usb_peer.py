"""Link unchanged Rust CSM/link engines into the private USB interoperability peer."""
from pathlib import Path
import hashlib,json,subprocess
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;OUT=HERE/'build/csm-usb-peer';OUT.mkdir(parents=True,exist_ok=True)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
meta_path=HERE/'build/csm-tests/oracle-build.json';meta=json.loads(meta_path.read_text());assert meta['passed'];pins=dict(meta['sourceSHA256'])
lib=HERE/'build/csm-tests/libiap2_csm.rlib';assert sha(lib)==meta['librarySHA256']
up=ROOT/'analysis/carplay-research/livi/native/crates/iap2-link/src/lib.rs';manifest=json.loads((ROOT/'analysis/carplay-research/livi-sources.json').read_text());assert sha(up)==manifest['files']['native/crates/iap2-link/src/lib.rs']['sha256']
source=HERE/'tests/csm-usb-peer.rs';(OUT/'peer.rs').write_text(source.read_text().replace('@@LINK@@',up.as_posix()));exe=OUT/'csm-usb-peer.exe'
for p in [meta_path,lib,up,source,Path(__file__)]:pins[str(p.relative_to(ROOT))]=sha(p)
r=subprocess.run(['rustc','--edition=2024','-O','-Awarnings',str(OUT/'peer.rs'),'--extern','iap2_csm='+str(lib),'-o',str(exe)],capture_output=True);assert not r.returncode,r.stderr.decode(errors='replace')
assert all(sha(ROOT/name)==digest for name,digest in pins.items())
report=dict(passed=True,upstreamCommit=manifest['commit'],sourceSHA256=pins,executableSHA256=sha(exe),upstreamEnginesUnmodified=True,realCredentialsUsed=False)
(OUT/'build.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
