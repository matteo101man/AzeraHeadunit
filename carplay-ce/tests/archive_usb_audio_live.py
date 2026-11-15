"""Archive actual USB negotiated-PCM evidence, excluding firmware/executables."""
from pathlib import Path
import hashlib,json,shutil
ROOT=Path(__file__).resolve().parents[2];HERE=ROOT/'carplay-ce';BUILD=HERE/'build/usb-audio-live-tests';OUT=ROOT/'integration-lab/carplay-usb-audio-live'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
proof=json.loads((BUILD/'native-validation.json').read_text());audit=json.loads((BUILD/'checkpoint.json').read_text())
assert proof['passed'] and audit['passed'] and audit['nativeProofSHA256']==sha(BUILD/'native-validation.json')
assert audit['simultaneousUSBVideoTouchPCM'] and audit['negotiatedPCMPackets']==36
for n,h in proof['sourceSHA256'].items():assert sha(ROOT/n)==h,n
OUT.mkdir(exist_ok=True);share=Path(proof['run'])/'share'
for name in ['native-validation.json','checkpoint.json','capture-validation.json']:shutil.copyfile(BUILD/name,OUT/name)
shutil.copyfile(Path(proof['run'])/'boot.log',OUT/'boot.log')
shutil.copyfile(HERE/'build/usb-audio-preopen-host/build-validation.json',OUT/'host-build.json')
for pattern in ['usb-audio-*.bin','audio-dma-capture.bin','channel-wire-*.bin','channel-plaintext-*.bin','enrollment-vectors.json','usb-focus-activate.request']:
 for path in share.glob(pattern):shutil.copyfile(path,OUT/path.name)
for epoch,item in enumerate(proof['vectors']['epochs'],1):
 for kind in ['request','expected']:
  path=share/f'channel-{kind}-{epoch}-{item["audioSetupSeq"]}.bin';shutil.copyfile(path,OUT/path.name)
files={p.name:sha(p) for p in sorted(OUT.iterdir()) if p.is_file() and p.name!='manifest.json'}
report=dict(passed=True,producerSHA256=sha(Path(__file__)),scope='One actual native USB/IPv6 control, event, H264/touch and negotiated PCM run. Audio packets, unchanged waveOut write copies and post-driver DMA are synthetic test media. No real credentials, original firmware, driver or host executable included. Full UI/video/event replay uses the pinned D: run folder. Explicit lab factory authority, synthetic MFi/phone and host-sink preopen do not establish physical CarPlay/car acceptance.',SHA256=files)
(OUT/'manifest.json').write_text(json.dumps(report,indent=2)+'\n');assert all(sha(OUT/n)==h for n,h in files.items());print(f'Archived {len(files)} synthetic evidence files')
