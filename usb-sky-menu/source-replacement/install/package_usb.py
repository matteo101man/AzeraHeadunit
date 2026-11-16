"""Make the USB-stick folder for installing G Market on the head unit.

  python package_usb.py --version 1.0.0 [--out DIR] [--bundle]

Creates <out>/GMarketSetup/ (default: install/build/usb) holding:
  GMarketSetup.exe, GMarketBoot.exe, GMarket.exe, AzeraIPhoneVideo.exe,
  AzeraMusic.exe, AzeraIPhone.dll, manifest.txt (sizes + SHA-256),
  AzeraIPhone-backup/ (known-good driver copy + manifest), README.txt
Copy the GMarketSetup folder to the root of the stick (it shows up as \\DiskB).
--bundle also writes GMarket-<version>.azup, a signed update with the same
programs (minus GMarketBoot/GMarketSetup) for Wi-Fi delivery.
Emulator-only files and images/sounds (the factory USB scan trips on them)
are refused.
"""
from pathlib import Path
import argparse, hashlib, re, shutil, sys
HERE = Path(__file__).resolve().parent; ROOT = HERE.parents[2]
sys.path.insert(0, str(HERE)); import make_update
FILES = {
    'GMarketSetup.exe': HERE / 'build/GMarketSetup.exe',
    'GMarketBoot.exe': HERE / 'build/GMarketBoot.exe',
    'GMarket.exe': ROOT / 'usb-sky-menu/GMarket-replacement-v1-candidate/GMarket.exe',
    'AzeraIPhoneVideo.exe': ROOT / 'iphone-usb/decoder/build/AzeraIPhoneVideo.exe',
    'AzeraMusic.exe': ROOT / 'iphone-usb/decoder/build/AzeraMusic.exe',
    'AzeraIPhone.dll': ROOT / 'iphone-usb/dist/AzeraIPhone.dll',
}
REFUSED = re.compile(r'(EMULATOR-ONLY|\.device1$|\.audioonly$|\.(bmp|png|jpg|wav|mp3)$)', re.I)
README = """G Market setup
==============

INSTALL
 1. Copy this GMarketSetup folder to the root of a USB stick.
 2. In the car, open the CE desktop (G Market Info > Open CE desktop, or the
    factory MAP/ROUTE/DEST sequence) and run \\DiskB\\GMarketSetup\\GMarketSetup.exe.
 3. Tap "Install G Market", then Yes.
 4. If it says "Restart the head unit, then open Setup again": turn the car
    off, wait a minute, start it, run GMarketSetup.exe again and tap
    "Finish after restart". (The factory software locks its drive at boot;
    Setup unlocks it for exactly one restart.)
 5. Restart once more. G Market now starts instead of the factory media screen.

GET THE FACTORY SCREEN BACK
 - Quick, no Setup needed: put an empty file named AZERA-RESTORE-FACTORY.txt
   on the root of a USB stick and restart. The factory HGaMedia starts instead
   of G Market for as long as the stick is plugged in.
 - Automatic: if G Market fails to start twice in a row, the factory screen
   starts by itself until you run Repair.
 - Permanent: Setup > "Restore factory HGaMedia" (keeps G Market installed)
   or "Uninstall G Market".
 The factory HGaMedia.exe is never changed or deleted. The original
 systemCfg.xml is kept in \\DiskA3\\GMarketRecovery\\systemCfg.original.xml.

IPHONE USB DRIVER
 Install also saves the working driver in \\DiskA3\\GMarketRecovery\\AzeraIPhone-backup.
 If the driver breaks: unplug the iPhone, run Setup, tap "Restore USB driver",
 restart. A copy is also in AzeraIPhone-backup in this folder.

UPDATES OVER WI-FI
 Signed .azup update files that arrive in \\DiskA3\\GMarketInbox are checked
 and installed by the launcher. G Market's Info page shows "Update received";
 tap it to restart and install. Bad or unsigned files are renamed *.rejected.
 If an update does not start, the previous version comes back automatically.

LOGS
 \\DiskA3\\GMarketRecovery\\setup.log and boot.log; a copy of Setup's log is
 written to GMarketSetup-report.txt on the stick.
"""

def main():
    ap = argparse.ArgumentParser(); ap.add_argument('--version', required=True); ap.add_argument('--out', default=str(HERE / 'build/usb')); ap.add_argument('--bundle', action='store_true')
    a = ap.parse_args()
    if not re.fullmatch(r'[0-9A-Za-z._-]{1,31}', a.version): sys.exit('bad version')
    for name, path in FILES.items():
        if not path.is_file(): sys.exit(f'missing {name}: {path} (build it first)')
        if REFUSED.search(name): sys.exit(f'refused: {name}')
    out = Path(a.out) / 'GMarketSetup'
    if out.exists(): shutil.rmtree(out)
    (out / 'AzeraIPhone-backup').mkdir(parents=True)
    entries = []
    for name, path in FILES.items():
        data = path.read_bytes(); (out / name).write_bytes(data); entries.append((name, data))
    (out / 'manifest.txt').write_bytes(make_update.manifest_text(a.version, entries))
    drv = FILES['AzeraIPhone.dll'].read_bytes()
    (out / 'AzeraIPhone-backup/AzeraIPhone.dll').write_bytes(drv)
    (out / 'AzeraIPhone-backup/manifest.txt').write_bytes(make_update.manifest_text('driver', [('AzeraIPhone.dll', drv)]))
    (out / 'README.txt').write_text(README.replace('\n', '\r\n'), newline='')
    for f in out.rglob('*'):
        assert not REFUSED.search(f.name), f
    print(f'{out}  (version {a.version})')
    for name, data in entries: print(f'  {name:22} {len(data):>9}  {hashlib.sha256(data).hexdigest()[:16]}')
    if a.bundle:
        bundle = Path(a.out) / f'GMarket-{a.version}.azup'
        make_update.build(a.version, [FILES[n] for n in FILES if n not in ('GMarketBoot.exe', 'GMarketSetup.exe')], bundle)

if __name__ == '__main__':
    main()
