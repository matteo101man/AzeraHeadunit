"""Build unchanged pinned mfid handler; fixture coprocessor and explicit IO only."""
from pathlib import Path
import hashlib,json,subprocess
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;OUT=HERE/'build/mfi-tests';OUT.mkdir(parents=True,exist_ok=True)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
up=ROOT/'analysis/carplay-research/livi';manifest_path=up.parent/'livi-sources.json';manifest=json.loads(manifest_path.read_text());crate=up/'native/crates/iap2-mfi/src'
files=[crate/n for n in ['lib.rs','ncm.rs','server.rs']]
for p in files:assert sha(p)==manifest['files'][p.relative_to(up).as_posix()]['sha256'],str(p)
shim=HERE/'tests/mfi-net-shim.rs';source=HERE/'tests/mfi-reference.rs';net=OUT/'liblivi_net.rlib';lib=OUT/'libiap2_mfi.rlib';exe=OUT/'mfi-reference.exe'
for cmd in [['rustc','--edition=2024','--crate-name=livi_net','--crate-type=rlib','-O',str(shim),'-o',str(net)],['rustc','--edition=2024','--crate-name=iap2_mfi','--crate-type=rlib','-O','-Awarnings',str(crate/'lib.rs'),'--extern','livi_net='+str(net),'-o',str(lib)],['rustc','--edition=2024','-O','-Awarnings',str(source),'--extern','iap2_mfi='+str(lib),'-L','dependency='+str(OUT),'-o',str(exe)]]:
 r=subprocess.run(cmd,capture_output=True);assert not r.returncode,r.stderr.decode(errors='replace')
files += [manifest_path,shim,source,Path(__file__)]
report=dict(passed=True,upstreamCommit=manifest['commit'],sourceSHA256={str(p.relative_to(ROOT)):sha(p) for p in files},executableSHA256=sha(exe),upstreamHandlerUnmodified=True,fixtureCoprocessor=True,realCredentialsUsed=False)
(OUT/'reference-build.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
