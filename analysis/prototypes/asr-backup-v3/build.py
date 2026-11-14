from pathlib import Path
ROOT=Path(__file__).resolve().parents[3]
source=(ROOT/'analysis/prototypes/asr-backup/build.py').read_text().replace("OUT=ROOT/'usb-asr-backup/AzeraASRBackup-v2'","OUT=ROOT/'usb-asr-backup/AzeraASRBackup-v3'").replace("'asr-backup-build-validation.json'","'asr-backup-v3-build-validation.json'")
exec(compile(source,str(__file__),'exec'))
