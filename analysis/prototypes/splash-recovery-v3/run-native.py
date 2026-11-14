"""Original-ROM USB-share execution. No physical USB or car state used."""
from pathlib import Path
import sys,shutil,json,psutil
ROOT=Path(__file__).resolve().parents[3];HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(ROOT/'analysis/emulator-tools'));import test_azera_boot as boot
if any((p.info['name'] or '').lower()=='cerf.exe' for p in psutil.process_iter(['name'])):raise RuntimeError('Existing emulator must be stopped first')
fixture=ROOT/'analysis/prototypes/usb-startup/splash-native-v3-retry2/virtual-DiskB'
fixture.mkdir(parents=True,exist_ok=True)
shutil.copyfile(ROOT/'usb-splash-recovery/AzeraSplashCheck-v3/AzeraSplashCheck.exe',fixture/'AzeraUsbStartupProbe.exe')
marker=fixture/'Azera-splash-results/Run00000001/report.txt'
assert not marker.exists(),'Preserve old run and use a fresh native fixture'
result=boot.run(tag='splash-check-v3-retry2',guest_additions=True,seconds=90,usb_startup_test_root=fixture,usb_startup_positive_control=True,private_completion_marker=(marker,'INITIAL COLLECTION COMPLETE'),stop_on_private_exception=True)
report=marker.read_text(encoding='utf-16') if marker.exists() else ''
assert 'INITIAL COLLECTION COMPLETE' in report and 'PROCESS explorer.exe' in report,report
assert not result['fatalReported'] and not result['stoppedOnPrivateException'],result
(HERE/'native-validation.json').write_text(json.dumps({'passed':True,'boot':result,'report':str(marker),'physical_car_tested':False,'oem_display_recovery_verified':False,'scope':'Unchanged original CE ROM; host-injected USB execution and actual Toolhelp/process/registry/window/log API use. No OEM DiskA share or MICOM/display fault modeled.'},indent=2)+'\n')
print('Native CE initial diagnostic collection passed')
