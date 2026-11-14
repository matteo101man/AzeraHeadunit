"""Enter only this test peripheral's freshly generated PIN on the task emulator."""
from pathlib import Path
import os,re,subprocess,time,xml.etree.ElementTree as ET
ROOT=Path('D:/AzeraEmulators');ADB=ROOT/'sdk/platform-tools/adb.exe'
os.environ['ANDROID_USER_HOME']=str(ROOT/'user')
def adb(*args):return subprocess.run([str(ADB),'-s','emulator-5556',*args],check=True,capture_output=True,text=True,timeout=12).stdout
def nodes():
    adb('shell','uiautomator','dump','/sdcard/azera-pair.xml')
    adb('pull','/sdcard/azera-pair.xml',str(ROOT/'android-build/pair.xml'))
    return list(ET.parse(ROOT/'android-build/pair.xml').iter('node'))
def tap(node):
    x,y,r,b=map(int,re.findall(r'\d+',node.get('bounds')))
    adb('shell','input','tap',str((x+r)//2),str((y+b)//2))
started=time.time();adb('shell','input','tap','360','265')
for attempt in range(4):
    view=nodes()
    if any(n.get('text')=='Pair Azera bridge' for n in view):break
else:raise RuntimeError('Task app pairing dialog did not appear')
pinfile=ROOT/'ble-lab/pairing-pin.txt'
assert pinfile.stat().st_mtime>=started,'Virtual bridge PIN is stale'
pin=pinfile.read_text().strip();assert re.fullmatch(r'\d{6}',pin)
tap(next(n for n in view if n.get('class')=='android.widget.EditText'))
adb('shell','input','text',pin)
view=nodes();assert any(n.get('class')=='android.widget.EditText' and n.get('text')==pin for n in view),'PIN entry did not match'
tap(next(n for n in view if n.get('resource-id')=='android:id/button1' and n.get('text').upper()=='PAIR'))
for attempt in range(4):
    view=nodes()
    text=[n.get('text') for n in view if n.get('text')]
    if any('Secure BLE link ready' in s for s in text):
        print('Android app confirmed secure BLE link to the virtual bridge');break
else:raise RuntimeError('Secure link not confirmed: '+repr(text))
