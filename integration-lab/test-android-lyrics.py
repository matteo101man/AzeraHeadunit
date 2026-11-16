"""Actual task Android AVD, offline native model, supplied PCM, mic denied."""
from pathlib import Path
import base64,hashlib,json,re,subprocess,time
ROOT=Path(__file__).resolve().parents[1];ADB=Path('D:/AzeraEmulators/sdk/platform-tools/adb.exe');SERIAL='emulator-5556';PACKAGE='local.azera.bridge'
OUT=Path('D:/AzeraEmulators/android-lyrics')/str(time.time_ns());OUT.mkdir(parents=True)
def adb(*args,**kw):return subprocess.run([str(ADB),'-s',SERIAL,*args],capture_output=True,check=True,timeout=kw.pop('timeout',30),**kw)
def txt(*args,**kw):return adb(*args,**kw).stdout.decode(errors='replace')
assert txt('shell','getprop','ro.kernel.qemu').strip()=='1','This runner is only for the task emulator'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
build=json.loads((ROOT/'phone-bridge/android/dist/build-validation.json').read_text());apk=Path(build['apk']);assert sha(apk)==build['apkSHA256']
for name,value in build['sourcesSHA256'].items():assert sha(ROOT/'phone-bridge/android'/name)==value,name
source=Path('D:/AzeraEmulators/lyrics-phone-deps/source-speech.pcm')
if not source.is_file():subprocess.run(['powershell.exe','-NoProfile','-ExecutionPolicy','Bypass','-File',str(ROOT/'integration-lab/Make-Lyrics-Fixture.ps1')],check=True,timeout=30)
pcm=source.read_bytes();assert 32000<=len(pcm)<=4*1024*1024 and not len(pcm)%2
print('Installing PCM-only recognition build in task AVD.',flush=True)
adb('shell','am','force-stop',PACKAGE);adb('install','-r','-t',str(apk),timeout=90)
before=txt('shell','dumpsys','package',PACKAGE);granted=bool(re.search(r'android.permission.RECORD_AUDIO: granted=true',before))
report=dict(passed=False,actualAndroidEmulator=True,physicalPhoneTested=False,apkSHA256=sha(apk),sourcePCM_SHA256=sha(source),sourcePCMBytes=len(pcm),syntheticSpeechFixture=True,realSingingAccuracyTested=False,source='Windows speech synthesis, file PCM; no microphone',producerSHA256=sha(Path(__file__)),sourceSHA256=build['sourcesSHA256'])
try:
 adb('shell','pm','revoke',PACKAGE,'android.permission.RECORD_AUDIO')
 denied=txt('shell','dumpsys','package',PACKAGE);assert not re.search(r'android.permission.RECORD_AUDIO: granted=true',denied);report['microphonePermissionDenied']=True
 adb('shell','run-as',PACKAGE,'mkdir','-p','files')
 adb('shell','run-as local.azera.bridge sh -c "base64 -d > files/lyrics-test.pcm"',input=base64.b64encode(pcm))
 assert sha(source) in txt('shell','run-as',PACKAGE,'sha256sum','files/lyrics-test.pcm')
 print('Running the real offline model with supplied digital PCM; microphone permission is denied.',flush=True)
 result=txt('shell','am','instrument','-w','-r',PACKAGE+'/.MusicTranscriptionInstrumentation',timeout=120);(OUT/'instrumentation.txt').write_text(result)
 match=re.search(r'^INSTRUMENTATION_RESULT: transcripts=(.*)$',result,re.M);assert match,result[-2500:]
 entries=json.loads(match.group(1));words=' '.join(x['text'] for x in entries).lower();tokens=set(re.findall('[a-z]+',words))
 expected={'music','playing','driving','road','sun','shining','sky','blue'};matched=sorted(tokens&expected)
 assert len(matched)>=5,('Insufficient recognized fixture words',words)
 assert 'INSTRUMENTATION_CODE: -1' in result and 'joined=true' in result and 'replayRejected=true' in result,result[-2000:]
 assert all(x['epoch']==71 and 4000<=x['positionMs']<=4000+len(pcm)//32+1000 for x in entries)
 report.update(passed=True,offlineNativeModelExecuted=True,transcripts=entries,expectedWordsMatched=matched,workerJoined=True,duplicatePCMRejected=True,networkUploadUsed=False)
except Exception as error:report['error']=type(error).__name__+': '+str(error)
finally:
 if granted:adb('shell','pm','grant',PACKAGE,'android.permission.RECORD_AUDIO')
 report['originalMicrophoneGrantRestored']=granted;report['run']=str(OUT)
 (OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');(ROOT/'integration-lab/android-lyrics-validation.json').write_text(json.dumps(report,indent=2)+'\n')
 print(json.dumps({k:v for k,v in report.items() if k not in ['sourceSHA256','transcripts']},indent=2),flush=True)
if not report['passed']:raise SystemExit(1)
