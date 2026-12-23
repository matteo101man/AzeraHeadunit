"""Original-ROM emulator test of the ISV-slot start (emulator only, never deployed).

The ORIGINAL UComH_New.exe reads the FACTORY systemCfg.xml (only debug="true" is
set in the disposable emulator copy, so UComH's [SysMag] log reaches the CERF
log), starts the real HGaMedia.exe as PATH_Av and then PATH_Isv =
\\DiskA3\\Isv\\MatWindowsCE_ha.exe, which is GMarketBoot.exe staged into a RAM
\\DiskA3 by tests/isv_stage.c. Checks that the launcher closes HGaMedia, starts
G Market in Media mode, and that UComH accepts G Market's registration.

  python usb-sky-menu/source-replacement/install/tests/run_isv_native.py
"""
from pathlib import Path
import atexit, hashlib, json, msvcrt, os, re, shutil, subprocess, sys, time
HERE = Path(__file__).resolve().parent; INSTALL = HERE.parent; SRCREP = INSTALL.parent; ROOT = INSTALL.parents[2]
EMU = ROOT / 'analysis/emulator-tools'; sys.path.insert(0, str(INSTALL)); import make_update
digest = lambda p: hashlib.sha256(Path(p).read_bytes()).hexdigest()

lease_path = SRCREP / 'build/native-host.lock'; lease_path.parent.mkdir(parents=True, exist_ok=True); lease = lease_path.open('a+b')
if lease_path.stat().st_size == 0: lease.write(b'0'); lease.flush()
lease.seek(0)
try: msvcrt.locking(lease.fileno(), msvcrt.LK_NBLCK, 1)
except OSError: sys.exit('another native runner holds ' + str(lease_path))
atexit.register(lambda: (lease.seek(0), msvcrt.locking(lease.fileno(), msvcrt.LK_UNLCK, 1), lease.close()))
q = subprocess.run(['powershell.exe', '-NoProfile', '-Command', "@(Get-Process cerf -ErrorAction SilentlyContinue).Count"], capture_output=True, text=True)
if q.stdout.strip() not in ('0', ''): sys.exit('CERF already running; refusing to share the host')

# Stager (CE ARM, coredll only)
build = INSTALL / 'build'; build.mkdir(exist_ok=True); stager = build / 'GMarketIsvStage.exe'
src = HERE / 'isv_stage.c'
def ce(src, out, headers):
    os.utime(src, None)   # ce_build.py reuses an object newer than its .c and ignores #includes: always rebuild
    names = set(re.findall(r'extern\s+[^;\n]*?\b(\w+)\s*\(', ''.join(Path(h).read_text() for h in [src] + headers)))
    r = subprocess.run([sys.executable, str(ROOT / 'iphone-usb/decoder/ce_build.py'), '--out', str(out), '-O', 's', '--extra-imports', ','.join(sorted(names)), str(src)], capture_output=True, text=True)
    if r.returncode: sys.exit(r.stdout[-2000:] + r.stderr[-2000:])
ce(src, stager, [INSTALL / 'common.h'])
emuboot = build / 'GMarketBoot-emulator.exe'   # boot.c with IA_EMULATOR_ROOT (tests/boot_emulator.c); never packaged
ce(HERE / 'boot_emulator.c', emuboot, [INSTALL / n for n in ('boot.c', 'isv.h', 'update.h', 'common.h')])

app = ROOT / 'usb-sky-menu/GMarket-replacement-v1-candidate/GMarket.exe'; bootexe = build / 'GMarketBoot.exe'
FREEZE = '--freeze' in sys.argv   # a fake ARM G Market that hangs: checks the launcher's freeze capture (pc/lr/stack)
if FREEZE:
    app = build / 'GMarketFreezeTest.exe'; ce(HERE / 'freeze_app_ce.c', app, [INSTALL / 'common.h'])
assert app.is_file() and bootexe.is_file(), 'build G Market and install/build_install.py first'

sys.path.insert(0, str(EMU)); import test_azera_boot as boot
host = EMU / 'radio-host'; normal = EMU / 'cerf-source/build/Release/Win32/cerf.exe'
boot.HOST = host; boot.DEVICE = host / 'devices/azera-test'; shutil.copyfile(normal.parent / 'db.json', host / 'db.json')
original_dir = ROOT / 'My Device/DiskA/application'
originals = {n: digest(original_dir / n) for n in ('UComH_New.exe', 'AV/HGaMedia.exe', 'AV/LibComm.dll', 'AV/LibSystem.dll', 'systemCfg.xml')}
share = EMU / 'virtual-DiskA'; assert share.is_dir(), 'virtual-DiskA missing (run any application boot once)'
cfg = share / 'application/systemCfg.xml'; factory_cfg = (original_dir / 'systemCfg.xml').read_bytes(); before = cfg.read_bytes()
assert before == factory_cfg, 'virtual-DiskA systemCfg.xml is not factory'
assert factory_cfg.count(rb'PATH_Isv  ="\DiskA3\Isv\MatWindowsCE_ha.exe"') == 1 and factory_cfg.count(b'debug="false"') == 1
patched = factory_cfg.replace(b'debug="false"', b'debug="true"')

stage = share / '__gmarket_isv'
if stage.exists(): shutil.rmtree(stage)
stage.mkdir(); (stage / 'emulator-only.txt').write_text('Azera emulator RAM staging fixture\n')
shutil.copyfile(stager, stage / 'GMarketIsvStage.exe'); shutil.copyfile(emuboot, stage / 'GMarketBoot.exe')
gm = stage / 'root/DiskA3/GMarket'; gm.mkdir(parents=True); shutil.copyfile(app, gm / 'GMarket.exe')
if '--bt-taps' in sys.argv: (gm / 'BT-DEVICES-EMULATOR-ONLY.marker').write_text('emulator preview only')   # fake phones for the devices page (scene.c)   # the install, under the emulator root
(stage / 'root/DiskB').mkdir()   # the emulator launcher's \DiskB (USB stick) for automatic log copies
(gm / 'manifest.txt').write_bytes(make_update.manifest_text('isv-test', [('GMarket.exe', app.read_bytes())]))
result_file = stage / 'isv-result.txt'
SWITCH = '--switch' in sys.argv   # G Market -> HGaMedia (Information button) -> G Market (HGaMedia button): does UComH accept each new Media app?
BTTAPS = '--bt-taps' in sys.argv   # Sources > Bluetooth > Bluetooth devices (frames captured): the devices page renders
USBTAPS = '--usb-taps' in sys.argv   # home USB pill: plays \DiskB\Music (the Music folder songs + .lrc from the desktop) on the home page
if USBTAPS:
    shutil.copytree(Path.home() / 'Desktop/Music', stage / 'root/DiskB/Music')
    shutil.copyfile(ROOT / 'iphone-usb/decoder/build/AzeraMusic.exe', gm / 'AzeraMusic.exe')
    (gm / 'AzeraMusic.device1').write_text('emulator only: wave device 1')
TAPS = '--taps' in sys.argv or BTTAPS or USBTAPS   # scripted touches after G Market is up: Sources, then FM, CD, AUX, Karaoke (frames captured)
schedule = None
if SWITCH: (stage / 'switch.marker').write_text('x')
if TAPS:
    (stage / 'taps.marker').write_text('x')
    nav = (248, 448); tiles = {'FM': (205, 109), 'CD': (205, 191), 'AUX': (585, 191), 'Karaoke': (585, 273)}
    if BTTAPS:
        rows = []
        for at, (x, y) in ((75, nav), (83, (205, 273)), (93, (300, 124)), (103, (116, 44)), (111, (600, 170))):
            rows += [{'at': at, 'action': 'PENDOWN', 'x': x, 'y': y}, {'at': at + 0.3, 'action': 'PENUP', 'x': x, 'y': y}]
        tiles = {}
    if USBTAPS:   # USB pill, then (after a song plays a while) Next under it
        rows = []
        for at, (x, y) in ((75, (116, 236)), (140, (174, 305))):
            rows += [{'at': at, 'action': 'PENDOWN', 'x': x, 'y': y}, {'at': at + 0.3, 'action': 'PENUP', 'x': x, 'y': y}]
        tiles = {}
    rows, at = (rows if BTTAPS or USBTAPS else []), 75
    for name in [n for n in ('FM', 'CD', 'AUX', 'Karaoke') if n in tiles]:
        for (x, y) in (nav, tiles[name]):
            rows += [{'at': at, 'action': 'PENDOWN', 'x': x, 'y': y}, {'at': at + 0.3, 'action': 'PENUP', 'x': x, 'y': y}]; at += 8
    schedule = build / 'isv-taps.json'; schedule.write_text(json.dumps(rows))
try:
    cfg.write_bytes(patched)
    res = boot.run(tag='gmarket-isv', guest_additions=True, application=True, startup='isv-stage', micom_preview=True, seconds=320 if TAPS else 260, capture_frames=TAPS, input_script=str(schedule) if schedule else None,
                   private_completion_marker=(result_file, 'DONE private isv'))
finally:
    cfg.write_bytes(before)
log = (EMU / 'azera-gmarket-isv-boot.log').read_text(errors='replace')
if FREEZE:
    blp = stage / 'root/DiskB/GMarketLogs/boot.log'; bl = blp.read_text(errors='replace') if blp.exists() else '(no boot.log)'
    print(bl); sys.path.insert(0, str(ROOT / 'analysis/collector-tools')); import pefile as _pe
    pe = _pe.PE(str(app)); base = pe.OPTIONAL_HEADER.ImageBase
    sym = {'freeze_here': None}
    print('freeze app image base 0x%x, size 0x%x' % (base, pe.OPTIONAL_HEADER.SizeOfImage))
    ok = 'freeze where: inside DispatchMessage: msg 0x00000113 hwnd 0x00001234' in bl and 'freeze stack:  -' in bl
    print('FREEZE CAPTURE', 'OK' if ok else 'MISSING'); sys.exit(0 if ok else 1)
blp = stage / 'root/DiskB/GMarketLogs/boot.log'; bootlog = blp.read_text(errors='replace') if blp.exists() else ''
procs = [p.strip().lower() for p in (stage / 'processes.txt').read_text(errors='replace').splitlines()] if (stage / 'processes.txt').exists() else []
outcome = result_file.read_text(encoding='utf-16') if result_file.exists() else 'NO COMPLETION'
sysmag = [l.split('UART3: ', 1)[1].strip() for l in log.splitlines() if 'UART3: [SysMag' in l]
seen = lambda pat: any(re.search(pat, l) for l in sysmag)
checks = {
    'stager finished with G Market healthy': outcome.startswith('DONE private isv: healthy'),
    'UComH started the ISV slot (no "Fail starting ISV")': 'GMarketBoot start: ISV slot' in bootlog and not seen(r'Fail starting ISV'),
    'launcher saw the factory HGaMedia start': 'factory media app: seen after ms' in bootlog,
    'launcher closed HGaMedia': 'factory media app closed' in bootlog,
    'G Market started and marked itself healthy': 'GMarket.exe started' in bootlog and 'G Market healthy' in bootlog,
    'at the end: GMarket.exe running, HGaMedia not': 'gmarket.exe' in procs and 'hgamedia.exe' not in procs,
    'UComH still running': 'ucomh_new.exe' in procs,
    'UComH: exactly one Media registration, in StandBy (G Market, not HGaMedia)': sum(1 for l in sysmag if re.search(r'Complete [Rr]egister process -- PATH_Av', l)) == 1 and seen(r'Complete [Rr]egister process -- PATH_Av in CStateStandBy'),
    'UComH ran initOfAvApp for G Market': seen(r'initOfAvApp'),
    'G Market sent its own traffic through UComH after the switch': any(re.search(r'From App -- DeviceID', l) for l in sysmag),
    'automatic logs: launcher copied state.txt + history for a log request (ARM)': (stage / 'root/DiskB/GMarketLogs/state.txt').exists() and 'emulator test request' in ((stage / 'root/DiskB/GMarketLogs/history.txt').read_text(errors='replace') if (stage / 'root/DiskB/GMarketLogs/history.txt').exists() else ''),
    'G Market UI heartbeat seen by the launcher, no freeze reported': 'G Market UI heartbeat: running' in bootlog and 'freeze:' not in bootlog,
}
unchanged = all(digest(original_dir / n) == v for n, v in originals.items()) and cfg.read_bytes() == factory_cfg
report = {'passed': all(checks.values()) and unchanged, 'checks': checks, 'outcome': outcome, 'bootLog': bootlog.splitlines(), 'processes': procs,
          'uComHLog': [l for l in sysmag if re.search(r'regist|initOfAvApp|Change current APP|ISV|Isv|AV|0x70|Fail', l)][:200],
          'originalsUnchanged': unchanged, 'scope': 'original CE ROM + ORIGINAL UComH/HGaMedia, factory systemCfg (debug=true only), simulated radio Micom peer, RAM DiskA3 staged by an emulator-only stager',
          'physicalCarTested': False, 'launcherSHA256': digest(bootexe), 'appSHA256': digest(app), 'boot': res}
(HERE / 'isv-native-validation.json').write_text(json.dumps(report, indent=2) + '\n')
print(json.dumps({'passed': report['passed'], 'checks': checks, 'outcome': outcome}, indent=2))
if SWITCH:
    print('--- switch: UComH registrations / init, in order ---')
    for l in sysmag:
        if re.search(r'[Rr]egister|initOfAvApp|Change current APP|PATH_Av', l): print('  ', l[:160])
    print('--- launcher ---'); print((stage / 'root/DiskB/GMarketLogs/boot.log').read_text(errors='replace') if (stage / 'root/DiskB/GMarketLogs/boot.log').exists() else '(no boot.log)')
print('\n'.join(bootlog.splitlines()[-25:]))
sys.exit(0 if report['passed'] else 1)
