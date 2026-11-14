from pathlib import Path
import json,zipfile,hashlib
ROOT=Path(__file__).resolve().parents[3];OUT=ROOT/'usb-asr-backup';FOLDER=OUT/'AzeraASRBackup-v2'
files=['AzeraASRBackup.exe','README.txt']
manifest={'version':2,'source':r'\DiskA2\ASR_DB','files':{n:{'bytes':(FOLDER/n).stat().st_size,'sha256':hashlib.sha256((FOLDER/n).read_bytes()).hexdigest()} for n in files}}
(FOLDER/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n',encoding='utf-8')
archive=OUT/'AzeraASRBackup-v2-USB.zip'
with zipfile.ZipFile(archive,'w',zipfile.ZIP_DEFLATED) as z:
 for n in files+['manifest.json']:z.write(FOLDER/n,'AzeraASRBackup-v2/'+n)
report={'archive':str(archive),'bytes':archive.stat().st_size,'sha256':hashlib.sha256(archive.read_bytes()).hexdigest(),'manifest':manifest,'physical_device_tested':False}
(OUT/'package-validation-v2.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8');print(json.dumps(report,indent=2))
