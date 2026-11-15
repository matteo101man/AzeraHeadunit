"""Save the new synthetic audio evidence without distributing firmware or hosts."""
from pathlib import Path
import hashlib,json,shutil

ROOT=Path(__file__).resolve().parents[2];HERE=ROOT/'carplay-ce'
OUT=ROOT/'integration-lab/carplay-usb-audio';OUT.mkdir(parents=True,exist_ok=True)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
host=HERE/'build/usb-audio-host/build-validation.json'
h=json.loads(host.read_text());assert h['passed']
for n,d in h['sourceSHA256'].items():assert sha(ROOT/n)==d,n
shutil.copyfile(host,OUT/'host-build.json')
for label,folder in [('usb','usb-audio-host-tests'),('audio','audio-resource-composite-native-tests')]:
 build=HERE/'build'/folder;native=build/'native-validation.json';checkpoint=build/'checkpoint.json'
 proof=json.loads(native.read_text());audit=json.loads(checkpoint.read_text())
 assert proof['passed'] and audit['passed'] and audit['nativeProofSHA256']==sha(native)
 assert audit['combinedHostSHA256']==h['privateHostSHA256']
 for n,d in proof['sourceSHA256'].items():assert sha(ROOT/n)==d,n
 share=Path(proof['run'])/'share';dest=OUT/label;dest.mkdir(exist_ok=True)
 for p in [native,checkpoint]:shutil.copyfile(p,dest/p.name)
 patterns=['usb-audio-idle-*.bin'] if label=='usb' else ['audio-packets-*.bin','audio-resource-*.bin','audio-session-*.bin','audio-session-vectors.json','audio-dma-capture.bin']
 for pattern in patterns:
  for p in share.glob(pattern):shutil.copyfile(p,dest/p.name)
 if label=='audio':shutil.copyfile(build/'capture-validation.json',dest/'dma-capture-validation.json')
files={p.relative_to(OUT).as_posix():sha(p) for p in sorted(OUT.rglob('*')) if p.is_file() and p.name!='manifest.json'}
manifest=dict(passed=True,producerSHA256=sha(Path(__file__)),scope='Synthetic audio fixtures and new USB idle records plus full native/audit reports. No original ROM, native driver or emulator executable distributed. USB/video/touch full replay uses the local run paths pinned in the reports. USB and PCM proofs are separate runs on the same host; simultaneous negotiated USB audio remains pending.',SHA256=files)
(OUT/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
assert all(sha(OUT/n)==d for n,d in files.items());print(f'Archived {len(files)} files')
