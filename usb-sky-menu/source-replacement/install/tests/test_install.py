"""Host tests for the G Market boot launcher, signed updates and rollback.

Builds install/boot.c natively for Windows (zig cc, IA_HOST_TEST) together with
fake GMarket.exe / HGaMedia.exe programs, then runs each boot scenario in its own
temporary root that mimics the head unit (\\DiskA3, \\DiskA, \\DiskB).
Run: python usb-sky-menu/source-replacement/install/tests/test_install.py
"""
from pathlib import Path
import hashlib, os, shutil, struct, subprocess, sys, tempfile
from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey
from cryptography.hazmat.primitives import serialization

HERE = Path(__file__).resolve().parent; INSTALL = HERE.parent; ROOT = INSTALL.parents[2]
ZIG = ROOT / 'analysis/collector-tools/ziglang/zig.exe'
sys.path.insert(0, str(INSTALL)); import make_update
OUT = Path(tempfile.mkdtemp(prefix='gm-install-test-')); BIN = OUT / 'bin'; BIN.mkdir()

def cc(sources, out, defines=(), extra=()):
    cmd = [str(ZIG), 'cc', '-target', 'x86_64-windows-gnu', '-O1', '-Wall', '-Wno-unused-function', '-o', str(out)] + [f'-D{d}' for d in defines] + list(extra) + [str(s) for s in sources]
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode: sys.exit(r.stdout + r.stderr)
    return out

failures = []
def check(name, cond, detail=''):
    print(('PASS ' if cond else 'FAIL ') + name + ('' if cond else f'  [{detail}]'))
    if not cond: failures.append(name)

# ---------- crypto ----------
crypto = cc([HERE / 'crypto_host.c'], BIN / 'crypto_host.exe')
lines = []
rfc = [('d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a',
        'e5564300c360ac729086e2cc806e828a84877f1eb8e5d974d873e065224901555fb8821590a33bacc61e39701cf9b46bd25bf5f0595bbe24655141438e7a100b', '-'),
       ('3d4017c3e843895a92b70aa74d1b7ebc9c982ccf2ec4968cc0cd55f12af4660c',
        '92a009a9f0d4cab8720e820b5f642540a2b27b5416503f8fb3762223ebdb69da085ac1e43e15996e458f3613d0f11d8c387b2eaeb4302aeeb00d291612bb0c00', '72')]
for pk, sig, msg in rfc: lines.append(f'{pk} {sig} {msg} 1')
for i in range(300):
    k = Ed25519PrivateKey.generate(); pk = k.public_key().public_bytes(serialization.Encoding.Raw, serialization.PublicFormat.Raw)
    msg = os.urandom(32 if i % 3 else (i % 64)); sig = k.sign(msg)
    lines.append(f'{pk.hex()} {sig.hex()} {msg.hex() or "-"} 1')
    bad = bytearray(sig); bad[i % 64] ^= 1 << (i % 8)
    lines.append(f'{pk.hex()} {bytes(bad).hex()} {msg.hex() or "-"} 0')
    if msg:
        m2 = bytearray(msg); m2[0] ^= 0x80; lines.append(f'{pk.hex()} {sig.hex()} {bytes(m2).hex()} 0')
for n in (0, 1, 55, 56, 63, 64, 65, 119, 200):
    m = os.urandom(n); lines.append(f'sha256 {m.hex() or "-"} {hashlib.sha256(m).hexdigest()} x')
(OUT / 'vectors.txt').write_text('\n'.join(lines) + '\n')
r = subprocess.run([str(crypto), str(OUT / 'vectors.txt')], capture_output=True, text=True)
check('Ed25519 + SHA-256 against RFC 8032 and 900+ generated cases', r.returncode == 0, r.stdout[-400:])

# ---------- boot launcher ----------
boot = cc([HERE / 'boot_host.c'], BIN / 'boot_host.exe')
app1 = cc([HERE / 'fake_app.c'], BIN / 'app1.exe', ['ROLE="app"', 'VERSION="1"'])
app2 = cc([HERE / 'fake_app.c'], BIN / 'app2.exe', ['ROLE="app"', 'VERSION="2"'])
factory = cc([HERE / 'fake_app.c'], BIN / 'factory.exe', ['ROLE="factory"', 'VERSION="f"'])
KEY = Ed25519PrivateKey.generate()   # test key; the launcher under test must accept it
PUB = KEY.public_key().public_bytes(serialization.Encoding.Raw, serialization.PublicFormat.Raw)

def man(version, files):
    return make_update.manifest_text(version, [(n, d) for n, d in files])

def layout(name, behavior='healthy'):
    r = OUT / name; r.mkdir()
    gm = r / 'DiskA3/GMarket'; gm.mkdir(parents=True); (r / 'DiskA/Application/AV').mkdir(parents=True); (r / 'DiskB').mkdir()
    shutil.copy(factory, r / 'DiskA/Application/AV/HGaMedia.exe')
    files = [('GMarket.exe', app1.read_bytes()), ('behavior.txt', behavior.encode())]
    for n, d in files: (gm / n).write_bytes(d)
    (gm / 'manifest.txt').write_bytes(man('1', files))
    return r

def bundle(path, version, files, key=KEY, tamper=False):
    data = make_update.build(version, [], path, key) if False else None
    m = man(version, files); body = make_update.MAGIC + struct.pack('<I', len(m)) + m + b''.join(d for _, d in files)
    sig = key.sign(hashlib.sha256(body).digest())
    blob = bytearray(body + sig)
    if tamper: blob[len(m) + 20] ^= 1
    Path(path).parent.mkdir(parents=True, exist_ok=True); Path(path).write_bytes(bytes(blob))

def run(r, timeout=90):
    env = dict(os.environ, FAKE_ROOT=str(r))
    p = subprocess.run([str(boot), str(r)], env=env, capture_output=True, text=True, timeout=timeout)
    runs = (r / 'runs.log').read_text().split('\n') if (r / 'runs.log').exists() else []
    return [x for x in runs if x], (r / 'DiskB/GMarketLogs/boot.log').read_text(errors='replace') if (r / 'DiskB/GMarketLogs/boot.log').exists() else ''

# The launcher is built with the repo's real public key; rebuild a test variant with the test key.
test_inc = OUT / 'inc'; test_inc.mkdir()
(test_inc / 'update-key.h').write_text(make_update.public_header(PUB))
for h in ('common.h', 'update.h', 'isv.h', 'ops-logs.h', 'bt-bridge.h', 'net-bridge.h', 'ops-startup.h', 'syscfg.h', 'boot.c'): shutil.copy(INSTALL / h, test_inc)
(test_inc / 'boot_host.c').write_text((HERE / 'boot_host.c').read_text().replace('../boot.c', 'boot.c'))
boot = cc([test_inc / 'boot_host.c'], BIN / 'boot_test_key.exe')

r = layout('normal'); runs, log = run(r)
check('healthy G Market runs; 3 quick exits fall back to factory', runs == ['app 1 healthy'] * 3 + ['factory f factory'], runs)
check('boot.pending cleared after healthy start', not (r / 'DiskA3/GMarket/boot.pending').exists())

r = layout('usbflag'); (r / 'DiskB/AZERA-RESTORE-FACTORY.txt').write_text('x'); runs, _ = run(r)
check('USB restore flag starts factory HGaMedia only', runs == ['factory f factory'], runs)

r = layout('crash', 'crash'); runs, log = run(r)
check('two crashed starts fall back to factory', runs == ['app 1 crash', 'app 1 crash', 'factory f factory'], runs)
runs2, _ = run(r)
check('next boot after two failures goes straight to factory', runs2[len(runs):] == ['factory f factory'], runs2)
hist = (r / 'DiskB/GMarketLogs/history.txt').read_text(errors='replace') if (r / 'DiskB/GMarketLogs/history.txt').exists() else ''
check('crashed starts copy logs to the USB stick automatically', (r / 'DiskB/GMarketLogs/state.txt').exists() and 'stopped before it was up, exit code 0x00000003' in hist, hist)
check('automatic copies are rate-limited (2nd crash within the gap is skipped)', hist.count('GMarketBoot:') == 1 and 'logs not copied (limit)' in log, (hist, log[-400:]))

r = layout('logrequest', 'requestlogs'); runs, log = run(r)
hist = (r / 'DiskB/GMarketLogs/history.txt').read_text(errors='replace') if (r / 'DiskB/GMarketLogs/history.txt').exists() else ''
check('G Market log request (collect-logs.txt) is copied once and removed', 'car link not ready (test)' in hist and not (r / 'DiskA3/GMarket/collect-logs.txt').exists(), (hist, log[-300:]))

import time
r = layout('freeze', 'freeze'); t0 = time.time(); runs, log = run(r); took = time.time() - t0
hist = (r / 'DiskB/GMarketLogs/history.txt').read_text(errors='replace') if (r / 'DiskB/GMarketLogs/history.txt').exists() else ''
check('frozen G Market: logs copied with the frozen page', 'not responding (screen frozen) on page 24' in hist, (hist, log[-500:]))
check('frozen G Market is ended and started again (not left frozen)', runs[:2] == ['app 1 freeze', 'app 1 freeze'] and 'ending the frozen G Market' in log and took < 60, (runs, took))

r = layout('nousb', 'crash'); shutil.rmtree(r / 'DiskB'); runs, log = run(r)
check('no USB stick: nothing copied, no error', 'logs copied' not in log and 'log copy failed' not in log, log[-300:])

r = layout('stage', 'crash'); (r / 'DiskA3/GMarket/car-key.txt').write_text('ab' * 32 + '\r\n'); runs, log = run(r)
st = r / 'DiskA3/GMarket/logstage'
check('with a car key, a crash also stages the logs for the cloud upload', (st / 'ready.txt').exists() and (st / 'state.txt').exists() and 'logs staged for the cloud upload' in log, log[-500:])
check('car-key.txt is never copied with the logs (stage or USB)', not [f for f in list(st.glob('*')) + list((r / 'DiskB/GMarketLogs').glob('*')) if 'car-key' in f.name.lower()])

r = layout('corrupt'); (r / 'DiskA3/GMarket/GMarket.exe').write_bytes(app1.read_bytes() + b'x'); runs, log = run(r)
check('corrupted GMarket.exe is never run (factory instead)', runs == ['factory f factory'], runs)

r = layout('update'); bundle(r / 'DiskA3/GMarketInbox/v2.azup', '2', [('GMarket.exe', app2.read_bytes())]); runs, log = run(r)
check('signed inbox bundle is applied and the new version runs', runs[:1] == ['app 2 healthy'], runs)
check('applied update committed (no rollback journal left)', not (r / 'DiskA3/GMarket/prev/applied.txt').exists() and not (r / 'DiskA3/GMarket/boot.trial').exists(), log[-600:])
check('installed manifest now says version 2', 'version=2' in (r / 'DiskA3/GMarket/manifest.txt').read_text())
check('bundle removed from inbox after applying', not (r / 'DiskA3/GMarketInbox/v2.azup').exists())

r = layout('tampered'); bundle(r / 'DiskA3/GMarketInbox/v2.azup', '2', [('GMarket.exe', app2.read_bytes())], tamper=True); runs, log = run(r)
check('tampered bundle rejected; old version runs', runs[:1] == ['app 1 healthy'] and (r / 'DiskA3/GMarketInbox/v2.azup.rejected').exists(), runs)

r = layout('wrongkey'); bundle(r / 'DiskA3/GMarketInbox/v2.azup', '2', [('GMarket.exe', app2.read_bytes())], key=Ed25519PrivateKey.generate()); runs, log = run(r)
check('bundle signed by another key rejected', runs[:1] == ['app 1 healthy'] and 'not valid' in log, log[-300:])

r = layout('selfreplace'); bundle(r / 'DiskA3/GMarketInbox/v2.azup', '2', [('GMarketBoot.exe', b'MZ evil')]); runs, log = run(r)
check('bundle that targets GMarketBoot.exe rejected', runs[:1] == ['app 1 healthy'] and 'GMarketBoot' in log, log[-300:])

r = layout('downgrade'); (r / 'DiskA3/GMarket/manifest.txt').write_bytes(man('1.10', [('GMarket.exe', app1.read_bytes()), ('behavior.txt', b'healthy')]))
bundle(r / 'DiskA3/GMarketInbox/v19.azup', '1.9', [('GMarket.exe', app2.read_bytes())]); runs, log = run(r)
check('older signed bundle (1.9 < installed 1.10) refused; installed version runs', runs[:1] == ['app 1 healthy'] and (r / 'DiskA3/GMarketInbox/v19.azup.rejected').exists() and 'downgrade refused' in log, (runs, log[-400:]))
check('refused downgrade left the installed manifest alone', 'version=1.10' in (r / 'DiskA3/GMarket/manifest.txt').read_text())

r = layout('badupdate'); bundle(r / 'DiskA3/GMarketInbox/v2.azup', '2', [('GMarket.exe', app2.read_bytes()), ('behavior.txt', b'crash')]); runs, log = run(r)
check('crashing update rolled back to the previous version', runs[:3] == ['app 2 crash', 'app 2 crash', 'app 1 healthy'], (runs, log[-900:]))
check('rollback restored old manifest and files', 'version=1' in (r / 'DiskA3/GMarket/manifest.txt').read_text() and (r / 'DiskA3/GMarket/GMarket.exe').read_bytes() == app1.read_bytes())


r = layout('restartupdate', 'update'); bundle(r / 'DiskA3/GMarketInbox/v2.azup', '2', [('GMarket.exe', app2.read_bytes()), ('behavior.txt', b'healthy')])
(r / 'DiskA3/GMarketInbox').rename(r / 'DiskA3/held')   # bundle arrives while v1 is running
import threading
def deliver():
    import time; time.sleep(1.0); (r / 'DiskA3/held').rename(r / 'DiskA3/GMarketInbox')
threading.Thread(target=deliver).start(); runs, log = run(r)
check('"restart to update" exit code applies a bundle that arrived while running', runs[:2] == ['app 1 update', 'app 2 healthy'], runs)

r = layout('interrupted'); gm = r / 'DiskA3/GMarket'; (gm / 'prev').mkdir()
shutil.copy(gm / 'manifest.txt', gm / 'prev/manifest.txt'); (gm / 'prev/applied.txt').write_bytes(man('2', [('GMarket.exe', app2.read_bytes())]))
shutil.move(gm / 'GMarket.exe', gm / 'prev/GMarket.exe'); (gm / 'GMarket.exe').write_bytes(app2.read_bytes())   # power cut mid-apply
runs, log = run(r)
check('update interrupted by a power cut is undone at next boot', runs[:1] == ['app 1 healthy'] and 'interrupted' in log, runs)

# ---------- ISV seat: UComH started HGaMedia, then \DiskA3\Isv\MatWindowsCE_ha.exe ----------
running = cc([HERE / 'fake_app.c'], BIN / 'running.exe', ['ROLE="hga"', 'VERSION="r"'])
import time
def hga(r):
    """A 'HGaMedia.exe' that UComH already started and that stays until closed."""
    d = r / 'live'; d.mkdir(exist_ok=True); exe = d / 'HGaMedia.exe'
    if not exe.exists(): shutil.copy(running, exe); (d / 'behavior.txt').write_text('running')
    return subprocess.Popen([str(exe)], env=dict(os.environ, FAKE_ROOT=str(r)))
def run_isv(r, timeout=90):
    isv = r / 'DiskA3/Isv'; isv.mkdir(parents=True, exist_ok=True); shutil.copy(boot, isv / 'MatWindowsCE_ha.exe')
    p = subprocess.run([str(isv / 'MatWindowsCE_ha.exe'), str(r)], env=dict(os.environ, FAKE_ROOT=str(r)), capture_output=True, text=True, timeout=timeout)
    runs = [x for x in (r / 'runs.log').read_text().split('\n') if x and not x.startswith('hga ')] if (r / 'runs.log').exists() else []
    return runs, (r / 'DiskB/GMarketLogs/boot.log').read_text(errors='replace') if (r / 'DiskB/GMarketLogs/boot.log').exists() else ''
def gone(p, wait=3.0):
    t = time.time()
    while p.poll() is None and time.time() - t < wait: time.sleep(0.1)
    alive = p.poll() is None
    if alive: p.kill()
    return not alive

r = layout('isv'); h = hga(r); runs, log = run_isv(r)
check('ISV seat: running HGaMedia is closed, then G Market runs in Media mode', gone(h) and runs[:1] == ['app 1 healthy'] and 'factory media app closed' in log, (runs, log[-500:]))
check('ISV seat: fallback after closing HGaMedia starts it again', runs == ['app 1 healthy'] * 3 + ['factory f factory'], runs)
check('ISV seat: log names the seat', 'ISV slot' in log)

r = layout('isv-usb'); (r / 'DiskB/AZERA-RESTORE-FACTORY.txt').write_text('x'); h = hga(r); runs, log = run_isv(r)
check('ISV seat: USB restore flag leaves HGaMedia running and starts nothing', not gone(h, 1.0) and runs == [], (runs, log[-300:]))

r = layout('isv-factorymode'); (r / 'DiskA3/GMarket/factory-mode.txt').write_text('factory'); h = hga(r); runs, log = run_isv(r)
check('ISV seat: factory-mode.txt (Restore factory) leaves HGaMedia alone', not gone(h, 1.0) and runs == [] and 'factory-mode' in log, (runs, log[-300:]))

r = layout('avseat-factorymode'); (r / 'DiskA3/GMarket/factory-mode.txt').write_text('factory'); runs, _ = run(r)
check('AV seat: factory-mode.txt starts the factory HGaMedia', runs == ['factory f factory'], runs)

r = layout('isv-crash', 'crash'); h = hga(r); runs, log = run_isv(r)
check('ISV seat: two crashes start HGaMedia again', gone(h) and runs == ['app 1 crash', 'app 1 crash', 'factory f factory'], runs)
runs2, log2 = run_isv(r); h = None
check('ISV seat: next boot after two failures leaves HGaMedia alone', runs2[len(runs):] == [] and 'leaving the factory HGaMedia running' in log2, (runs2, log2[-300:]))

r = layout('isv-corrupt'); (r / 'DiskA3/GMarket/GMarket.exe').write_bytes(app1.read_bytes() + b'x'); h = hga(r); runs, log = run_isv(r)
check('ISV seat: damaged G Market never runs; the closed HGaMedia is started again', gone(h) and runs == ['factory f factory'] and 'failed verification' in log, runs)

r = layout('isv-none'); runs, log = run_isv(r)
check('ISV seat: no HGaMedia at all -> G Market starts after the wait', runs[:1] == ['app 1 healthy'] and 'never started' in log, log[-300:])

r = layout('isv-comeback'); h = hga(r)
def restart_hga():
    time.sleep(3.5); global h2; h2 = hga(r)
h2 = None; t = threading.Thread(target=restart_hga); t.start(); runs, log = run_isv(r); t.join()
check('ISV seat: HGaMedia restarted while G Market runs is closed again', h2 is not None and gone(h2) and 'came back' in log, log[-500:])

# ---------- installer modules (systemCfg switch, startup restart flow, file operations) ----------
FACTORY_CFG = ROOT / 'My Device/DiskA/application/systemCfg.xml'
for src, args in (('syscfg_host.c', [str(FACTORY_CFG)]), ('startup_host.c', None), ('files_host.c', None), ('isv_host.c', None)):
    exe = cc([HERE / src], BIN / src.replace('.c', '.exe'), extra=['-luser32'])
    root = OUT / ('root-' + src[:-2]); root.mkdir()
    if src == 'isv_host.c':   # the car's own factory Bluetooth files, for Setup's bridge install (bt-bridge.h)
        bt = root / 'DiskA/Application/BT'; bt.mkdir(parents=True)
        for f in (ROOT / 'My Device/DiskA/application/BT').iterdir():
            if f.is_file() and f.suffix.lower() != '.gcf': shutil.copyfile(f, bt / f.name)
    argv = [str(exe)] + (args if args else [str(root)] + ([str(FACTORY_CFG)] if src == 'startup_host.c' else []))
    r = subprocess.run(argv, capture_output=True, text=True)
    for line in r.stdout.splitlines():
        if line.startswith(('PASS', 'FAIL')): check(src[:-7] + ': ' + line[5:].split('  -> ')[0], line.startswith('PASS'), line)

print(f'\n{len(failures)} failure(s)'); shutil.rmtree(OUT, ignore_errors=True); sys.exit(1 if failures else 0)
