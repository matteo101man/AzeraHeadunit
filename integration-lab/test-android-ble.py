"""Exercise actual Android Activity + GATT + Java sender through virtual BLE.
Requires virtual-ble-bridge.py and a bonded AzeraPhone AVD. No physical radios.
"""
from pathlib import Path
import hashlib,json,os,subprocess,time,re,base64,xml.etree.ElementTree as ET
ROOT=Path('D:/AzeraEmulators');HERE=Path(__file__).resolve().parent
APK=HERE.parent/'phone-bridge/android/dist/AzeraBridgeLab.apk'
ADB=ROOT/'sdk/platform-tools/adb.exe';os.environ['ANDROID_USER_HOME']=str(ROOT/'user')
def adb(*args,**kw):return subprocess.run([str(ADB),'-s','emulator-5556',*args],check=True,capture_output=True,timeout=kw.pop('timeout',15),**kw)
fixture=bytes(range(256))*2;started=time.time();expected=hashlib.sha256(fixture).hexdigest()
for permission in ('android.permission.BLUETOOTH_SCAN','android.permission.BLUETOOTH_CONNECT'):adb('shell','pm','grant','local.azera.bridge',permission)
adb('shell','run-as local.azera.bridge sh -c "base64 -d > cache/azera-lab.bin"',input=base64.b64encode(fixture))
assert expected in adb('shell','run-as','local.azera.bridge','sha256sum','cache/azera-lab.bin').stdout.decode()
process=subprocess.Popen([str(ADB),'-s','emulator-5556','shell','am','instrument','-w','local.azera.bridge/.LabInstrumentation'],stdout=subprocess.PIPE,stderr=subprocess.PIPE)
paired=False;deadline=time.time()+220;last_view=None
try:
    while process.poll() is None and time.time()<deadline:
        adb('shell','uiautomator','dump','/sdcard/azera-lab-pair.xml')
        adb('pull','/sdcard/azera-lab-pair.xml',str(ROOT/'android-build/lab-pair.xml'))
        view=list(ET.parse(ROOT/'android-build/lab-pair.xml').iter('node'))
        visible=[n.get('text') for n in view if n.get('text')]
        if visible!=last_view:print('Android test UI:',visible,flush=True);last_view=visible
        if not paired and any(n.get('text')=='Pair Azera bridge' for n in view):
            pinfile=ROOT/'ble-lab/pairing-pin.txt';assert pinfile.stat().st_mtime>=started
            pin=pinfile.read_text().strip();assert re.fullmatch(r'\d{6}',pin)
            edit=next(n for n in view if n.get('class')=='android.widget.EditText')
            x,y,r,b=map(int,re.findall(r'\d+',edit.get('bounds')));adb('shell','input','tap',str((x+r)//2),str((y+b)//2))
            adb('shell','input','text',pin)
            adb('shell','uiautomator','dump','/sdcard/azera-lab-pair.xml')
            adb('pull','/sdcard/azera-lab-pair.xml',str(ROOT/'android-build/lab-pair.xml'))
            view=list(ET.parse(ROOT/'android-build/lab-pair.xml').iter('node'))
            assert any(n.get('class')=='android.widget.EditText' and n.get('text')==pin for n in view)
            button=next(n for n in view if n.get('resource-id')=='android:id/button1' and n.get('text').upper()=='PAIR')
            x,y,r,b=map(int,re.findall(r'\d+',button.get('bounds')));adb('shell','input','tap',str((x+r)//2),str((y+b)//2));paired=True
    if process.poll() is None:raise TimeoutError('Android instrumentation still running after 220 seconds')
    stdout,stderr=process.communicate(timeout=5);text=stdout.decode(errors='replace');print(text)
finally:
    if process.poll() is None:process.kill();process.wait();adb('shell','am','force-stop','local.azera.bridge')
state=json.loads((ROOT/'ble-lab/state.json').read_text())
assert 'INSTRUMENTATION_CODE: -1' in text and 'File verified and saved on the headunit.' in text,text
matches=[f for f in state['files'] if f['time']>=started and f['size']==512 and f['sha256']==expected]
assert matches,'Virtual receiver did not verify the exact Android fixture'
assert matches[-1]['authenticated'] and matches[-1]['encrypted']
report={'passed':True,'apkSHA256':hashlib.sha256(APK.read_bytes()).hexdigest(),'fixtureSHA256':expected,
        'instrumentation':text,'receiverFile':matches[-1],
        'framesFromPhone':state['framesFromPhone'],'framesToPhone':state['framesToPhone'],
        'scope':state['scope'],'labPairingDialogHandled':paired,'physicalBLETested':False,'nativeCEBackend':bool(state['nativeCEBackend'])}
(ROOT/'android-build/ble-integration.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
