from pathlib import Path
import sys,json,shutil
ROOT=Path(__file__).resolve().parents[3]
sys.path.insert(0,str(ROOT/'analysis/emulator-tools'))
import test_azera_boot
share=ROOT/'analysis/emulator-tools/virtual-DiskA/__homebrew_test'
marker=share/'bt-native-continue.txt'
if marker.exists(): marker.unlink()
shutil.copyfile(Path(__file__).with_name('native-monitor')/'BtRouteMonitor.exe',share/'BtRouteMonitor.exe')
original=test_azera_boot.subprocess.Popen
def start(*args,**kwargs):
    config=test_azera_boot.DEVICE/'cerf-user.json'
    data=json.loads(config.read_text())
    data['guest_additions']['autorun'].append(r'\DiskA\__homebrew_test\BtRouteMonitor.exe')
    config.write_text(json.dumps(data,indent=2))
    return original(*args,**kwargs)
test_azera_boot.subprocess.Popen=start
test_azera_boot.run(tag='safe-menu-bt-diagnostics',guest_additions=True,
 application=True,startup='controller-plugin',homebrew_folder=ROOT/'usb-sky-menu/AzeraSafeMenu-v1',
 micom_preview=True,capture_frames=True,input_script=Path(__file__).with_name('native-direct-input.json'),seconds=270)
