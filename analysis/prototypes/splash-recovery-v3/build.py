from pathlib import Path
import json,hashlib,zlib
ROOT=Path(__file__).resolve().parents[3];HERE=Path(__file__).resolve().parent
(ROOT/'usb-splash-recovery').mkdir(exist_ok=True)
known=[];lines=['/* Generated from preserved local packages. */']
for v in (7,8,9,10):
    p=ROOT/f'usb-sky-menu/AzeraSkyMenu-v{v}/MatMessage.dll';b=p.read_bytes()
    lines.append(f'static const unsigned char plugin{v}[]={{')
    lines.extend(','.join(str(x) for x in b[i:i+32])+',' for i in range(0,len(b),32));lines.append('};')
    known.append({'version':v,'sha256':hashlib.sha256(b).hexdigest(),'bytes':len(b)})
lines+=['typedef struct {const unsigned char*data;U32 size,version;} PLUGIN;',
        'static const PLUGIN plugins[]={'+','.join(f'{{plugin{v},sizeof plugin{v},{v}}}' for v in (7,8,9,10))+'};']
files=[('\\DiskA\\application\\UComH_New.exe',ROOT/'My Device/DiskA/application/UComH_New.exe'),
       ('\\DiskA\\application\\AV\\HGAMedia.exe',ROOT/'My Device/DiskA/application/AV/HGAMedia.exe'),
       ('\\DiskA\\Shared\\osapi.dll',ROOT/'My Device/DiskA/Shared/osapi.dll'),
       ('\\DiskA\\Shared\\hmi.dll',ROOT/'My Device/DiskA/Shared/hmi.dll'),
       ('\\Windows\\AutoStartUp.exe',ROOT/'analysis/firmware/os-extracted/fs/Windows/AutoStartUp.exe'),
       ('\\Windows\\ddi.dll',ROOT/'analysis/firmware/os-extracted/fs/Windows/ddi.dll')]
lines+=['typedef struct {const W*path;U32 size,crc;} BASELINE;','static const BASELINE originals[]={']
base=[]
for path,p in files:
    b=p.read_bytes();crc=zlib.crc32(b)
    lines.append('{L('+json.dumps(path)+f'),{len(b)},0x{crc:08x}u}},')
    base.append({'device_path':path,'source':str(p),'bytes':len(b),'crc32':f'{crc:08x}','sha256':hashlib.sha256(b).hexdigest()})
lines.append('};');(HERE/'known.h').write_text('\n'.join(lines)+'\n')
(HERE/'baselines.json').write_text(json.dumps({'plugins':known,'original_files':base},indent=2)+'\n')
source=(ROOT/'analysis/prototypes/asr-backup/build.py').read_text().replace("OUT=ROOT/'usb-asr-backup/AzeraASRBackup-v2'","OUT=ROOT/'usb-splash-recovery/AzeraSplashCheck-v3'").replace("exe=OUT/'AzeraASRBackup.exe'","exe=OUT/'AzeraSplashCheck.exe'").replace("'asr-backup-build-validation.json'","'splash-recovery-build-validation.json'")
exec(compile(source,str(__file__),'exec'))
