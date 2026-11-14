from pathlib import Path
import sys,shutil,json,psutil
ROOT=Path(__file__).resolve().parents[3];HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(ROOT/'analysis/emulator-tools'));import test_azera_boot as boot
if any((p.info['name'] or '').lower()=='cerf.exe' for p in psutil.process_iter(['name'])):raise RuntimeError('Stop existing emulator first')
fixture=ROOT/'analysis/prototypes/usb-startup/asr-v3-native-v1/virtual-DiskB';fixture.mkdir(parents=True,exist_ok=True)
shutil.copyfile(ROOT/'usb-asr-backup/AzeraASRBackup-v3/AzeraASRBackup.exe',fixture/'AzeraUsbStartupProbe.exe')
marker=fixture/'Azera-ASR-backup/Run00000001/report.txt';assert not marker.exists()
result=boot.run(tag='asr-backup-v3-thread',guest_additions=True,seconds=45,usb_startup_test_root=fixture,usb_startup_positive_control=True,private_completion_marker=(marker,'REQUIRED VOICE FONT NOT COPIED'),stop_on_private_exception=True)
log=marker.read_text(encoding='utf-16') if marker.exists() else ''
assert 'WORKER joined' in log and 'SUMMARY' in log and not result['fatalReported'] and not result['stoppedOnPrivateException'],log
(HERE/'native-validation.json').write_text(json.dumps({'passed':True,'boot':result,'report':str(marker),'physical_device_tested':False,'scope':'Actual original CE thread creation, critical sections, GUI and worker join; missing-ASR path. No physical media or complete voice data available in this native fixture.'},indent=2)+'\n')
print('Native threaded CE collector startup/join passed')
