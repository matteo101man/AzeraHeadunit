"""Package direct USB prototype only. Never installs or touches release trees."""
from pathlib import Path
import json,hashlib,zipfile
ROOT=Path(__file__).resolve().parent
files=[]
for folder in ['ce','core','iphone','tests','tools']:
    for p in (ROOT/folder).rglob('*'):
        if not p.is_file() or any(x in p.relative_to(ROOT).parts for x in ['build','__pycache__','node_modules','.expo','.expo-export','ios-generated']):continue
        if 'iphone/expo/ios/' in p.as_posix() or 'iphone/expo/android/' in p.as_posix():continue
        if p.suffix in ['.exe','.pyc','.pid','.o','.bin']:continue
        files.append(p)
files += [ROOT/'README.md',ROOT/'package.py',ROOT/'.gitignore']
files += [p for p in (ROOT/'dist').iterdir() if p.suffix in ['.dll','.exe','.json'] and p.name!='manifest.json']
files += [ROOT/'dist/ui-preview.png']
manifest={'hardware_tested':False,'iphone_app_compiled':False,'phone_product_id_observed':(ROOT/'dist/iphone-pc-usb-inventory.json').exists(),
          'files':{str(p.relative_to(ROOT)).replace('\\','/'):{'bytes':p.stat().st_size,'sha256':hashlib.sha256(p.read_bytes()).hexdigest()} for p in sorted(files)}}
manifest_path=ROOT/'dist/manifest.json';manifest_path.write_text(json.dumps(manifest,indent=2));files.append(manifest_path)
target=ROOT/'dist/AzeraIPhone-direct-usb-lab.zip'
with zipfile.ZipFile(target,'w',zipfile.ZIP_DEFLATED) as archive:
    for p in files:archive.write(p,p.relative_to(ROOT))
print(json.dumps({'package':str(target),'bytes':target.stat().st_size,'sha256':hashlib.sha256(target.read_bytes()).hexdigest(),'files':len(files)},indent=2))
