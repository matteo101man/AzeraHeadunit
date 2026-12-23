"""Internet radio globe (ui/radio-globe.c): compile the page's real code for the PC with
stand-ins for the UI calls (tests/globe-host.c), render three views and check
projection, tap-to-country, drag-to-spin, the date line/poles and station playback.

  python validate-radio-globe.py      -> build/radio-globe/validation.json (+ PPM renders)
"""
from pathlib import Path
import hashlib, json, subprocess, sys
HERE = Path(__file__).resolve().parent
ZIG = HERE.parents[1] / 'analysis/collector-tools/ziglang/zig.exe'
out = HERE / 'build/radio-globe'; out.mkdir(parents=True, exist_ok=True)
exe = out / 'globe-host.exe'
subprocess.run([str(ZIG), 'cc', '-O1', '-fshort-wchar', '-Wno-unused-function', '-o', str(exe), str(HERE / 'tests/globe-host.c')], check=True)
r = subprocess.run([str(exe), str(out)], capture_output=True, text=True)
print(r.stdout)
checks = [l[5:] for l in r.stdout.splitlines() if l.startswith('ok   ')]
failed = [l for l in r.stdout.splitlines() if l.startswith('FAIL')]
files = ['ui/radio-globe.c', 'ui/globe-data.h', 'ui/make-globe-data.py', 'tests/globe-host.c']
report = dict(passed=r.returncode == 0 and not failed, checks=checks, failed=failed,
              sourceSHA256={f: hashlib.sha256((HERE / f).read_bytes()).hexdigest() for f in files},
              scope='ui/radio-globe.c compiled for the host with stand-in UI calls; rendering, projection and touch logic only. Not the ARM build, GDI, or the car.')
(out / 'validation.json').write_text(json.dumps(report, indent=2) + '\n')
sys.exit(0 if report['passed'] else 1)
