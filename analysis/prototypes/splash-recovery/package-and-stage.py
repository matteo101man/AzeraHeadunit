from pathlib import Path
import hashlib,json,shutil,zipfile,sys
ROOT=Path(__file__).resolve().parents[3];USB=Path('E:/');sys.path.insert(0,str(ROOT/'analysis/collector-tools'));import pefile
core=pefile.PE(str(ROOT/'analysis/firmware/os-extracted/fs/Windows/coredll.dll'));exports={s.name.decode():s.ordinal for s in core.DIRECTORY_ENTRY_EXPORT.symbols if s.name}
records=[]
def digest(p):
 h=hashlib.sha256()
 with p.open('rb') as f:
  while True:
   b=f.read(65536)
   if not b:break
   h.update(b)
 return h.hexdigest()
for parent,folder,exe in [('usb-splash-recovery','AzeraSplashCheck-v1','AzeraSplashCheck.exe'),('usb-asr-backup','AzeraASRBackup-v3','AzeraASRBackup.exe')]:
 src=ROOT/parent/folder;pe=pefile.PE(str(src/exe));names=[i.name.decode() for d in pe.DIRECTORY_ENTRY_IMPORT for i in d.imports];assert all(n in exports for n in names)
 rows={p.name:{'bytes':p.stat().st_size,'sha256':hashlib.sha256(p.read_bytes()).hexdigest()} for p in src.iterdir() if p.is_file() and p.name!='manifest.json'}
 (src/'manifest.json').write_text(json.dumps({'package':folder,'files':rows,'physical_device_tested':False},indent=2)+'\n')
 archive=ROOT/parent/(folder+'-USB.zip')
 with zipfile.ZipFile(archive,'w',zipfile.ZIP_DEFLATED) as z:
  for p in sorted(src.iterdir()):
   assert p.is_file();z.write(p,folder+'/'+p.name)
 dst=USB/folder;dst.mkdir(exist_ok=True)
 for p in sorted(src.iterdir()):
  q=dst/p.name;h=digest(p)
  if not q.exists() or digest(q)!=h:
   print('Writing '+folder+'/'+p.name+' in 64 KiB chunks',flush=True)
   with p.open('rb') as a,q.open('wb') as b:
    while True:
     block=a.read(65536)
     if not block:break
     b.write(block)
  assert digest(q)==h
  records.append({'path':folder+'/'+p.name,'bytes':p.stat().st_size,'sha256':h})
 print('Copied and verified '+folder,flush=True)
summary=ROOT/'analysis/prototypes/splash-recovery/usb-copy-validation.json';summary.write_text(json.dumps({'passed':True,'destination':str(USB),'files':records,'no_previous_results_modified':True},indent=2)+'\n')
# Update our own USB instructions and managed-file manifest; preserve all car results.
instructions=USB/'READ-ME-FIRST.txt';text=instructions.read_text(encoding='utf-8')
text='''Latest tools added October 7, 2026:
1. Splash issue: open CE and run DiskB\\AzeraSplashCheck-v1\\AzeraSplashCheck.exe. It saves diagnostic results, checks whether the homebrew DLL was actually removed, and offers a verified backup/quarantine for an exact known remaining plugin. See its README. Return the entire new Azera-splash-results\\RunNNNNNNNN folder. Physical display repair remains unverified.
2. ASR: use DiskB\\AzeraASRBackup-v3\\AzeraASRBackup.exe for a responsive worker-thread retry. V2 results remain preserved. The latest stopped voice font is incomplete (9,306,112 / 61,348,187 bytes); do not use it as a complete model.
Do not reinstall Homebrew until the normal OEM display and reversing camera work again.

'''+text
instructions.write_text(text,encoding='utf-8')
manifest=USB/'USB-FILES-SHA256.json';data=json.loads(manifest.read_text());indexed={r['path'].replace('\\','/'):r for r in data['files']}
for r in records:indexed[r['path']]=r
indexed['READ-ME-FIRST.txt']={'path':'READ-ME-FIRST.txt','bytes':instructions.stat().st_size,'sha256':hashlib.sha256(instructions.read_bytes()).hexdigest()}
manifest.write_text(json.dumps({'files':list(indexed.values())},indent=2)+'\n')
print('USB packages and instructions ready; prior results untouched',flush=True)
