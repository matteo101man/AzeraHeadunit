"""ChatGPT page (ui/chat.c): compile the page's real code for the PC with stand-ins for
the microphone, the cloud worker hand-off and drawing (tests/chat-host.c). Checks
tap-to-talk, the Microphone page's boost, answers, play/sync/download actions, errors,
the 8 s limit, time-out, loading a conversation, New chat, scrolling and leaving.

  python validate-chat-page.py      -> build/chat-page/validation.json
"""
from pathlib import Path
import hashlib, json, subprocess, sys
HERE = Path(__file__).resolve().parent
ZIG = HERE.parents[1] / 'analysis/collector-tools/ziglang/zig.exe'
out = HERE / 'build/chat-page'; out.mkdir(parents=True, exist_ok=True)
exe = out / 'chat-host.exe'
subprocess.run([str(ZIG), 'cc', '-O1', '-fshort-wchar', '-Wno-unused-function', '-o', str(exe), str(HERE / 'tests/chat-host.c')], check=True)
r = subprocess.run([str(exe), str(out)], capture_output=True, text=True)
print(r.stdout)
checks = [l[5:] for l in r.stdout.splitlines() if l.startswith('ok   ')]
failed = [l for l in r.stdout.splitlines() if l.startswith('FAIL')]
files = ['ui/chat.c', 'tests/chat-host.c']
report = dict(passed=r.returncode == 0 and not failed, checks=checks, failed=failed,
              sourceSHA256={f: hashlib.sha256((HERE / f).read_bytes()).hexdigest() for f in files},
              scope='ui/chat.c compiled for the host with stand-ins; page logic only. Not the ARM build, the real microphone, the cloud worker or the car.')
(out / 'validation.json').write_text(json.dumps(report, indent=2) + '\n')
sys.exit(0 if report['passed'] else 1)
