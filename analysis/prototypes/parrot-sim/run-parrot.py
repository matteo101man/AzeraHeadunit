"""Original HGaPcomH/btNeoP against the private COM4 Parrot CK5050P rules peer."""
from pathlib import Path
import argparse,json,os,re,shutil,sys,time,hashlib
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[2];TOOLS=ROOT/'analysis/emulator-tools'
p=argparse.ArgumentParser();p.add_argument('rules');p.add_argument('--seconds',type=int,default=60);p.add_argument('--tag',default='parrot-listen');p.add_argument('--ucom-script');a=p.parse_args()
rules=Path(a.rules).resolve()
sys.path.insert(0,str(TOOLS));import test_azera_boot as boot
host=TOOLS/'parrot-host';boot.HOST=host;boot.DEVICE=host/'devices/azera-test'
shutil.copyfile(TOOLS/'cerf-source/build/Release/Win32/db.json',host/'db.json')
os.environ['CERF_AZERA_PARROT_SCRIPT']=str(rules)
bridge=HERE/'candidate'
stage=TOOLS/'virtual-DiskA/__btbridge';stage.mkdir(parents=True,exist_ok=True)
script=stage/'ucom-script.txt'
if a.ucom_script:shutil.copyfile(a.ucom_script,script)
elif script.exists():script.unlink()
result=boot.run(tag=a.tag,guest_additions=True,application=True,seconds=a.seconds,startup='bluetooth-owner-startup',homebrew_folder=bridge,ce_helper=bridge/'AbStartupProbe.exe')
log=TOOLS/f'azera-{a.tag}-boot.log';text=log.read_text(errors='replace')
out=HERE/'runs'/f'{a.tag}-{time.time_ns()}';out.mkdir(parents=True);shutil.copyfile(log,out/'boot.log')
lines=[l for l in text.splitlines() if ('Azera Parrot COM4' in l and ' reg ' not in l) or 'ABPROBE' in l or 'UCOMSIM' in l or '[BLUETOOTH]' in l or 'BlueTooth' in l]
(out/'parrot.log').write_text('\n'.join(lines)+'\n')
summary={'rules':str(rules),'rulesSHA256':hashlib.sha256(rules.read_bytes()).hexdigest(),'hostSHA256':hashlib.sha256((host/'cerf.exe').read_bytes()).hexdigest(),
 'hostLines':len([l for l in lines if 'host=' in l]),'unmatched':len([l for l in lines if 'matched=0' in l]),'banners':len([l for l in lines if 'banner=' in l]),'boot':result}
(out/'summary.json').write_text(json.dumps(summary,indent=1));print(out);print('\n'.join(lines[:80]))
