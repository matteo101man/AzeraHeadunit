"""Restore selected packages to the freshly formatted USB without deletions."""
from pathlib import Path
import hashlib,json,shutil,time
ROOT=Path(__file__).resolve().parents[2]
USB=Path('E:/')
OUT=ROOT/'analysis/usb-cleanup/restored-20261007'
OUT.mkdir(exist_ok=True)
plan={}
def add_folder(source,target):
    for p in sorted(source.rglob('*')):
        if p.is_file():plan[(Path(target)/p.relative_to(source)).as_posix()]=p
add_folder(ROOT/'usb-touch-diagnostics/AzeraTouchRead','AzeraTouchRead')
# The v7.1 package contains the exact v7 app/plugin and the tested USB-log installer fix.
add_folder(ROOT/'usb-sky-menu/AzeraSkyMenu-v7.1','AzeraSkyMenu-v7')
add_folder(ROOT/'usb-sky-menu/AzeraSkyMenu-v10','AzeraSkyMenu-v10')
plan['AzeraSkyMenu-v10/RemovePrevious-v7.exe']=ROOT/'usb-sky-menu/PreviousVersionRemoval-v10/RemovePrevious-v7.exe'
add_folder(ROOT/'usb-asr-backup/AzeraASRBackup-v2','AzeraASRBackup-v2')
add_folder(ROOT/'usb-ce-access/AzeraCEAccess-v1','AzeraCEAccess-v1')
add_folder(ROOT/'Azera-wifi-results','Azera-wifi-results')
add_folder(ROOT/'analysis/device-results/asr-backup-interrupted-20261007/Run00000001','AzeraASRBackup-v2/PreviousIncompleteResults/Run00000001')
for name in ['Azera-menu-runtime-00000001.txt','Azera-sky-install-00000002-v7-car.txt']:
    plan['Azera-prior-car-results/'+name]=ROOT/name
readme=(ROOT/'usb-sky-menu/AzeraSkyMenu-v10/README.txt').read_text()
start=readme.index('From the CE desktop')
end=readme.index('\n\n',start)
readme=readme[:start]+'''First restart after removing v7 and verify the normal OEM display and reversing camera. Do not reinstall Homebrew before that check. If v7 has already been removed, no additional removal is needed. If v7 is still installed, use the included RemovePrevious-v7.exe from CE with the plugin unloaded: select NO, then YES. To install v10 later, run AzeraMenuInstall.exe and select YES. USB is DiskB in the car. No Hyundai updater or ROM/map/driver/registry changes.'''+readme[end:]
(OUT/'v10-README.txt').write_text(readme,encoding='utf-8')
plan['AzeraSkyMenu-v10/README.txt']=OUT/'v10-README.txt'
(OUT/'USB-README.txt').write_text('''Azera USB — restored October 7, 2026

Before any menu installation: restart after removing v7 and verify normal OEM display and reversing camera.

Next voice-data collection: run \\DiskB\\AzeraASRBackup-v2\\AzeraASRBackup.exe from CE. Wait for the completion dialog. The window shows copied / expected file bytes. Return the entire new Azera-ASR-backup\\RunNNNNNNNN folder, including report.txt.

PreviousIncompleteResults inside AzeraASRBackup-v2 preserves the interrupted v1 run. The required voice font there is 0 bytes and cannot be used for recognition. It is diagnostic history, not a complete backup.

AzeraSkyMenu-v7 preserves the last tested app/plugin with the v7.1 USB-log installer fix. AzeraSkyMenu-v10 is the latest car-test candidate; physical v10 behavior remains untested. Voice recognition is not wired into either package yet. The matching v7 remover is included inside v10; no separate PreviousVersionRemoval folder is needed.

AzeraCEAccess-v1 is the optional CE shortcut helper; it requires the v10 menu plugin to provide its button. AzeraTouchRead contains the touch diagnostic. Azera-wifi-results and Azera-prior-car-results preserve prior test evidence.

The former USB had stalled writes and was reformatted. These restored files are verified against local SHA-256 hashes; that does not establish the long-term health of the USB. Safely eject it before removal.
''',encoding='utf-8')
plan['READ-ME-FIRST.txt']=OUT/'USB-README.txt'
for rel,src in plan.items():
    assert src.is_file(),src
    if (USB/rel).exists():
        assert (USB/rel).read_bytes()==src.read_bytes(),f'Refusing to overwrite a different file: {USB/rel}'
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
expected=[{'path':rel,'bytes':src.stat().st_size,'sha256':sha(src),'source':str(src)} for rel,src in plan.items()]
(OUT/'copy-plan.json').write_text(json.dumps(expected,indent=2)+'\n')
print(f'Copying {len(expected)} files / {sum(x["bytes"] for x in expected)} bytes',flush=True)
started=time.monotonic();verified=[]
for row in expected:
    src=Path(row['source']);dst=USB/row['path'];dst.parent.mkdir(parents=True,exist_ok=True)
    if not dst.exists():shutil.copyfile(src,dst)
    assert dst.stat().st_size==row['bytes'] and sha(dst)==row['sha256'],dst
    verified.append(row)
    (OUT/'verified-progress.json').write_text(json.dumps(verified,indent=2)+'\n')
    print(f'Verified {len(verified)}/{len(expected)}: {row["path"]}',flush=True)
manifest={'files':[{k:v for k,v in row.items() if k!='source'} for row in expected]}
(OUT/'USB-FILES-SHA256.json').write_text(json.dumps(manifest,indent=2)+'\n')
shutil.copyfile(OUT/'USB-FILES-SHA256.json',USB/'USB-FILES-SHA256.json')
assert sha(OUT/'USB-FILES-SHA256.json')==sha(USB/'USB-FILES-SHA256.json')
assert len({row['path'] for row in expected})==len(expected)
for row in expected:
    assert sha(USB/row['path'])==row['sha256'],row['path']
report={'passed':True,'destination':str(USB),'files_verified':len(verified)+1,'bytes':sum(x['bytes'] for x in expected)+(USB/'USB-FILES-SHA256.json').stat().st_size,'elapsed_seconds':round(time.monotonic()-started,2),'manifest_sha256':sha(USB/'USB-FILES-SHA256.json'),'no_deletions':True}
(OUT/'copy-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2),flush=True)
