"""Validate ui/decades-radio.c on host (parser, live-clock seek continuity,
multi-day golden-ratio anti-repetition, RTC reset fallback, UI filtering & tuning).

  python validate-decades-radio.py -> build/decades-radio/validation.json
"""
from pathlib import Path
import hashlib, json, subprocess, sys

HERE = Path(__file__).resolve().parent
ZIG = HERE.parents[1] / "analysis/collector-tools/ziglang/zig.exe"
out = HERE / "build/decades-radio"
out.mkdir(parents=True, exist_ok=True)
exe = out / "decades-host.exe"
subprocess.run(
    [str(ZIG), "cc", "-O1", "-fshort-wchar", "-Wno-unused-function",
     "-o", str(exe), str(HERE / "tests/decades-host.c")],
    check=True,
)
r = subprocess.run([str(exe)], capture_output=True, text=True)
print(r.stdout)
if r.stderr:
    print(r.stderr)
checks = [l[5:] for l in r.stdout.splitlines() if l.startswith("ok   ")]
failed = [l for l in r.stdout.splitlines() if l.startswith("FAIL")]
files = ["ui/decades-radio.c", "tests/decades-host.c"]
report = dict(
    passed=r.returncode == 0 and not failed and len(checks) >= 8,
    checks=checks,
    failed=failed,
    sourceSHA256={f: hashlib.sha256((HERE / f).read_bytes()).hexdigest() for f in files},
    scope="ui/decades-radio.c compiled for host with stand-in UI/OS calls; parser, live clock, anti-repeat, and tap logic.",
)
(out / "validation.json").write_text(json.dumps(report, indent=2) + "\n")
sys.exit(0 if report["passed"] else 1)
