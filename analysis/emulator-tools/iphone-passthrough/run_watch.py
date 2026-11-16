"""Run run_live.py unattended and stop as soon as the outcome is known.

  python run_watch.py --done-file share/<file> --done-text "decode-test v1: done" --timeout 300 -- <run_live.py args>

Watches phys-host/azera-boot.log while the emulator runs and ends the run on:
  * a guest exception in any program other than known boot-time noise
    (prints the exception, PC/RA and the faulting module offset) -> exit 2
  * the emulator host halting/crashing (CERF fatal, host exception) -> exit 4
  * --done-text appearing in --done-file (path relative to the run's folder,
    e.g. share/GMarket/AzeraMusic.log) -> exit 0
  * --timeout seconds -> exit 3
Always kills cerf.exe and prints the run folder and the tail of the done file.
"""
from pathlib import Path
import argparse, subprocess, sys, time, re
HERE = Path(__file__).resolve().parent
LOG = HERE.parent / 'phys-host' / 'azera-boot.log'
RUNS = HERE.parents[1] / 'prototypes' / 'usb-startup'
# Boot-time faults the original ROM always produces in the emulator (system drivers).
BENIGN = ('udevice.exe', 'movidisk.dll', "'NK.EXE', VM-active=01770002")

ap = argparse.ArgumentParser()
ap.add_argument('--done-file'); ap.add_argument('--done-text'); ap.add_argument('--timeout', type=int, default=300)
ap.add_argument('--settle', type=int, default=0, help='extra seconds to keep running after done (e.g. to let audio play)')
ap.add_argument('rest', nargs=argparse.REMAINDER)
a = ap.parse_args()
rest = a.rest[1:] if a.rest[:1] == ['--'] else a.rest

def kill():
    subprocess.run(['taskkill', '/IM', 'cerf.exe', '/F'], capture_output=True)
kill(); time.sleep(2)
before = {p.name for p in RUNS.glob('phys-iphone-*')}
start = time.time()
proc = subprocess.Popen([sys.executable, str(HERE / 'run_live.py')] + rest, cwd=HERE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
run = None; offset = 0; result = 3; reason = 'timeout'; done_at = None; pending = []
while time.time() - start < a.timeout:
    time.sleep(1)
    if run is None:
        new = sorted(p for p in RUNS.glob('phys-iphone-*') if p.name not in before)
        if new: run = new[-1]
    if LOG.exists() and LOG.stat().st_mtime >= start:
        with LOG.open('rb') as f:
            f.seek(offset); chunk = f.read().decode('utf-8', 'replace'); offset = f.tell()
        lines = pending + chunk.split('\n'); pending = [lines.pop()] if lines and not chunk.endswith('\n') else []
        for i, line in enumerate(lines):
            if "Exception '" in line and not any(b in line for b in BENIGN):
                detail = next((l for l in lines[i + 1:i + 3] if 'PC=' in l), '')
                print('GUEST EXCEPTION:', line.split('UART3:')[-1].strip()); print('  ', detail.split('UART3:')[-1].strip())
                result, reason = 2, 'guest exception'; break
            if 'CERF is halting' in line or 'host exception' in line or 'CerfFatalExit' in line:
                print('EMULATOR HALTED:', line.strip()[:220]); result, reason = 4, 'emulator halted'; break
        if result in (2, 4): break
    if run is not None and a.done_file and a.done_text:
        df = run / a.done_file
        if df.exists() and a.done_text in df.read_text(errors='replace'):
            if done_at is None: done_at = time.time()
            if time.time() - done_at >= a.settle: result, reason = 0, 'done'; break
    if proc.poll() is not None and result == 3:
        result, reason = 4, 'emulator exited'; break
kill()
try: proc.wait(timeout=30)
except subprocess.TimeoutExpired: proc.kill()
print('RESULT:', reason, '| elapsed %ds' % (time.time() - start), '| run', run)
if run is not None and a.done_file and (run / a.done_file).exists():
    print('--- tail of', a.done_file); print('\n'.join((run / a.done_file).read_text(errors='replace').splitlines()[-12:]))
sys.exit(result)
