from pathlib import Path
import hashlib,json,zipfile
ROOT=Path(__file__).resolve().parents[3]
SRC=ROOT/'usb-splash-recovery/AzeraSplashCheck-v3';USB=Path('E:/')
assert json.loads((ROOT/'usb-splash-recovery/arm-validation-v3.json').read_text())['passed']
assert json.loads((ROOT/'usb-splash-recovery/import-validation-v3.json').read_text())['passed']
assert json.loads((Path(__file__).with_name('native-validation.json')).read_text())['passed']
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
rows={p.name:{'bytes':p.stat().st_size,'sha256':sha(p)} for p in SRC.iterdir() if p.is_file() and p.name!='manifest.json'}
(SRC/'manifest.json').write_text(json.dumps({'package':SRC.name,'files':rows,'physical_device_tested':False,'native_scope':'Original ROM initial collection; physical DLL capture/OEM launch not verified'},indent=2)+'\n')
with zipfile.ZipFile(ROOT/'usb-splash-recovery/AzeraSplashCheck-v3-USB.zip','w',zipfile.ZIP_DEFLATED) as z:
 for p in sorted(SRC.iterdir()):
  assert p.is_file();z.write(p,SRC.name+'/'+p.name)
dst=USB/SRC.name;dst.mkdir(exist_ok=True);records=[]
for p in sorted(SRC.iterdir()):
 q=dst/p.name
 assert not q.exists(),'New v3 package should be fresh; preserve any existing file'
 with p.open('rb') as a,q.open('wb') as b:
  while True:
   chunk=a.read(65536)
   if not chunk:break
   b.write(chunk)
 assert sha(q)==sha(p),q
 records.append({'path':SRC.name+'/'+p.name,'bytes':p.stat().st_size,'sha256':sha(p)})
instructions=USB/'READ-ME-FIRST.txt'
text='''Splash tool updated to v3:
Run DiskB\\AzeraSplashCheck-v3\\AzeraSplashCheck.exe. It automatically copies the installed plugin into its fresh results folder. Return that entire folder for analysis.
For this damaged v7 case: use Quarantine damaged v7 in special CE startup. It preserves the original by renaming it in place; full USB backup is unavailable. Close the tool and restart normally, then check the display and camera.
Start Hyundai media now refuses an active plugin and avoids controller-triggered duplicate starts. It is a manual fallback button: it starts the factory controller if absent, then HGAMedia, and logs whether they remain running. An installed problematic plugin may reproduce the issue; copying it does not disable it. Normal display/camera recovery remains unverified.
Keep the USB connected until collection completes and the tool is closed.

'''+instructions.read_text(encoding='utf-8')
instructions.write_text(text,encoding='utf-8')
manifest=USB/'USB-FILES-SHA256.json';data=json.loads(manifest.read_text());indexed={r['path'].replace('\\','/'):r for r in data['files']}
for row in records:indexed[row['path']]=row
indexed['READ-ME-FIRST.txt']={'path':'READ-ME-FIRST.txt','bytes':instructions.stat().st_size,'sha256':sha(instructions)}
manifest.write_text(json.dumps({'files':list(indexed.values())},indent=2)+'\n')
report={'passed':True,'destination':str(dst),'files':records,'previous_results_untouched':True}
Path(__file__).with_name('usb-copy-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
