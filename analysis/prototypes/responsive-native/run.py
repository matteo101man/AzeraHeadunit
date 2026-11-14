from pathlib import Path
import sys,json,shutil,hashlib
ROOT=Path(__file__).resolve().parents[3];HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(ROOT/'analysis/emulator-tools'))
import test_azera_boot
share=ROOT/'analysis/emulator-tools/virtual-DiskA/__homebrew_test'
shutil.copyfile(HERE/'native/ResponsiveNativeProbe.exe',share/'ResponsiveNativeProbe.exe')
original=test_azera_boot.subprocess.Popen
def start(*args,**kwargs):
    config=test_azera_boot.DEVICE/'cerf-user.json';data=json.loads(config.read_text())
    data['guest_additions']['autorun'].append(r'\DiskA\__homebrew_test\ResponsiveNativeProbe.exe')
    config.write_text(json.dumps(data,indent=2));return original(*args,**kwargs)
test_azera_boot.subprocess.Popen=start
folder=ROOT/'usb-sky-menu/AzeraSafeMenu-v1'
hashes={n:hashlib.sha256((folder/n).read_bytes()).hexdigest() for n in ('MatMessage.dll','AzeraScene.dll')}
(HERE/'input.json').write_text(json.dumps([{'at':50,'action':'RADIO'},{'at':65,'action':'PENDOWN','x':700,'y':426},{'at':67,'action':'PENUP','x':700,'y':426},{'at':85,'action':'PENDOWN','x':620,'y':36},{'at':87,'action':'PENUP','x':620,'y':36}]))
report=test_azera_boot.run(tag='responsive-native-writer-current',guest_additions=True,application=True,startup='controller-plugin',homebrew_folder=folder,micom_preview=True,capture_frames=True,input_script=HERE/'input.json',seconds=125)
report['candidateHashes']=hashes
exports=[]
for p in share.glob('responsive-Azera-menu-runtime-*.txt'):
    dest=HERE/p.name;shutil.copyfile(p,dest);exports.append(str(dest))
report['exportedRuntimeFiles']=exports
(HERE/'report.json').write_text(json.dumps(report,indent=2)+'\n')
