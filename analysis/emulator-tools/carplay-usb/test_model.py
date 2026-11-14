from pathlib import Path
import hashlib,json,subprocess
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[2];BUILD=HERE/'build';BUILD.mkdir(exist_ok=True)
files=[HERE/name for name in ['musb_ep0.h','descriptors.h','test_model.cpp','test_model.py']]
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
pins={str(p.relative_to(ROOT)):sha(p) for p in files}
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
r=subprocess.run([str(zig),'c++','-std=c++17','-O2',str(HERE/'test_model.cpp'),'-o',str(BUILD/'test-model.exe')],capture_output=True)
assert r.returncode==0,r.stderr.decode(errors='replace')
r=subprocess.run([str(BUILD/'test-model.exe')],capture_output=True);assert not r.returncode,r.stderr.decode(errors='replace')
report=json.loads(r.stdout);assert report['passed'];report['sourceSHA256']=pins;report['executableSHA256']=sha(BUILD/'test-model.exe');assert all(sha(ROOT/name)==value for name,value in pins.items())
(BUILD/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(r.stdout.decode())
