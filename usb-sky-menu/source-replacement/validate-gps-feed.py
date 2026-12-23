"""2.0.20 GPS reader (ui/gps-feed.c): build the real reader against a fake DrFish
image (tests/gps-feed-host.c) and run it. Covers the five code anchors, the
two-read torn-copy guard, double decoding without FP, the Information page
text, the decode_hbm.py log format and refusing an unknown DrFish build."""
from pathlib import Path
import subprocess, sys, json, hashlib
HERE = Path(__file__).resolve().parent
ZIG = HERE.parents[1] / 'analysis/collector-tools/ziglang/zig.exe'
out = HERE / 'build/gps-feed'; out.mkdir(parents=True, exist_ok=True)
exe = out / 'gps-feed-host.exe'
subprocess.run([str(ZIG), 'cc', '-O1', '-fshort-wchar', '-Wno-unused-function', '-o', str(exe), str(HERE / 'tests/gps-feed-host.c')], check=True)
r = subprocess.run([str(exe)], capture_output=True, text=True, cwd=out)
print(r.stdout)
d = subprocess.run([sys.executable, '-I', str(HERE.parents[1] / 'analysis/navigation/gps/decode_hbm.py'), str(out / 'gps-feed.bin')], capture_output=True, text=True)
print('decode_hbm.py exit', d.returncode)
print(d.stdout[-1500:], d.stderr[-800:])
ok_decode = d.returncode == 0 and '37.33' in d.stdout
files = ['ui/gps-feed.c', 'tests/gps-feed-host.c']
(HERE / 'gps-feed-validation.json').write_text(json.dumps({'passed': r.returncode == 0 and 'ALL PASS' in r.stdout and ok_decode,
    'sources': {f: hashlib.sha256((HERE / f).read_bytes()).hexdigest() for f in files}, 'hardwareTested': False}, indent=2))
sys.exit(0 if r.returncode == 0 and 'ALL PASS' in r.stdout and ok_decode else 1)
