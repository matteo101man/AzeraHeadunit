"""Archive authenticated audio-loss and queued-detach evidence, without firmware."""
from pathlib import Path
import hashlib,json,shutil
ROOT=Path(__file__).resolve().parents[2];HERE=ROOT/'carplay-ce';BUILD=HERE/'build/usb-audio-lifecycle-tests';OUT=ROOT/'integration-lab/carplay-usb-audio-lifecycle'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
proof=json.loads((BUILD/'native-validation.json').read_text());audit=json.loads((BUILD/'checkpoint.json').read_text())
assert proof['passed'] and audit['passed'] and audit['nativeProofSHA256']==sha(BUILD/'native-validation.json')
assert audit['actualAudioOwnershipWithdrawalOverUSBTested'] and audit['inFlightAudioAtUnplugTested'] and audit['negotiatedPCMPackets']==48
for n,h in proof['sourceSHA256'].items():assert sha(ROOT/n)==h,n
OUT.mkdir(exist_ok=True);run=Path(proof['run']);share=run/'share'
for name in ['native-validation.json','checkpoint.json','capture-validation.json','native-page.png']:shutil.copyfile(BUILD/name,OUT/name)
shutil.copyfile(run/'boot.log',OUT/'boot.log')
shutil.copyfile(HERE/'build/usb-audio-preopen-host/build-validation.json',OUT/'host-build.json')
for pattern in ['usb-audio-*.bin','usb-audio-loss-*.wire','usb-audio-loss-*.request','usb-audio-loss-*.reply','audio-dma-capture.bin','channel-wire-*.bin','channel-plaintext-*.bin','enrollment-vectors.json']:
 for path in share.glob(pattern):shutil.copyfile(path,OUT/path.name)
for epoch,item in enumerate(proof['vectors']['epochs'],1):
 for kind in ['request','expected']:
  path=share/f'channel-{kind}-{epoch}-{item["audioSetupSeq"]}.bin';shutil.copyfile(path,OUT/path.name)
files={p.name:sha(p) for p in sorted(OUT.iterdir()) if p.is_file() and p.name!='manifest.json'}
report=dict(passed=True,producerSHA256=sha(Path(__file__)),scope='One native CE paired USB run verifies audio-only ownership loss with native buffers pending, preserved screen/RECORD/local authority, and a third USB detach while driver headers are actually incomplete. Labeled dashboard and PCM are simulated phone data; factory grant/MFi/phone are fixtures. No real credentials, firmware or executables included. Full video/event replay uses the pinned D: folder.',SHA256=files)
(OUT/'manifest.json').write_text(json.dumps(report,indent=2)+'\n');assert all(sha(OUT/n)==h for n,h in files.items());print(f'Archived {len(files)} lifecycle evidence files')
