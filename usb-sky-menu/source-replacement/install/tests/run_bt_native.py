"""Original-ROM emulator test of the Bluetooth bridge takeover (emulator only, never deployed).

tests/bt_take_test.c runs Setup's ia_bt_install() (RAM \\DiskA3\\GMarketBT, built
from the ORIGINAL \\DiskA\\Application\\BT files) and GMarketBoot's takeover
(bt-bridge.h), then starts the UComH stand-in (parrot-sim AbStartupProbe.exe),
which starts the ORIGINAL HGaPcomH.exe exactly as UComH's PATH_Bt would. COM4 is
the private Parrot CK5050P rules peer (parrot-host, rules-generated.txt).

Pass = HGaPcomH's own start of the factory btNeoP was blocked, the bridge copy
was the one btNeoP that ran, it registered with HGaPcomH (HGaPcomH then
registered C9 with "UComH"), drove the Parrot init chain to the end, and its
G Market endpoint answered.

  python usb-sky-menu/source-replacement/install/tests/run_bt_native.py [--factory-marker]
"""
from pathlib import Path
import argparse, atexit, hashlib, json, msvcrt, os, re, shutil, subprocess, sys, time
HERE = Path(__file__).resolve().parent; INSTALL = HERE.parent; SRCREP = INSTALL.parent; ROOT = INSTALL.parents[2]
EMU = ROOT / 'analysis/emulator-tools'; PARROT = ROOT / 'analysis/prototypes/parrot-sim'; BRIDGE = ROOT / 'analysis/prototypes/bt-owner-bridge'
ap = argparse.ArgumentParser(); ap.add_argument('--factory-marker', action='store_true', help='bt-factory.txt set: the takeover must stay out of the way'); ap.add_argument('--seconds', type=int, default=170); ap.add_argument('--trace', action='store_true', help=r'BT-TRACE.txt staged: the bridge must log module traffic to \DiskB\GMarketLogs'); a = ap.parse_args()

lease_path = SRCREP / 'build/native-host.lock'; lease_path.parent.mkdir(parents=True, exist_ok=True); lease = lease_path.open('a+b')
if lease_path.stat().st_size == 0: lease.write(b'0'); lease.flush()
lease.seek(0)
try: msvcrt.locking(lease.fileno(), msvcrt.LK_NBLCK, 1)
except OSError: sys.exit('another native runner holds ' + str(lease_path))
atexit.register(lambda: (lease.seek(0), msvcrt.locking(lease.fileno(), msvcrt.LK_UNLCK, 1), lease.close()))
q = subprocess.run(['powershell.exe', '-NoProfile', '-Command', "@(Get-Process cerf -ErrorAction SilentlyContinue).Count"], capture_output=True, text=True)
if q.stdout.strip() not in ('0', ''): sys.exit('CERF already running; refusing to share the host')

build = INSTALL / 'build'; build.mkdir(exist_ok=True); test_exe = build / 'BtTakeTest.exe'
src = HERE / 'bt_take_test.c'; headers = [INSTALL / 'common.h', INSTALL / 'bt-bridge.h']
os.utime(src, None)   # ce_build.py ignores #include changes
names = set(re.findall(r'extern\s+[^;\n]*?\b(\w+)\s*\(', ''.join(Path(h).read_text() for h in [src] + headers)))
r = subprocess.run([sys.executable, str(ROOT / 'iphone-usb/decoder/ce_build.py'), '--out', str(test_exe), '-O', 's', '--extra-imports', ','.join(sorted(names)), str(src)], capture_output=True, text=True)
if r.returncode: sys.exit(r.stdout[-2000:] + r.stderr[-2000:])

probe = PARROT / 'candidate/AbStartupProbe.exe'; abh = BRIDGE / 'candidate/ABH.dll'
assert probe.is_file() and abh.is_file()
share = EMU / 'virtual-DiskA'; assert share.is_dir()
factory_bt = ROOT / 'My Device/DiskA/application/BT'; share_bt = share / 'application/BT'
for f in factory_bt.iterdir():   # the share must hold the ORIGINAL factory files (earlier fixtures put a derived btNeoP there)
    if f.is_file() and f.suffix.lower() != '.gcf' and (not (share_bt / f.name).is_file() or (share_bt / f.name).read_bytes() != f.read_bytes()):
        shutil.copyfile(f, share_bt / f.name)
if (share_bt / 'ABH.dll').exists(): (share_bt / 'ABH.dll').unlink()
neo_sha = hashlib.sha256((share_bt / 'btNeoP.exe').read_bytes()).hexdigest()
assert neo_sha == '865589bf8d8014dbbde9c07253a125d4d368293c718197a70a4660971d31536b', neo_sha
for n in ('btbridge',):   # the stand-in's optional UComH script folder
    (share / '__btbridge').mkdir(exist_ok=True)
    if (share / '__btbridge/ucom-script.txt').exists(): (share / '__btbridge/ucom-script.txt').unlink()
stage = share / '__bttake'
if stage.exists(): shutil.rmtree(stage)
stage.mkdir(); (stage / 'root/DiskA3').mkdir(parents=True); (stage / 'emulator-only.txt').write_text('Azera emulator fixture\n')
shutil.copyfile(test_exe, stage / 'BtTakeTest.exe'); shutil.copyfile(abh, stage / 'ABH.dll'); shutil.copyfile(probe, stage / 'AbStartupProbe.exe')
if a.factory_marker: (stage / 'bt-factory.marker').write_text('1\n')
if a.trace: (stage / 'bt-trace.marker').write_text('1\n')

sys.path.insert(0, str(EMU)); import test_azera_boot as boot
host = EMU / 'parrot-host'; boot.HOST = host; boot.DEVICE = host / 'devices/azera-test'
shutil.copyfile(EMU / 'cerf-source/build/Release/Win32/db.json', host / 'db.json')
os.environ['CERF_AZERA_PARROT_SCRIPT'] = str(PARROT / 'rules-generated.txt')
tag = 'bt-takeover' + ('-factory' if a.factory_marker else '')
boot.run(tag=tag, guest_additions=True, application=True, seconds=a.seconds, startup='bt-takeover')
text = (EMU / f'azera-{tag}-boot.log').read_text(errors='replace')
take = [l[l.index('BTTAKE'):] for l in text.splitlines() if 'BTTAKE' in l]
parrot = [l for l in text.splitlines() if ('Azera Parrot COM4' in l and ' reg ' not in l) or 'UCOMSIM' in l or 'ABPROBE' in l]
joined = '\n'.join(take); pj = '\n'.join(parrot)
neo_count = sum(1 for l in take if l.rstrip().endswith('process btNeoP.exe'))
extra = {}
if a.factory_marker:
    checks = {'install ok': 'install ok' in joined, 'takeover stayed out (bt-factory.txt)': 'factory (bt-factory.txt)' in joined and 'bridge btNeoP started' not in joined,
              'one btNeoP ran (the factory one)': neo_count == 1, 'no G Market endpoint': 'G Market control ready' not in joined,
              'HGaPcomH registered C9 with UComH': bool(re.search(r'UCOMSIM: rx dw=[0-9A-F]{8} C9\s*$', pj, re.M))}
else:
    checks = {'install ok (btNeoP patched from the factory copy)': 'install ok' in joined and 'Bluetooth bridge installed' in joined,
              'factory btNeoP locked before HGaPcomH started': 'waiting for HGaPcomH to start the bridge' in joined,
              'bridge btNeoP started after HGaPcomH came up': 'bridge btNeoP started' in joined,
              'G Market endpoint (AzeraBtOwnerBridge1) appeared': 'G Market control ready' in joined,
              'exactly one btNeoP process (factory start was blocked)': neo_count == 1,
              'no fallback to the factory btNeoP': 'starting the factory btNeoP' not in joined and 'started anyway' not in joined,
              'HGaPcomH registered C9 with UComH (bridge registered first)': bool(re.search(r'UCOMSIM: rx dw=[0-9A-F]{8} C9\s*$', pj, re.M)),
              'Parrot init chain completed by the bridge (*PBSV=7,0)': '*PBSV=7,0' in pj}
    # 1.8.0: one-request snapshot, factory Add-phone/cancel commands, shorter start-up delay
    def gap(lines):
        t = lambda l: float(re.match(r'\[t\+([0-9.]+)s\]', l).group(1))
        b = [t(l) for l in lines if 'banner=1' in l]; c = [t(l) for l in lines if 'host=AT+CGMI' in l]
        return round(c[0] - b[0], 2) if b and c else None
    all_parrot = [l for l in text.splitlines() if 'Azera Parrot COM4' in l]
    hosts = [l for l in all_parrot if 'host=' in l]
    g = gap(all_parrot); base = None
    fac = HERE / 'bt-native-validation-factory.json'
    if fac.is_file(): base = gap(json.loads(fac.read_text()).get('parrotAll', json.loads(fac.read_text()).get('parrotLines', [])))
    checks.update({
        'one SNAPSHOT request returns the whole state (shared block, sequence matched)': 'snapshot ok' in joined,
        'Add device sends the factory *PSDM=1 and *PSCA=1 (bridge result 1)': 'add device result 1' in joined and any('host=AT*PSDM=1' in l for l in hosts),
        'Cancel sends *PSDM=0 (bridge result 1)': 'cancel result 1' in joined and sum('host=AT*PSDM=0' in l for l in hosts) >= 2,
        'start-up delay *PBDADDR -> +CGMI shorter than the factory run by >= 1.5 s': g is not None and (base is None or g <= base - 1.5)})
    extra = {'delay_bridge_s': g, 'delay_factory_s': base}
    if a.trace:
        tf = stage / 'bt-module-trace-1.txt'; trace = tf.read_bytes().decode('latin1') if tf.is_file() else ''
        checks.update({r'trace: file written to \DiskB\GMarketLogs and copied back': bool(trace) and 'trace copied' in joined,
                       'trace: start banner': 'Bluetooth module trace started' in trace,
                       'trace: module lines from the Parrot peer recorded': '*PBSV' in trace or '+CGM' in trace})
        extra['trace_lines'] = trace.splitlines()[:400]
out = {'passed': all(checks.values()), 'checks': checks, 'btNeoP_processes': neo_count, **extra}
(HERE / ('bt-native-validation' + ('-factory' if a.factory_marker else '-trace' if a.trace else '') + '.json')).write_text(json.dumps({**out, 'takeLog': take, 'parrotLines': parrot[:200], 'parrotAll': [l for l in text.splitlines() if 'Azera Parrot COM4' in l][:600]}, indent=1))
print(json.dumps(out, indent=1)); print('\n'.join(take[-40:])); print('\n'.join(parrot[-25:]))
sys.exit(0 if out['passed'] else 1)
