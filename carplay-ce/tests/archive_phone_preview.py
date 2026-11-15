"""Save the native CE dashboard screenshot and independently checked inputs."""
from pathlib import Path
import hashlib,json,shutil
ROOT=Path(__file__).resolve().parents[2];HERE=ROOT/'carplay-ce';BUILD=HERE/'build/usb-phone-preview-tests';OUT=ROOT/'integration-lab/carplay-phone-preview'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
proof=json.loads((BUILD/'native-validation.json').read_text());audit=json.loads((BUILD/'checkpoint.json').read_text())
assert proof['passed'] and audit['passed'] and audit['nativeProofSHA256']==sha(BUILD/'native-validation.json')
assert audit['phoneDashboardPreviewTested'] and not audit['diagnosticBarsUsed']
for n,h in proof['sourceSHA256'].items():assert sha(ROOT/n)==h,n
OUT.mkdir(exist_ok=True);share=Path(proof['run'])/'share'
for name in ['native-validation.json','checkpoint.json','capture-validation.json','native-page.png']:shutil.copyfile(BUILD/name,OUT/name)
assert sha(OUT/'native-page.png')==audit['previewNativePageSHA256']
for name in ['preview-artwork.json','preview-00.png','source.h264','screen-vectors.json']:shutil.copyfile(share/'screen-fixture'/name,OUT/name)
shutil.copyfile(share/'usb-main-page-1.bin',OUT/'native-page.rgb565')
files={p.name:sha(p) for p in sorted(OUT.iterdir()) if p.is_file() and p.name!='manifest.json'}
(OUT/'manifest.json').write_text(json.dumps(dict(passed=True,producerSHA256=sha(Path(__file__)),scope='Labeled simulated-phone dashboard carried by actual encrypted USB/H264 and read back from the native CE window. No real phone apps, live navigation or media claimed; no firmware/executables included. Full protocol replay uses the pinned local D: fixture.',SHA256=files),indent=2)+'\n');assert all(sha(OUT/n)==h for n,h in files.items())
print(f'Archived {len(files)} preview evidence files')
