"""Original supervisor starts the adapted owner at its unchanged OEM path."""
from pathlib import Path
import sys,json,hashlib,time,shutil
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[2]
sys.path.insert(0,str(ROOT/'analysis/emulator-tools'))
from test_azera_boot import run
result=run(tag='bt-owner-startup',guest_additions=True,application=True,seconds=55,
 startup='bluetooth-owner-startup',homebrew_folder=HERE/'candidate',ce_helper=HERE/'candidate/AbStartupProbe.exe')
folder=HERE/'native-runs'/str(time.time_ns());folder.mkdir(parents=True)
log=folder/'startup.log';shutil.copyfile(ROOT/'analysis/emulator-tools/azera-bt-owner-startup-boot.log',log)
text=log.read_text(errors='replace')
checks={'original_supervisor_fixture':'synthetic UCom window; unchanged supervisor startup' in text,
 'owner_endpoint':'ABH: verified owner endpoint on HMI thread' in text,
 'cross_process_handshake':'ABPROBE: IPC ping 40000001' in text,
 'numerical_state_reply':'ABPROBE: state field0 40000000' in text,
 'single_owner':'ABPROBE: owner process count 00000001' in text,
 'unsupported_rejected':'ABPROBE: unsupported opcode 00000007' in text,
 'malformed_rejected':'ABPROBE: bad magic 00000002' in text}
report={'passed':all(checks.values()),'checks':checks,'bridge_sha256':hashlib.sha256((HERE/'candidate/ABH.dll').read_bytes()).hexdigest(),
 'supervisor_sha256':hashlib.sha256((ROOT/'My Device/DiskA/application/BT/HGaPcomH.exe').read_bytes()).hexdigest(),
 'log':str(log.relative_to(ROOT)),'log_sha256':hashlib.sha256(log.read_bytes()).hexdigest(),
 'fixtures':['UComH window only; no MICOM/Parrot replies','derived owner staged at OEM path in disposable shared filesystem'],
 'physical_verified':False,'boot':result}
(HERE/'startup-validation.json').write_text(json.dumps(report,indent=2)+'\n')
native=dict(report);native.update(kernel='unchanged original CE kernel under CERF',owner_sha256=hashlib.sha256((HERE/'candidate/btNeoP.exe').read_bytes()).hexdigest(),probe_sha256=hashlib.sha256((HERE/'candidate/AbStartupProbe.exe').read_bytes()).hexdigest(),native_positive_playback_tested=False,native_module_peer_attached=False,physical_audio_verified=False)
(HERE/'native-validation.json').write_text(json.dumps(native,indent=2)+'\n')
assert report['passed'],checks
print('Original supervisor startup and native IPC passed')
