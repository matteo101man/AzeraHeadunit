from pathlib import Path
import sys,json,hashlib,shutil,time
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[2]
sys.path.insert(0,str(ROOT/'analysis/emulator-tools'))
from test_azera_boot import run
result=run(tag='bt-owner-bridge',guest_additions=True,application=True,seconds=40,
           startup='bluetooth-bridge',homebrew_folder=HERE/'candidate',ce_helper=HERE/'candidate/AbProbe.exe',
           capture_frames=False,pcm_preview=False)
(HERE/'native-result.json').write_text(json.dumps(result,indent=2)+'\n')
source_log=ROOT/'analysis/emulator-tools/azera-bt-owner-bridge-boot.log'
run_folder=HERE/'native-runs'/str(time.time_ns());run_folder.mkdir(parents=True,exist_ok=True)
log=run_folder/'boot.log';shutil.copyfile(source_log,log);text=log.read_text(errors='replace')
checks={'owner_endpoint_verified':'ABH: verified owner endpoint on HMI thread' in text,
        'cross_process_version':'ABPROBE: IPC ping 40000001' in text,
        'numerical_state_reply':'ABPROBE: state field0 40000000' in text,
        'unsupported_rejected':'ABPROBE: unsupported opcode 00000007' in text,
        'malformed_rejected':'ABPROBE: bad magic 00000002' in text}
report={'passed':all(checks.values()),'checks':checks,'kernel':'unchanged original CE kernel under CERF',
        'owner_sha256':hashlib.sha256((HERE/'candidate/btNeoP.exe').read_bytes()).hexdigest(),
        'bridge_sha256':hashlib.sha256((HERE/'candidate/ABH.dll').read_bytes()).hexdigest(),
        'probe_sha256':hashlib.sha256((HERE/'candidate/AbProbe.exe').read_bytes()).hexdigest(),
        'log':str(log.relative_to(ROOT)),'log_sha256':hashlib.sha256(log.read_bytes()).hexdigest(),
        'native_positive_playback_tested':False,'native_module_peer_attached':False,'physical_audio_verified':False,
        'notes':['Native source/module state is zero because no MICOM/Parrot peer is attached.',
                 'Only read-only handshake/state and malformed/unsupported IPC tested natively.',
                 'CERF exits at its intentional bounded deadline; timeout exit124 is not an application assertion result.']}
(HERE/'native-validation.json').write_text(json.dumps(report,indent=2)+'\n')
assert report['passed'],checks
print('5 native CE owner/IPC checks passed')
