"""Interactive: boot the original Azera CE ROM in the physical-USB host with the
iPhone lab app from \\DiskA3\\IPhoneLab, and bridge the real iPhone into it.

  python run_live.py [--mode 4] [--minutes 30]

Before running: plug in the iPhone, then (admin, once)  usbipd bind --busid X
The script attaches it to WSL with --auto-attach and starts the bridge.
"""
from pathlib import Path
import argparse, json, os, shutil, subprocess, sys, time
HERE = Path(__file__).resolve().parent; TOOLS = HERE.parent; ROOT = TOOLS.parents[1]
HOST = TOOLS / 'phys-host'; DEVICE = HOST / 'devices/azera-test'
USBIPD = r'C:\Program Files\usbipd-win\usbipd.exe'
ap = argparse.ArgumentParser(); ap.add_argument('--mode', default='4', choices=list('1234'))
ap.add_argument('--minutes', type=int, default=30); ap.add_argument('--no-attach', action='store_true'); ap.add_argument('--verbose', action='store_true'); ap.add_argument('--short-fix', action='store_true', help='emulator-only HCD receive-fix ROM')
ap.add_argument('--stage-gm', dest='stage_gm', action='append', default=[], help='extra file copied into the GMarket folder (with --gmarket)'); ap.add_argument('--stage', action='append', default=[], help='extra file copied to the \DiskA3 root'); ap.add_argument('--autorun', help='CE executable to copy to \DiskA3 and start at boot (instead of the app)'); ap.add_argument('--gmarket', action='store_true', help='run G Market (with the iPhone screen page) instead of the lab test app'); ap.add_argument('--native', metavar='LIBUSB0_DLL', help='Windows-native bridge via libusb0 (no usbipd/WSL)'); ap.add_argument('--bridge-python', default=sys.executable, help='python with pyusb for --native'); ap.add_argument('--rom', help='alternate emulator-only ROM image'); ap.add_argument('--replay-capture', help='capture-mode descriptor JSON for the replay phone model'); ap.add_argument('--replay', help='descriptor JSON for replay_peer.py instead of the real phone (implies --no-attach)')
opt = ap.parse_args()
if opt.replay or opt.native: opt.no_attach = True

def wsl_path(p):
    v = Path(p).resolve().as_posix(); return '/mnt/' + v[0].lower() + v[2:]

running = subprocess.run(['tasklist', '/FI', 'IMAGENAME eq cerf.exe'], capture_output=True, text=True).stdout
if 'cerf.exe' in running: sys.exit('Another CERF emulator is running; close it first.')

# 1. Find the iPhone in usbipd and attach it to WSL.
busid = None
listing = subprocess.run([USBIPD, 'list'], capture_output=True, text=True).stdout
for line in listing.splitlines():
    if '05ac:' in line.lower():
        busid = line.split()[0]; print('iPhone:', line.strip())
attach = None
if not opt.no_attach:
    if not busid: sys.exit('No Apple device in `usbipd list`. Plug in the iPhone (unlocked) and retry.')
    if 'Shared' not in listing and 'Attached' not in listing:
        sys.exit(f'Run once in an admin terminal:  usbipd bind --busid {busid}')
    attach = subprocess.Popen([USBIPD, 'attach', '--wsl', '--busid', busid, '--auto-attach'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

# 2. Fixture: share folder mounted as \DiskA3 with IPhoneLab inside.
run = ROOT / 'analysis/prototypes/usb-startup' / f'phys-iphone-{time.time_ns()}'; lab = run / 'share' / 'IPhoneLab'; lab.mkdir(parents=True)
dist = ROOT / 'iphone-usb/dist'
for name in ('AzeraIPhone.dll', 'AzeraIPhoneTest.exe', 'AzeraIPhoneRegister.exe', 'AzeraIPhone.pid', 'AzeraIPhone.pair', 'AzeraIPhone.host'):
    shutil.copyfile(dist / name, lab / name)
(lab / 'AzeraIPhone.mode').write_bytes(opt.mode.encode())
if opt.autorun: shutil.copyfile(opt.autorun, run / 'share' / Path(opt.autorun).name)
for extra in opt.stage: shutil.copyfile(extra, run / 'share' / Path(extra).name)  # e.g. capture.h264 for the decoder test
if opt.gmarket:
    gm = run / 'share' / 'GMarket'; gm.mkdir()
    shutil.copyfile(ROOT / 'usb-sky-menu/GMarket-replacement-v1-candidate/GMarket.exe', gm / 'GMarket.exe')
    shutil.copyfile(dist / 'AzeraIPhone.dll', gm / 'AzeraIPhone.dll')
    video_exe = ROOT / 'iphone-usb/decoder/build/AzeraIPhoneVideo.exe'  # live picture decoder (FFmpeg H.264)
    if video_exe.exists(): shutil.copyfile(video_exe, gm / 'AzeraIPhoneVideo.exe')
    # Emulator-only: CERF's wave device 0 model overflows the host stack; the player uses device 1 here.
    (gm / 'AzeraMusic.device1').write_text('Emulator only. The car uses wave device 0 (factory music output).'+chr(10))
    for helper in ('AzeraMusic.exe',):  # USB music player (FFmpeg audio)
        if (ROOT / 'iphone-usb/decoder/build' / helper).exists(): shutil.copyfile(ROOT / 'iphone-usb/decoder/build' / helper, gm / helper)
    # Emulator-only: let G Market start its hardware transport against the simulated car.
    (gm / 'GM-TRANSPORT-EMULATOR-ONLY.marker').write_text('Emulator preview only. Never copy to the car.\n')
    for extra in opt.stage_gm: shutil.copyfile(extra, gm / Path(extra).name)  # e.g. GMarketBoot.exe + manifest.txt (installed layout)

# 3. Bridge in WSL (root, for raw USB access).
bridge_log = (run / 'bridge.log').open('wb')
if opt.native:
    cmd = [opt.bridge_python, '-u', str(HERE / 'phys_usb_bridge.py'), '--libusb0', opt.native] + (['--verbose'] if opt.verbose else []) + (['--attach-delay', '45'] if opt.gmarket else [])
elif opt.replay:  # recorded descriptors, no hardware
    cmd = [sys.executable, '-u', str(HERE / 'replay_peer.py'), opt.replay] + (['--capture', opt.replay_capture] if opt.replay_capture else [])
else:
    cmd = ['wsl', '-d', 'Ubuntu', '-u', 'root', '--', 'python3', '-u', wsl_path(HERE / 'phys_usb_bridge.py')] + (['--verbose'] if opt.verbose else [])
bridge = subprocess.Popen(cmd, stdout=bridge_log, stderr=subprocess.STDOUT)
time.sleep(3)

# 4. Emulator config (same original ROM + guest additions as the lab boots).
DEVICE.mkdir(parents=True, exist_ok=True)
shutil.copyfile(Path(opt.rom) if opt.rom else ROOT / ('carplay-ce/build/hcd-short-fix/emulator-only-short-fix.nb0' if opt.short_fix else 'analysis/firmware/original-os.nb0'), DEVICE / 'original-os.nb0')
for arch in ('arm', 'arm_thumb'):
    t = HOST / 'ce_apps' / arch; t.mkdir(parents=True, exist_ok=True)
    for name in ('cerf_guest.dll', 'cerf_guest_stub.dll'): shutil.copyfile(TOOLS / 'cerf-6.7/ce_apps' / arch / name, t / name)
additions = {'enabled': True, 'share_folder': str(run / 'share'), 'shared_folder_mount_point': 'DiskA3',
             'autorun': [('\\DiskA3\\' + Path(opt.autorun).name) if opt.autorun else r'\DiskA3\GMarket\GMarket.exe' if opt.gmarket else r'\DiskA3\IPhoneLab\AzeraIPhoneTest.exe']}
(DEVICE / 'cerf-user.json').write_text(json.dumps({'board': {'id': 'omap_3530_evm', 'configurable_screen_width': 800, 'configurable_screen_height': 480},
    'rom': {'primary': 'original-os.nb0'}, 'network': {'enabled': False}, 'guest_additions': additions}, indent=2))
(HOST / 'cerf.json').write_text(json.dumps({'device': 'azera-test', 'bundle_repositories': [], 'video_driver_names_for_guest_additions': ['ddi.dll', 'ddi_tievm3530.dll']}, indent=2))
env = os.environ.copy(); env['AZERA_PHYS_USB'] = '127.0.0.1:47123'
if opt.gmarket: env['CERF_AZERA_MICOM_PREVIEW'] = '1'  # simulated parked car: power, source, radio
# This PC executes ~0.68x of the emulated 600 MHz ARM; run the emulated CPU at 55% so
# guest time (timers, animations) keeps pace with real time.
env['CERF_AZERA_CLOCK_PERMILLE'] = os.environ.get('CERF_AZERA_CLOCK_PERMILLE', '550')
cerf = [str(HOST / 'cerf.exe'), '--device=azera-test', '--board-id=omap_3530_evm', '--rom-primary=original-os.nb0', '--disable-network', '--boot=cold',
        f'--timeout={opt.minutes * 60}', '--log=BOOT,BOARD,NKDBG,CAUTION,GUEST_HOST,GUEST', '--flush-outputs', '--log-file=azera-boot.log']
print('Run folder:', run); print('Starting emulator... (window appears in ~20 s)')
emu = subprocess.Popen(cerf, cwd=HOST, env=env, stdout=(run / 'cerf-console.txt').open('wb'), stderr=subprocess.STDOUT, creationflags=subprocess.CREATE_NO_WINDOW)
try:
    emu.wait()
finally:
    for p in (bridge, attach):
        if p and p.poll() is None: p.terminate()
    subprocess.run(['wsl', '-d', 'Ubuntu', '-u', 'root', '--', 'pkill', '-f', 'phys_usb_bridge.py'], capture_output=True)
    if busid and not opt.no_attach:
        subprocess.run(['wsl', '-d', 'Ubuntu', '-u', 'root', '--', 'pkill', '-f', 'usbip-auto-attach'], capture_output=True)
        subprocess.run([USBIPD, 'detach', '--busid', busid], capture_output=True)
    if (HOST / 'azera-boot.log').exists(): shutil.copyfile(HOST / 'azera-boot.log', run / 'azera-boot.log')
    print('Logs in', run)
