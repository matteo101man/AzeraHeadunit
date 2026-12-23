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
    'AzeraCamera.exe': HERE.parent / 'camera/build/AzeraCamera.exe',   # reverse camera in its own process (camera/camera_main.c)
    'AzeraSTT.exe': HERE.parent / 'stt/build/AzeraSTT.exe',            # streaming multilingual Live Captions worker (loads \DiskB\Models\azera-stt-int8.bin off USB)
    'azera-seg-int8.bin': HERE.parent / 'vision/azera-seg-int8.bin',   # quantized INT8 YOLOv8n-seg silhouette model (installed to \DiskA3\GMarket\)
    'audio_probe.exe': HERE / 'build/audio_probe.exe',   # Information > Audio path test (read-only register probe)
    'AzeraAudioProbe.dll': HERE / 'build/AzeraAudioProbe.dll',   # kernel-mode driver audio_probe.exe loads once (audio_probe_drv.c); unloads itself
    'MatMessage.dll': HERE.parent / 'hgamedia-hook/build/MatMessage.dll',   # HGaMedia Sound screen: Open G Market / Copy logs (isv.h ia_hook_install)
    'ABH.dll': ROOT / 'analysis/prototypes/bt-owner-bridge/candidate/ABH.dll',   # Bluetooth bridge (bt-bridge.h); btNeoP itself is patched from the car's own copy
    # ESP32 Wi-Fi bridge (phone-bridge/network): the USB client driver Setup registers (net-bridge.h),
    # the PPP link service G Market loads (ui/wifi.c) and its serial provider, and the registration helper.
    'AzeraBridgeNet.dll': ROOT / 'phone-bridge/network/dist/usb-client/AzeraBridgeNet.dll',
    'AzeraNetwork.dll': ROOT / 'phone-bridge/network/dist/service/AzeraNetwork.dll',
    'AzeraNetStream.dll': ROOT / 'phone-bridge/network/dist/AzeraNetStream.dll',
    'AzeraNetworkSetup.dll': ROOT / 'phone-bridge/network/dist/setup/AzeraNetworkSetup.dll',
}
# The car's cloud key (cloud/car-key.txt, registered in Firestore by cloud/tools/cloudctl.py add-car).
# Setup installs it to \DiskA3\GMarket\car-key.txt so the car never has to be registered by hand.
if (ROOT / 'cloud/car-key.txt').exists():
    FILES['car-key.txt'] = ROOT / 'cloud/car-key.txt'
# Driver files stay out of Wi-Fi update bundles: while the bridge is plugged in CE keeps
# them loaded, so the launcher could not replace them (the apply would roll back). Setup updates them.
NOT_IN_BUNDLE = {'car-key.txt', 'GMarketBoot.exe', 'GMarketSetup.exe', 'AzeraBridgeNet.dll', 'AzeraNetwork.dll', 'AzeraNetStream.dll', 'AzeraNetworkSetup.dll', 'azera-seg-int8.bin'}
REFUSED = re.compile(r'(EMULATOR-ONLY|\.device1$|\.audioonly$|\.(bmp|png|jpg|wav|mp3)$)', re.I)
README = """G Market setup
==============

INSTALL
 1. Copy this GMarketSetup folder to the root of a USB stick.
 2. In the car, open the CE desktop (G Market Info > Open CE desktop, or the
    factory MAP/ROUTE/DEST sequence) and run \\DiskB\\GMarketSetup\\GMarketSetup.exe.
 3. Tap "Install G Market" (or "Repair G Market"), then Yes.
 4. Restart the head unit (car off, wait a minute, car on). The factory media
    screen appears for a few seconds, then G Market takes over.

HOW IT STARTS
 The factory start list (\\DiskA\\Application\\systemCfg.xml) already names an
 extra program, \\DiskA3\\Isv\\MatWindowsCE_ha.exe, that the factory software
 starts at every boot right after the media screen; a factory unit does not
 have that file. Setup puts the G Market launcher there. The launcher lets the
 factory media screen finish starting, closes it, starts G Market in its
 place, and closes it again if anything restarts it. Nothing on \\DiskA is
 changed (\\DiskA goes back to its old contents at every restart).

IF SOMETHING IS WRONG
 Logs are copied to \\DiskB\\GMarketLogs automatically when G Market crashes,
 when the car link is not ready 45 s after start, or when the music player
 stops unexpectedly (only with a USB stick in, at most 3 times per start).
 Setup > "Copy logs to USB" does the same by hand; the first time it also runs
 neon_probe.exe (checks that this head unit runs the music/mirror decoder's
 CPU instructions; if CE shows an error box for it, that is the answer).
 Bring the GMarketLogs folder back to the PC.

AUDIO PATH TEST (G Market Information page)
 Reads, never writes, the CPU's audio-port setup to find out whether radio /
 Bluetooth audio could reach software. CE refuses those reads from a normal
 program, so the test loads a small kernel-mode driver (AzeraAudioProbe.dll)
 that does the reads once and unloads itself. It only reads ports whose clock
 is on. If the head unit ever restarts during the test, put an empty file
 named AZERA-NO-KERNEL-PROBE.txt on the stick and the driver is not loaded.
 Result: \\DiskB\\GMarketLogs\\audio-hw-probe.txt.

GET THE FACTORY SCREEN BACK
 - Quick, no Setup needed: put an empty file named AZERA-RESTORE-FACTORY.txt
   on the root of a USB stick and restart. The factory HGaMedia starts instead
   of G Market for as long as the stick is plugged in.
 - Automatic: if G Market fails to start twice in a row, the factory screen
   starts by itself until you run Repair.
 - Permanent: Setup > "Restore factory HGaMedia" (keeps G Market installed)
   or "Uninstall G Market", then restart.

BLUETOOTH BRIDGE
 Install also builds \DiskA3\GMarketBT from the car's own Bluetooth files: both
 a fast-patched btNeoP.exe (ABH.dll bridge + 5 verified timing/overhead patches:
 0.5 s startup wait, 10 s reconnect timeout, 20 ms pre-autoconnect sleep,
 256 ms A2DP->AVRCP delay, and 528 B AT queue clearing) and a standard-timing
 btNeoP-std.exe (only the 3-byte ABH.dll import change), skipped if this car
 has a different btNeoP. At startup G Market's launcher starts the selected
 bridge in place of the factory btNeoP; if anything looks wrong it starts the
 factory one instead.
 - Switch Bluetooth mode in one tap: open Bluetooth Devices in G Market and tap
   the top-right "BT: Fast / BT: Std / BT: Factory" button (takes effect on the
   next restart; switching phones takes one tap via "Switch" immediately).
 - One-boot USB override: put an empty file named AZERA-BT-STANDARD.txt (stock
   timings with G Market UI) or AZERA-BT-FACTORY.txt (fully factory Bluetooth)
   on the root of the USB stick and restart.
 - Restore factory / Uninstall remove the bridge.
 - By hand: delete \\DiskA3\\Isv\\MatWindowsCE_ha.exe and restart.
 The factory HGaMedia.exe and systemCfg.xml are never changed or deleted.

IPHONE USB DRIVER
 Install also saves the working driver in \\DiskA3\\GMarketRecovery\\AzeraIPhone-backup.
 If the driver breaks: unplug the iPhone, run Setup, tap "Restore USB driver",
 restart. A copy is also in AzeraIPhone-backup in this folder.

UPDATES OVER WI-FI
 Signed .azup update files that arrive in \\DiskA3\\GMarketInbox are checked
 and installed by the launcher. G Market's Info page shows "Update received";
 tap it to restart and install. Bad or unsigned files are renamed *.rejected.
 A bundle older than the installed version is refused (no downgrades).
 If an update does not start, the previous version comes back automatically.

INTERNET (ESP32 WI-FI BRIDGE)
 Install registers the bridge's USB driver (AzeraBridgeNet.dll; unplug the
 bridge first, or Repair later). With the bridge on Wi-Fi, G Market sets the
 clock, shows the weather on the home screen, checks for updates (every 6 h,
 downloaded into GMarketInbox), finds lyrics and album art for the phone's
 song, plays Internet radio, downloads podcasts and syncs music into
 \\DiskB\\Music, and answers questions when you hold K.K. (up to 8 s).
 It never sends more than the cloud allows and rests 30 s to 30 min after
 an error. Information > Send logs uploads the logs; faults upload them too.
 The car's key is \\DiskA3\\GMarket\\car-key.txt (made on first start, never
 copied with the logs); register the ID in car-id.txt (also shown on the
 Information page) in the cloud's cars list, or every request answers 401.

LOGS
 \\DiskA3\\GMarketRecovery\\setup.log and boot.log; a copy of Setup's log is
 written to GMarketSetup-report.txt on the stick.

KARAOKE
 Copy the Karaoke folder (next to this GMarketSetup folder) to the root of the
 stick too. G Market > Sources > Karaoke lists every song it finds in
 \\DiskB\\Karaoke (USB stick) and \\DiskA3\\Karaoke (the head unit's own drive -
 copy songs there to keep them without the stick; space permitting).
 A song is either a folder holding an UltraStar song.txt plus the audio its
 #MP3/#AUDIO line names, or a pair "Artist - Title.lrc" + "Artist - Title.mp3"
 (plain or enhanced LRC). Audio: mp3, m4a/aac, flac, wav.
"""

DEFAULT_KARAOKE_DIR = Path(r'C:\Users\Matteo\Desktop\Karaoke')

def main():
    ap = argparse.ArgumentParser(); ap.add_argument('--version', required=True); ap.add_argument('--out', default=str(HERE / 'build/usb')); ap.add_argument('--bundle', action='store_true'); ap.add_argument('--karaoke-library', help='folder made by karaoke_library.py; copied into Karaoke/'); ap.add_argument('--karaoke-dir', default=str(DEFAULT_KARAOKE_DIR) if DEFAULT_KARAOKE_DIR.is_dir() else None, help='folder of loose .mp3+.lrc karaoke pairs to stage into Karaoke/')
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
    probe = ROOT / 'iphone-usb/decoder/build/neon_probe.exe'      # run once by Setup > Copy logs (VFP/NEON check); not installed
    if probe.is_file(): shutil.copyfile(probe, out / 'neon_probe.exe')
    for f in out.rglob('*'):
        assert not REFUSED.search(f.name), f
    karaoke = Path(a.out) / 'Karaoke'
    if karaoke.exists(): shutil.rmtree(karaoke)
    karaoke.mkdir(parents=True, exist_ok=True)
    ALLOWED_KARAOKE_EXT = {'.mp3', '.m4a', '.flac', '.aac', '.lrc', '.txt'}
    if a.karaoke_dir and Path(a.karaoke_dir).is_dir():
        ksrc = Path(a.karaoke_dir); nk = 0
        for item in sorted(ksrc.iterdir()):
            if item.is_file() and item.suffix.lower() in ALLOWED_KARAOKE_EXT:
                shutil.copy2(item, karaoke / item.name)
                if item.suffix.lower() == '.lrc': nk += 1
            elif item.is_dir() and 'twinkle' not in item.name.lower():
                shutil.copytree(item, karaoke / item.name, dirs_exist_ok=True); nk += 1
        print(f'karaoke dir ({ksrc}): {nk} songs')
    if a.karaoke_library:
        lib = Path(a.karaoke_library); n = 0
        for song in sorted(p for p in lib.iterdir() if p.is_dir() and 'twinkle' not in p.name.lower()):
            shutil.copytree(song, karaoke / song.name, dirs_exist_ok=True); n += 1
        if (lib / 'CREDITS.txt').exists(): shutil.copyfile(lib / 'CREDITS.txt', karaoke / 'CREDITS.txt')
        print(f'karaoke library: {n} songs')
    for f in karaoke.rglob('*'):
        if f.is_file():
            assert not REFUSED.search(f.name) or f.suffix.lower() == '.mp3', f   # mp3 is music; images/wav stay off the stick
    print(f'{out}  (version {a.version})')
    for name, data in entries: print(f'  {name:22} {len(data):>9}  {hashlib.sha256(data).hexdigest()[:16]}')
    if a.bundle:
        bundle = Path(a.out) / f'GMarket-{a.version}.azup'
        make_update.build(a.version, [FILES[n] for n in FILES if n not in NOT_IN_BUNDLE], bundle)

if __name__ == '__main__':
    main()
