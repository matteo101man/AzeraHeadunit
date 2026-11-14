"""Fresh reference engines per USB epoch, continuous file-transport cursors."""
from pathlib import Path
import hashlib,json,subprocess
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;OUT=HERE/'build/receiver-owner-peer';OUT.mkdir(parents=True,exist_ok=True)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
meta_path=HERE/'build/csm-tests/oracle-build.json';meta=json.loads(meta_path.read_text());assert meta['passed'];pins=dict(meta['sourceSHA256'])
lib=HERE/'build/csm-tests/libiap2_csm.rlib';assert sha(lib)==meta['librarySHA256']
up=ROOT/'analysis/carplay-research/livi/native/crates/iap2-link/src/lib.rs';manifest=json.loads((ROOT/'analysis/carplay-research/livi-sources.json').read_text());assert sha(up)==manifest['files']['native/crates/iap2-link/src/lib.rs']['sha256']
source=HERE/'tests/csm-usb-peer.rs';text=source.read_text();old='(0u32,0u32,0usize,0u32,0u32)';assert text.count(old)==1
text=text.replace(old,'(a[2].parse::<u32>().unwrap(),a[3].parse::<u32>().unwrap(),0usize,0u32,0u32)')
generated=OUT/'peer.rs';generated.write_text(text.replace('@@LINK@@',up.as_posix()));exe=OUT/'receiver-owner-peer.exe'
for p in [meta_path,lib,up,source,generated,Path(__file__)]:pins[str(p.relative_to(ROOT))]=sha(p)
r=subprocess.run(['rustc','--edition=2024','-O','-Awarnings',str(generated),'--extern','iap2_csm='+str(lib),'-o',str(exe)],capture_output=True);assert r.returncode==0,r.stderr.decode(errors='replace')
report=dict(passed=True,upstreamCommit=manifest['commit'],sourceSHA256=pins,executableSHA256=sha(exe),upstreamEnginesUnmodified=True,transportCursorArgumentsOnly=True,realCredentialsUsed=False)
(OUT/'build.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
