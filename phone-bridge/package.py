"""Package only this prototype; no release/Homebrew tree modifications."""
from pathlib import Path
import hashlib,json,shutil,zipfile
ROOT=Path(__file__).resolve().parent
build=ROOT/'firmware/.pio/build/azera_bridge_s3'
out=ROOT/'dist';out.mkdir(exist_ok=True)
for src,dst in [('firmware.bin','esp32s3-firmware.bin'),('bootloader.bin','esp32s3-bootloader.bin'),('partitions.bin','esp32s3-partitions.bin')]:
    shutil.copyfile(build/src,out/dst)
(out/'firmware-flash-layout.txt').write_text('ESP32-S3-DevKitC-1 N8, DIO, 80MHz, 8MB\n0x0000 esp32s3-bootloader.bin\n0x8000 esp32s3-partitions.bin\n0x10000 esp32s3-firmware.bin\nPrefer PlatformIO upload for the configured board. No hardware has been flashed.\n')
files=[]
for folder in ['ce','shared','firmware','iphone','tests','tools']:
    for p in (ROOT/folder).rglob('*'):
        rel=p.relative_to(ROOT)
        if not p.is_file() or any(x in rel.parts for x in ['build','.pio','managed_components','__pycache__']):continue
        if p.suffix in ['.exe','.o','.pyc'] or (p.name.startswith('sdkconfig.') and p.name!='sdkconfig.defaults'):continue
        files.append(p)
files += [ROOT/'README.md',ROOT/'package.py',ROOT/'.gitignore']
files += [p for p in out.iterdir() if p.suffix in ['.bin','.dll','.exe','.json','.txt'] and p.name!='manifest.json']
manifest={str(p.relative_to(ROOT)).replace('\\','/'):{'bytes':p.stat().st_size,'sha256':hashlib.sha256(p.read_bytes()).hexdigest()} for p in sorted(files)}
(out/'manifest.json').write_text(json.dumps({'physical_tested':False,'iphone_build_tested':False,'files':manifest},indent=2))
files.append(out/'manifest.json')
with zipfile.ZipFile(out/'AzeraPhoneBridge-bench-prototype.zip','w',zipfile.ZIP_DEFLATED) as z:
    for p in files:z.write(p,p.relative_to(ROOT))
print('Packaged',len(files),'files:',out/'AzeraPhoneBridge-bench-prototype.zip')
