"""Seal the existing latest supervisor run after asserting its current identities."""
from pathlib import Path
import json,hashlib
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[2]
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
report=json.loads((HERE/'startup-validation.json').read_text())
log=ROOT/report['log'];assert sha(log)==report['log_sha256']
assert report['passed'] and report['bridge_sha256']==sha(HERE/'candidate/ABH.dll')
text=log.read_text(errors='replace')
assert 'ABPROBE: owner process count 00000001' in text and 'ABPROBE: state field0 40000000' in text
report['checks']['numerical_state_reply']=True
(HERE/'startup-validation.json').write_text(json.dumps(report,indent=2)+'\n')
native=dict(report);native.update(kernel='unchanged original CE kernel under CERF',owner_sha256=sha(HERE/'candidate/btNeoP.exe'),probe_sha256=sha(HERE/'candidate/AbStartupProbe.exe'),native_positive_playback_tested=False,native_module_peer_attached=False,physical_audio_verified=False)
(HERE/'native-validation.json').write_text(json.dumps(native,indent=2)+'\n')
print('Seven current supervisor/native IPC checks sealed from preserved log')
