"""Build pinned Monocypher pairing primitives for the CE ARMv4T toolchain."""
from pathlib import Path
import hashlib,json,subprocess
HERE=Path(__file__).resolve().parent;ROOT=HERE.parent;OUT=HERE/'build/crypto';OUT.mkdir(parents=True,exist_ok=True)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
manifest_path=HERE/'third_party/monocypher/manifest.json';meta=json.loads(manifest_path.read_text());assert meta['commit']=='ab2b16dd619ad5f6979a4fbe69cfa324a6fcc35f'
backend=manifest_path.parent/'src';sources=[HERE/'crypto.c',backend/'monocypher.c',backend/'optional/monocypher-ed25519.c']
inputs=[HERE/'crypto.c',HERE/'crypto.h',Path(__file__),manifest_path]
for name,record in meta['files'].items():
 p=manifest_path.parent/name;assert sha(p)==record['sha256'];inputs.append(p)
pins={str(p.relative_to(ROOT)):sha(p) for p in inputs};zig=ROOT/'analysis/collector-tools/ziglang/zig.exe';objects=[]
for i,p in enumerate(sources):
 obj=OUT/(str(i)+'-'+p.stem+'.o');cmd=[zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O2','-ffreestanding','-fshort-wchar','-fno-builtin','-fno-pic','-fno-stack-protector','-fno-unwind-tables','-fno-asynchronous-unwind-tables','-ffunction-sections','-fdata-sections','-I',backend,'-c',p,'-o',obj]
 r=subprocess.run([str(x) for x in cmd],capture_output=True);assert not r.returncode,r.stderr.decode(errors='replace');objects.append(obj)
archive=OUT/'libazera-crypto.a';subprocess.run([str(zig),'ar','rcs',str(archive),*[str(p) for p in objects]],check=True)
report=dict(passed=True,compiledARM=True,backendVersion=meta['version'],backendCommit=meta['commit'],sourceSHA256=pins,archive=str(archive),archiveSHA256=sha(archive),archiveBytes=archive.stat().st_size,objectCount=3,freestanding=True,entropyBackendImplemented=False,physicalPhoneTested=False)
(OUT/'build.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
