"""Task AVD actual AudioRecord capture, synthetic gRPC tone, no host mic.
Run with D:/AzeraEmulators/ble-venv/Scripts/python.exe. No Android VM restart.
"""
from pathlib import Path
import argparse,base64,hashlib,json,math,queue,re,struct,subprocess,sys,threading,time
import grpc,grpc_tools
from grpc_tools import protoc
from google.protobuf import empty_pb2
ROOT=Path(__file__).resolve().parents[2];HERE=Path(__file__).resolve().parent;SDK=Path('D:/AzeraEmulators/sdk');ADB=SDK/'platform-tools/adb.exe'
OUT=HERE/'build/android-microphone'/str(time.time_ns());OUT.mkdir(parents=True)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
parser=argparse.ArgumentParser();parser.add_argument('--full-image',action='store_true');args=parser.parse_args()
SERIAL='emulator-5558' if args.full_image else 'emulator-5556'
AVD='AzeraPhoneAudio' if args.full_image else 'AzeraPhone'
def adb(*args,timeout=30):
 r=subprocess.run([str(ADB),'-s',SERIAL,*args],capture_output=True,text=True,encoding='utf-8',errors='replace',timeout=timeout)
 if r.returncode:raise RuntimeError(r.stdout+r.stderr)
 return r.stdout
assert AVD in adb('emu','avd','name')
assert 'OK' in adb('emu','avd','hostmicoff')
port=adb('emu','avd','grpc').strip().splitlines()[0].strip()
assert port.isdigit(),'Enable the task AVD localhost gRPC endpoint using its console first'
session=json.loads(Path('D:/AzeraEmulators/'+('android-audio-session.json' if args.full_image else 'android-session.json')).read_text(encoding='utf-8-sig'))
emulator=Path(session.get('executable',str(SDK/'emulator/emulator.exe')))
proto=emulator.parent/'lib/emulator_controller.proto'
includes=Path(grpc_tools.__file__).parent/'_proto'
assert protoc.main(['grpc_tools.protoc','-I'+str(proto.parent),'-I'+str(includes),'--python_out='+str(OUT),'--grpc_python_out='+str(OUT),str(proto)])==0
sys.path.insert(0,str(OUT))
import emulator_controller_pb2 as pb
import emulator_controller_pb2_grpc as rpc
channel=grpc.insecure_channel('127.0.0.1:'+port);stub=rpc.EmulatorControllerStub(channel)
discovery=Path(adb('emu','avd','discoverypath').strip().splitlines()[0].strip())
private=dict(tuple(part.strip() for part in line.split('=',1)) for line in discovery.read_text().splitlines() if '=' in line)
assert private['avd.id']==AVD and private['port.serial']==SERIAL.split('-')[1] and private['grpc.port']==port
auth=(('authorization','Bearer '+private['grpc.token']),)
stub.setMicrophoneState(pb.MicrophoneState(realAudioEnabled=False),timeout=5,metadata=auth)
assert not stub.getMicrophoneState(empty_pb2.Empty(),timeout=5,metadata=auth).realAudioEnabled
apk=ROOT/'phone-bridge/android/dist/AzeraBridgeLab.apk';build=json.loads((apk.parent/'build-validation.json').read_text())
pins={str(ROOT/'phone-bridge/android'/name):value for name,value in build['sourcesSHA256'].items()}
pins[str(apk)]=build['apkSHA256'];pins[str(Path(__file__))]=sha(Path(__file__));pins[str(emulator)]=sha(emulator);pins[str(proto)]=sha(proto)
assert all(sha(Path(p))==h for p,h in pins.items())
assert 'Success' in adb('install','-r',str(apk))
adb('shell','pm','grant','local.azera.bridge','android.permission.RECORD_AUDIO')
stop=threading.Event()
def packets():
 index=0
 while not stop.is_set():
  samples=[round(6000*math.sin(2*math.pi*500*(index+i)/16000)) for i in range(320)];index+=320
  yield pb.AudioPacket(format=pb.AudioFormat(samplingRate=16000,channels=pb.AudioFormat.Mono,format=pb.AudioFormat.AUD_FMT_S16,mode=pb.AudioFormat.MODE_UNSPECIFIED),timestamp=int(time.time()*1000000),audio=struct.pack('<320h',*samples))
  stop.wait(.02)
process=subprocess.Popen([str(ADB),'-s',SERIAL,'shell','am','instrument','-w','-r','local.azera.bridge/.MicrophoneInstrumentation'],stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,encoding='utf-8',errors='replace',bufsize=1)
lines=[];progress=queue.Queue()
def read_progress():
 for line in process.stdout:lines.append(line);progress.put(line)
reader=threading.Thread(target=read_progress,daemon=True);reader.start()
ready=False;deadline=time.monotonic()+15
while time.monotonic()<deadline and process.poll() is None:
 try:
  if 'microphoneRecording=ready' in progress.get(timeout=.1):ready=True;break
 except queue.Empty:pass
assert ready,'Android microphone did not initialize: '+''.join(lines)[-2000:]
tone=stub.injectAudio.future(packets(),timeout=20,metadata=auth)
injection_error=None
try:
 process.wait(timeout=18);reader.join(timeout=2);text=''.join(lines)
finally:
 stop.set()
 try:tone.result(timeout=3)
 except grpc.FutureTimeoutError:tone.cancel()
 except grpc.RpcError as exc:injection_error=str(exc)
(OUT/'instrumentation.txt').write_text(text)
assert 'INSTRUMENTATION_CODE: -1' in text and 'INSTRUMENTATION_RESULT: error=' not in text,text[-2000:]
fields=dict(re.findall(r'INSTRUMENTATION_RESULT: (\w+)=(.*)',text))
raw=base64.b64decode(fields['syntheticFrame']);assert len(raw)==672 and raw[:4]==b'AZM1'
header=struct.unpack('<7I',raw[4:32]);pcm=struct.unpack('<320h',raw[32:]);assert header[0]==2 and header[1]==7 and header[4:]==(320,16000,640) and max(map(abs,pcm))>0
crossings=[i-1+(-pcm[i-1])/(pcm[i]-pcm[i-1]) for i in range(1,320) if pcm[i-1]<0<=pcm[i]]
frequency=16000*(len(crossings)-1)/(crossings[-1]-crossings[0]) if len(crossings)>1 else 0
injected_matches=abs(frequency-500)<15
(OUT/'synthetic-frame.bin').write_bytes(raw)
assert fields['joined']=='true' and int(fields['packets'])>=12 and fields['duplicateCreditRejected']=='true'
adb('shell','pm','revoke','local.azera.bridge','android.permission.RECORD_AUDIO')
try:denied=adb('shell','am','instrument','-w','-r','-e','denied','yes','local.azera.bridge/.MicrophoneInstrumentation',timeout=12)
finally:adb('shell','pm','grant','local.azera.bridge','android.permission.RECORD_AUDIO')
(OUT/'permission-denied.txt').write_text(denied)
assert 'INSTRUMENTATION_CODE: -1' in denied and 'INSTRUMENTATION_RESULT: error=' not in denied,denied[-2000:]
assert 'INSTRUMENTATION_RESULT: packets=0' in denied and 'Microphone unavailable:' in denied
assert not stub.getMicrophoneState(empty_pb2.Empty(),timeout=5,metadata=auth).realAudioEnabled
assert all(sha(Path(p))==h for p,h in pins.items())
report=dict(passed=injected_matches,actualAndroidAudioRecord=True,captureFramesValidated=True,syntheticInputOnly=True,hostMicrophoneEnabled=False,permissionDenialTested=True,joinedAfterStop=True,
 capturedToneHz=round(frequency,3),injectedToneHz=500,injectedToneVerified=injected_matches,avd=AVD,
 packets=int(fields['packets']),peak=int(fields['peak']),wireHeader=list(header),syntheticFrame=str(OUT/'synthetic-frame.bin'),syntheticFrameSHA256=sha(OUT/'synthetic-frame.bin'),
 pinnedSHA256=pins,run=str(OUT),phoneToHeadunitTransportImplemented=False,physicalPhoneTested=False,
 emulator=str(emulator),
 scope='Real task-AVD AudioRecord, monotonic capture timestamps, bounded credit frame generation, denied permission and injected-tone fidelity check. ATD may return its own HAL test tone; that is not proof of external injected audio. No phone-to-CE transport or CE GUI phone source is claimed.')
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');(HERE/'android-microphone-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='pinnedSHA256'},indent=2))
if not report['passed']:raise SystemExit(1)
