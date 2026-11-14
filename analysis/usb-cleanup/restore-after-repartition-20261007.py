"""Run only after the identity-guarded USB repartition script reports success."""
from pathlib import Path
import json
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
state=json.loads((HERE/'repartition-result-20261007.json').read_text(encoding='utf-8-sig'))
assert state['passed'] and state['stage']=='complete',state
source=(HERE/'restore-formatted-usb-20261007.py').read_text(encoding='utf-8')
source=source.replace("OUT=ROOT/'analysis/usb-cleanup/restored-20261007'","OUT=ROOT/'analysis/usb-cleanup/restored-after-repartition-20261007'")
source=source.replace("add_folder(ROOT/'usb-asr-backup/AzeraASRBackup-v2','AzeraASRBackup-v2')", "add_folder(ROOT/'usb-asr-backup/AzeraASRBackup-v3','AzeraASRBackup-v3')\nadd_folder(ROOT/'usb-splash-recovery/AzeraSplashCheck-v1','AzeraSplashCheck-v1')\nadd_folder(ROOT/'analysis/device-results/asr-backup-stopped-20261007/Run00000001','AzeraASRBackup-v3/PreviousIncompleteResults/v2/Run00000001')")
source=source.replace("'AzeraASRBackup-v2/PreviousIncompleteResults/Run00000001'","'AzeraASRBackup-v3/PreviousIncompleteResults/v1/Run00000001'")
source=source.replace('AzeraASRBackup-v2','AzeraASRBackup-v3')
source=source.replace('PreviousIncompleteResults inside AzeraASRBackup-v3 preserves the interrupted v1 run.', 'PreviousIncompleteResults inside AzeraASRBackup-v3 preserves both interrupted v1 and stopped v2 runs.')
source=source.replace('The required voice font there is 0 bytes and cannot be used for recognition.', 'The v1 font is empty; the v2 font contains only 9,306,112 of 61,348,187 bytes. Neither is complete enough for recognition.')
source=source.replace('Next voice-data collection:', 'First run DiskB\\\\AzeraSplashCheck-v1\\\\AzeraSplashCheck.exe from CE. It checks the actual plugin and logs startup/process/window evidence. If it finds a known remaining plugin, Disable known homebrew backs it up and quarantines it. Read its README and return the entire new Azera-splash-results run. Physical repair remains unverified.\n\nNext voice-data collection:')
source=source.replace("if not dst.exists():shutil.copyfile(src,dst)","""if not dst.exists():
        print('Writing '+row['path'],flush=True)
        with src.open('rb') as a,dst.open('wb') as b:
            while True:
                chunk=a.read(65536)
                if not chunk:break
                b.write(chunk)""")
exec(compile(source,str(HERE/'restore-formatted-usb-20261007.py'),'exec'))
