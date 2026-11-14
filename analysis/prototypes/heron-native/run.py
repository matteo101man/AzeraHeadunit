from pathlib import Path
import sys,json,shutil
ROOT=Path(__file__).resolve().parents[3];sys.path.insert(0,str(ROOT/'analysis/emulator-tools'));import test_azera_boot
share=ROOT/'analysis/emulator-tools/virtual-DiskA/__homebrew_test';share.mkdir(exist_ok=True)
for name in ('AzeraHeronSplash.exe','HeronSplash.bmp'):shutil.copyfile(ROOT/'usb-sky-menu/AzeraSafeMenu-v1'/name,share/name)
shutil.copyfile(Path(__file__).with_name('native')/'HeronNativeStage.exe',share/'HeronNativeStage.exe')
original=test_azera_boot.subprocess.Popen

def start(*a,**kw):
 config=test_azera_boot.DEVICE/'cerf-user.json';data=json.loads(config.read_text());data['guest_additions']['autorun']=[r'\DiskA\__homebrew_test\AzeraMenuPreviewStage.exe',r'\DiskA\__homebrew_test\HeronNativeStage.exe',r'\DiskA\__homebrew_test\AzeraWindowProbe.exe'];config.write_text(json.dumps(data,indent=2));return original(*a,**kw)

test_azera_boot.subprocess.Popen=start
test_azera_boot.run(tag='heron-startup',guest_additions=True,application=True,startup='controller-plugin',readonly_maps=True,homebrew_folder=ROOT/'usb-sky-menu/AzeraSafeMenu-v1',micom_preview=True,capture_frames=True,window_probe=True,input_script=Path(__file__).with_name('input.json'),seconds=220)
