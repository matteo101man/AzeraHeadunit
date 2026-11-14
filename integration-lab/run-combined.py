"""Own and follow the coupled Android/BLE/original-CE run to terminal results."""
from pathlib import Path
import hashlib,json,os,re,struct,subprocess,sys,time,zlib
ROOT=Path(__file__).resolve().parents[1];LAB=ROOT/'integration-lab'
run=LAB/'combined-runs'/str(time.time_ns());run.mkdir(parents=True)
started=time.time();native=None;bridge=None;session=None;error=None
report={'passed':False,'started':started,'logs':str(run),'physicalRadioTested':False,'physicalUSBTested':False}
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def load(p):return json.loads(p.read_text())
def ce_status(path):
    try:b=path.read_bytes()
    except (FileNotFoundError,PermissionError):return None
    if len(b)!=48 or b[:4]!=b'AZC1' or zlib.crc32(b[:-4])!=int.from_bytes(b[-4:],'little'):return None
    return struct.unpack('<10I',b[4:44])
def live(proc,label):
    if proc.poll() is not None:raise RuntimeError(label+' stopped early; inspect '+str(run))
def owned(candidate,proc):
    return candidate['created']>=started and (candidate['pid']==proc.pid or candidate.get('parentPid')==proc.pid)
try:
    native_log=(run/'native.log').open('w')
    native=subprocess.Popen([sys.executable,str(ROOT/'usb-sky-menu/source-replacement/run-combined-bridge-native.py')],stdout=native_log,stderr=subprocess.STDOUT,cwd=ROOT)
    deadline=time.monotonic()+120;previous=None
    while time.monotonic()<deadline:
        live(native,'Native CE runner')
        p=LAB/'ce-combined-session.json'
        if p.exists():
            candidate=load(p)
            if owned(candidate,native):
                status=ce_status(Path(candidate['share'])/'Relay/ce-ready.azstate')
                if status and status[3]==1 and status[4]==0 and previous is not None and status[0]!=previous:
                    session=candidate;break
                if status:previous=status[0]
        time.sleep(.2)
    if session is None:raise TimeoutError('Original CE worker did not become live/ready')
    print('Original CE inbox worker live',flush=True)
    bridge_log=(run/'bridge.log').open('w')
    bridge=subprocess.Popen(['D:/AzeraEmulators/ble-venv/Scripts/python.exe',str(LAB/'virtual-ble-bridge.py'),'--ce-share',session['share']],stdout=bridge_log,stderr=subprocess.STDOUT,cwd=ROOT)
    deadline=time.monotonic()+15
    while time.monotonic()<deadline:
        live(bridge,'Virtual BLE bridge');live(native,'Native CE runner')
        state=load(Path('D:/AzeraEmulators/ble-lab/state.json'))
        if state['started']>=started and state['nativeCEBackend'] and state.get('advertising'):break
        time.sleep(.1)
    else:raise TimeoutError('Virtual BLE bridge did not advertise')
    android_log=(run/'android.log').open('w')
    android=subprocess.Popen([sys.executable,str(LAB/'test-android-ble.py')],stdout=android_log,stderr=subprocess.STDOUT,cwd=ROOT)
    deadline=time.monotonic()+240
    while android.poll() is None and time.monotonic()<deadline:
        live(native,'Native CE runner');live(bridge,'Virtual BLE bridge');time.sleep(.2)
    if android.poll() is None:
        android.terminate();android.wait(timeout=10);raise TimeoutError('Android controller exceeded its bounded run')
    if android.returncode:raise RuntimeError('Android integration failed; inspect android.log')
    proof=load(Path('D:/AzeraEmulators/android-build/ble-integration.json'))
    assert proof['passed'] and proof['nativeCEBackend'] and proof['receiverFile']['time']>=started
    file=Path(proof['receiverFile']['ceFile']).resolve();inbox=(Path(session['share'])/'GMarketInbox').resolve()
    assert file.parent==inbox and file.stat().st_size==512
    assert sha(file)==proof['fixtureSHA256']==proof['receiverFile']['sha256']
    assert proof['receiverFile']['authenticated'] and proof['receiverFile']['encrypted']
    assert not list(inbox.glob('*.azpart'))
    report['android']=proof;report['ceFile']=str(file)
    print('Android verified the exact file saved by the original CE application',flush=True)
except Exception as exc:
    error=exc;report['error']=type(exc).__name__+': '+str(exc)
finally:
    if session:
        (Path(session['share'])/'Relay/ce-stop.azctl').write_bytes(b'AZS1')
    elif native is not None:
        p=LAB/'ce-combined-session.json'
        if p.exists():
            candidate=load(p)
            if owned(candidate,native):(Path(candidate['share'])/'Relay/ce-stop.azctl').write_bytes(b'AZS1')
    if native is not None:
        try:native.wait(timeout=45)
        except subprocess.TimeoutExpired:
            report['nativeStillRunningPID']=native.pid
            if error is None:error=TimeoutError('CE shutdown still running; retain its handle and inspect before restarting')
    if bridge is not None and bridge.poll() is None:
        # This owned venv launcher has one child; stop only this test subtree.
        subprocess.run(['taskkill.exe','/PID',str(bridge.pid),'/T','/F'],capture_output=True)
        bridge.wait(timeout=10)
    if error is None:
        native_proof=load(ROOT/'usb-sky-menu/GMarket-replacement-v1-candidate/combined-bridge-native-validation.json')
        assert native_proof['passed'] and native_proof['session']['share']==session['share']
        assert native_proof['executableSHA256']==sha(ROOT/'usb-sky-menu/GMarket-replacement-v1-candidate/GMarket.exe')
        apk=ROOT/'phone-bridge/android/dist/AzeraBridgeLab.apk';assert report['android']['apkSHA256']==sha(apk)
        report.update(passed=True,native=native_proof,
            sourceSHA256={name:sha(LAB/name) for name in ('ce_relay.py','virtual-ble-bridge.py','test-android-ble.py','run-combined.py')},
            scope='Actual Android APK and BLE/GATT with authenticated encrypted virtual ESP32 radio, bounded USB-wire relay, original CE ROM and production application inbox; exact saved file read from the CE filesystem share')
    report['finished']=time.time()
    (run/'validation.json').write_text(json.dumps(report,indent=2)+'\n')
    (LAB/'combined-validation.json').write_text(json.dumps(report,indent=2)+'\n')
if error is not None:raise error
print(json.dumps({'passed':report['passed'],'logs':str(run),'ceFile':report['ceFile'],'physicalUSBTested':False,'physicalRadioTested':False},indent=2))
