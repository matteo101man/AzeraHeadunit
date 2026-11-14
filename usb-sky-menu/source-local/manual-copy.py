"""Prepare an exact destination tree for Explorer copy/paste and its checker."""
from pathlib import Path
import hashlib
import json
import shutil

HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[1]
OUT=HERE.parent/'GMarket-v2-candidate'
DEST=OUT/'ManualCopy'

def prepare():
    rows=[]
    def add(source,name,target,phase):
        dest=DEST/name;dest.parent.mkdir(parents=True,exist_ok=True)
        shutil.copyfile(source,dest)
        assert dest.read_bytes()==source.read_bytes()
        rows.append({'file':name,'headunitTarget':target,'phase':phase,
                     'bytes':dest.stat().st_size,'sha256':hashlib.sha256(dest.read_bytes()).hexdigest()})
    for name in ('AzeraScene.dll','AzeraVoice.exe','AzeraHeronSplash.exe','HeronSplash.bmp','AzeraWifiCheck.exe','AzeraDesktop.exe'):
        # No loose image on the USB stick: the factory USB media scan picks up .bmp files
        # (car report 2026-10-12: splash shown as a USB image, interface stuck).
        add(OUT/name,'DiskA3/GMarket-v2/'+name+('.manualcopy' if name.endswith('.bmp') else ''),'\\DiskA3\\GMarket-v2\\'+name,'before-hook')
    add(OUT/'GMarketManage.exe','DiskA3/GMarketRecovery/GMarketManage.exe',r'\DiskA3\GMarketRecovery\GMarketManage.exe','before-hook')
    add(ROOT/'My Device/DiskA/application/BT/btNeoP.exe','DiskA3/GMarketRecovery/btNeoP.original-v1.exe',r'\DiskA3\GMarketRecovery\btNeoP.original-v1.exe','original-backup')
    for name in ('ABH.dll','btNeoP.exe'):
        add(OUT/'BluetoothOwner'/name,'DiskA/application/BT/'+name,'\\DiskA\\application\\BT\\'+name,'before-hook')
    add(OUT/'MatMessage.dll','LAST-STEP/DiskA3/Isv/MatMessage.dll',r'\DiskA3\Isv\MatMessage.dll','hook-last')
    add(OUT/'GMarketManage.exe','GMarketCopyCheck.exe',None,'USB-only-read-only-checker')
    for file in sorted((OUT/'RelocatedBluetooth').iterdir()):
        if file.suffix.lower() in ('.exe','.dll','.xml'):
            add(file,'DiskA3/GMarketBT/'+file.name,'\\DiskA3\\GMarketBT\\'+file.name,'relocation-only-manager-activates-registry')
    text='''G MARKET v2 - COPY AND PASTE FALLBACK

Use Windows Explorer on the same special CE recovery desktop, with the factory
media/controller, Bluetooth and Homebrew processes stopped. This is an alternative
to Install / Repair. If Explorer says access denied, use the updated manager: it
tries a guarded DiskA remount and verified RAM staging. If those fail, it stages
a relocated Bluetooth startup chain on DiskA3 and activates its registry entry
last. GMarketRelocate.exe uses that route directly without DiskA writes. Manual
copy uses the same CE copy path that failed in the latest car report.

The DiskA3/GMarketBT tree is a backup copy of the relocated payload. Copying it
alone does not redirect startup: run GMarketRelocate.exe -> Install / Repair to
back up and activate the startup value. Do not manually guess registry entries. Do not copy the entire ManualCopy folder to a volume.

1. If DiskA3/Isv/MatMessage.dll is active, use GMarketManage -> Quarantine first.
   If installation already stopped with "hook not activated", it is absent.
2. Save the current DiskA/application/BT folder to a separate USB backup folder.
   Keep existing logs, pending/quarantined files and original backups. The included
   factory-original file matches the original verified in your earlier car reports.
3. Copy each SOURCE folder's contents to its exact DESTINATION below, creating
   missing folders. Replace the app binaries and recovery manager with this set.
   Retain an existing original backup; the checker verifies it before completion.

SOURCE within ManualCopy                 DESTINATION on the headunit
DiskA3/GMarket-v2/*                      \\DiskA3\\GMarket-v2\\
DiskA3/GMarketRecovery/GMarketManage.exe  \\DiskA3\\GMarketRecovery\\GMarketManage.exe
DiskA3/GMarketRecovery/btNeoP.original-v1.exe
                                        \\DiskA3\\GMarketRecovery\\btNeoP.original-v1.exe
DiskA/application/BT/ABH.dll             \\DiskA\\application\\BT\\ABH.dll
DiskA/application/BT/btNeoP.exe           \\DiskA\\application\\BT\\btNeoP.exe

HeronSplash.bmp is supplied as HeronSplash.bmp.manualcopy so the car's USB media
scan does not show it as a picture. After copying, rename it on the headunit to
\\DiskA3\\GMarket-v2\\HeronSplash.bmp (the checker verifies that name).

Copy ABH.dll before btNeoP.exe. Keep the original Bluetooth files alongside it;
the two supplied files are the only Bluetooth replacements/additions.

4. Run \\DiskB\\GMarket-v2-candidate\\ManualCopy\\GMarketCopyCheck.exe.
   Click "Check copied files". It changes no internal files. It compares app,
   owner, proxy, original backup and recovery manager bytes with this package.
   Continue only after "Manual copy verified; startup hook absent".
5. LAST: copy LAST-STEP/DiskA3/Isv/MatMessage.dll to
   \\DiskA3\\Isv\\MatMessage.dll. This enables the startup hook.
6. Click "Check copied files" again. Require "Manual installation verified".
   If it fails, stay in CE, leave the unit running, and bring back the checker
   report and evidence files. Remove the just-copied startup hook from its active
   path before a normal restart if final validation does not pass.
7. Close the checker and restart normally. Confirm factory display/camera,
   Bluetooth and Homebrew while parked. USB is not needed for normal operation.

The checker is the same trusted executable as GMarketManage under a dedicated
name. Keep its name GMarketCopyCheck.exe: that name selects read-only check mode.
Only Check copied files and Close are offered. Diagnostic reports and any failure
evidence are saved beside it on USB. Its other maintenance actions are blocked.

Recovery: use the installed GMarketRecovery/GMarketManage.exe in CE for Quarantine
or Uninstall; those restore the original owner. For manual restoration, disable
the MatMessage hook first, preserve the current Bluetooth executable, then copy
the verified original backup to DiskA/application/BT/btNeoP.exe. Preserve backups.

FILES-SHA256.json maps every supplied binary to its destination and exact hash.
Do not use a .actual.bin diagnostic capture as an installation file: the captured
failed executable from the earlier attempt contained only zero bytes.
'''
    (DEST/'README.txt').write_bytes(text.replace('\n','\r\n').encode('utf-8'))
    (DEST/'FILES-SHA256.json').write_text(json.dumps({'managerSHA256':hashlib.sha256((OUT/'GMarketManage.exe').read_bytes()).hexdigest(),
        'startupHookCopiedLast':True,'files':rows},indent=2)+'\n')
    return ['ManualCopy/'+row['file'] for row in rows]+['ManualCopy/README.txt','ManualCopy/FILES-SHA256.json']

if __name__=='__main__':print('Prepared',len(prepare()),'manual-copy files.')
