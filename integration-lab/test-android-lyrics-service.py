"""Actual Android paired service, independent PSK/AEAD client and real model."""
from pathlib import Path
import hashlib,json,re,select,socket,struct,subprocess,sys,time
ROOT=Path(__file__).resolve().parents[1];sys.path.insert(0,str(ROOT/'pc-access'));from channel import Channel
NATIVE='--native' in sys.argv
if NATIVE:
 sys.path.insert(0,str(ROOT/'phone-bridge/tests'));from music_native import NativeMusic
 native=NativeMusic()
ADB=Path('D:/AzeraEmulators/sdk/platform-tools/adb.exe');SERIAL='emulator-5556';PACKAGE='local.azera.bridge';OUT=Path('D:/AzeraEmulators/android-lyrics-service')/str(time.time_ns());OUT.mkdir(parents=True)
def adb(*args,**kw):return subprocess.run([str(ADB),'-s',SERIAL,*args],capture_output=True,check=True,timeout=kw.pop('timeout',30),**kw)
def text(*args,**kw):return adb(*args,**kw).stdout.decode(errors='replace')
assert text('shell','getprop','ro.kernel.qemu').strip()=='1'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
build=json.loads((ROOT/'phone-bridge/android/dist/build-validation.json').read_text());apk=Path(build['apk']);assert sha(apk)==build['apkSHA256']
pcm=Path('D:/AzeraEmulators/lyrics-phone-deps/source-speech.pcm').read_bytes();assert not len(pcm)%2
report=dict(passed=False,actualAndroidEmulator=True,physicalPhoneTested=False,apkSHA256=sha(apk),producerSHA256=sha(Path(__file__)),sourceSHA256=build['sourcesSHA256'],sourcePCM_SHA256=hashlib.sha256(pcm).hexdigest(),syntheticSpeechFixture=True,realSingingAccuracyTested=False,transcripts=[])
runner=None;port=None;sock=None;channel=None;granted=False;last_response=0
def message(kind,epoch,sequence,position,payload=b'',flags=1):return struct.pack('<9I',0x314c5a41,kind,epoch,sequence,position,len(payload)//2 if kind==2 else 0,16000,flags,len(payload))+payload
def receive():
 global last_response
 body=channel.receive()
 if NATIVE:assert native.reply(body),'Production ARM result owner rejected phone response'
 if not body:report['heartbeats']=report.get('heartbeats',0)+1;return None
 assert len(body)>=36;magic,kind,epoch,sequence,position,frames,rate,flags,n=struct.unpack_from('<9I',body);assert magic==0x314c5a41 and epoch==71 and sequence==last_response+1 and n==len(body)-36 and kind in (4,5) and rate==frames==0 and 4000<=position<=4000+len(pcm)//32+1000
 last_response=sequence
 result=dict(kind=kind,epoch=epoch,sequence=sequence,positionMs=position,flags=flags,text=body[36:].decode('utf-8'))
 if kind==5:report['transcripts'].append(result)
 return result
try:
 print('Installing paired lyrics service in task AVD.',flush=True)
 adb('shell','am','force-stop',PACKAGE);adb('install','-r','-t',str(apk),timeout=90)
 granted=bool(re.search(r'android.permission.RECORD_AUDIO: granted=true',text('shell','dumpsys','package',PACKAGE)))
 adb('shell','pm','revoke',PACKAGE,'android.permission.RECORD_AUDIO');report['microphonePermissionDenied']=True
 log=(OUT/'instrumentation.txt').open('wb');runner=subprocess.Popen([str(ADB),'-s',SERIAL,'shell','am','instrument','-w','-r',PACKAGE+'/.MusicServerInstrumentation'],stdout=log,stderr=subprocess.STDOUT)
 for _ in range(50):
  key_result=subprocess.run([str(ADB),'-s',SERIAL,'exec-out','run-as',PACKAGE,'cat','files/lyrics-pair.key'],capture_output=True,timeout=5)
  if key_result.returncode==0 and len(key_result.stdout)==32:key=key_result.stdout;break
  time.sleep(.2)
 else:raise RuntimeError('Private service key was not initialized')
 port=int(text('forward','tcp:0','tcp:32415').strip());assert 1024<port<65536
 for _ in range(40):
  try:
   probe=socket.create_connection(('127.0.0.1',port),timeout=2)
   try:Channel(probe,bytes([key[0]^1])+key[1:],pc=False)
   except ValueError:report['incorrectKeyRejected']=True
   finally:probe.close()
   if report.get('incorrectKeyRejected'):break
  except (OSError,ConnectionError):time.sleep(.2)
 else:raise RuntimeError('Paired service did not become available')
 sock=socket.create_connection(('127.0.0.1',port),timeout=5);channel=Channel(sock,key,pc=False);report['mutualAuthentication']=True
 channel.send(native.begin() if NATIVE else message(1,71,0,4000));deadline=time.monotonic()+30
 while time.monotonic()<deadline:
  result=receive()
  if result and result['kind']==4 and result['flags']==1:break
  if result and result['kind']==4 and result['flags']==2:raise RuntimeError(result['text'])
 else:raise RuntimeError('Offline model did not grant digital-PCM readiness')
 print('Authenticated model ready; streaming supplied PCM while the microphone is denied.',flush=True)
 sequence=1
 for offset in range(0,len(pcm),3200):
  chunk=pcm[offset:offset+3200];position=4000+(offset//2)*1000//16000;channel.send(native.pcm(position,chunk) if NATIVE else message(2,71,sequence,position,chunk));sequence+=1
  until=time.monotonic()+len(chunk)/32000
  while time.monotonic()<until:
   if select.select([sock],[],[],min(.03,max(0,until-time.monotonic())))[0]:receive()
 channel.send(native.end() if NATIVE else message(3,71,sequence,4000+len(pcm)//32));deadline=time.monotonic()+20
 while time.monotonic()<deadline:
  result=receive()
  if result and result['kind']==4 and result['flags']==3:break
 words=set(re.findall('[a-z]+',' '.join(x['text'] for x in report['transcripts']).lower()));expected={'music','playing','driving','road','sun','shining','sky','blue'};matches=sorted(words&expected);assert len(matches)>=5,matches
 report.update(passed=True,expectedWordsMatched=matches,offlineNativeModelExecuted=True,encryptedPCMAndTextVerified=True,networkUploadUsed=False,productionARMMusicProtocolExecuted=NATIVE)
 if NATIVE:report['nativeSourceSHA256']={str(p.relative_to(ROOT)):sha(p) for p in [ROOT/'phone-bridge/ce/music-wire.c',ROOT/'phone-bridge/ce/music-wire.h',ROOT/'phone-bridge/tests/music-arm.c',ROOT/'phone-bridge/tests/music_native.py']}
except Exception as error:report['error']=type(error).__name__+': '+str(error)
finally:
 if channel:channel.close()
 elif sock:sock.close()
 if runner:
  try:adb('shell','run-as',PACKAGE,'touch','cache/lyrics-server.stop');runner.wait(timeout=15)
  except Exception as error:report['cleanupError']=str(error)
 if port:adb('forward','--remove','tcp:'+str(port))
 if granted:adb('shell','pm','grant',PACKAGE,'android.permission.RECORD_AUDIO')
 report['originalMicrophoneGrantRestored']=granted;report['run']=str(OUT)
 (OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');(ROOT/('integration-lab/android-lyrics-native-validation.json' if NATIVE else 'integration-lab/android-lyrics-service-validation.json')).write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ['sourceSHA256','transcripts']},indent=2),flush=True)
if not report['passed']:raise SystemExit(1)
