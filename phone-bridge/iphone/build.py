"""Build unsigned iOS companion using existing private xtool/Apple SDK in WSL."""
from pathlib import Path
import hashlib,json,plistlib,shutil,subprocess,time,zipfile
HERE=Path(__file__).resolve().parent
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
names=['Package.swift','Info.plist','xtool.yml','project.yml','AzeraBridgeLab.swift','AzeraBridgeWire.swift','AzeraFileSender.swift','AzeraMicrophoneWire.swift','AzeraMicrophoneCapture.swift']
names.append('AzeraMirrorCapture.swift')
names.append('AzeraMusicTranscription.swift')
pins={name:sha(HERE/name) for name in names}
# Build outside the enormous source checkout: SwiftPM otherwise asks WSL git
# to scan the entire firmware/emulator workspace before compiling this app.
stage=Path('D:/AzeraEmulators/ios-companion-source');stage.mkdir(parents=True,exist_ok=True)
for name in names:shutil.copyfile(HERE/name,stage/name)
staged_linux=stage.as_posix().replace('D:/','/mnt/d/')
linux='/opt/vphone/azera-companion-source'
prepare="from pathlib import Path; import shutil; root=Path("+repr(linux)+"); root.mkdir(parents=True,exist_ok=True); names="+repr(names)+"; [shutil.copyfile(Path("+repr(staged_linux)+")/name,root/name) for name in names]"
subprocess.run(['wsl','-d','VPhoneLab','--exec','python3','-c',prepare],check=True)
report_path=HERE/'build-validation.json'
if report_path.is_file():
 history=HERE/'build-history';history.mkdir(exist_ok=True);shutil.copyfile(report_path,history/(str(time.time_ns())+'.json'))
cmd=['wsl','-d','VPhoneLab','--exec','bash','-c','cd '+linux+' && /opt/vphone/azera-ios-tools/1.24.0/xtool dev build --configuration release --ipa']
result=subprocess.run(cmd,capture_output=True,text=True,encoding='utf-8',errors='replace')
(HERE/'build-console.txt').write_text(result.stdout+result.stderr,encoding='utf-8')
if result.returncode:raise RuntimeError((result.stdout+result.stderr)[-5000:])
assert all(sha(HERE/name)==value for name,value in pins.items())
ipa=HERE/'xtool/AzeraBridgeLab.ipa'
subprocess.run(['wsl','-d','VPhoneLab','--exec','cp',linux+'/xtool/AzeraBridgeLab.ipa',staged_linux+'/AzeraBridgeLab.ipa'],check=True)
shutil.copyfile(stage/'AzeraBridgeLab.ipa',ipa)
with zipfile.ZipFile(ipa) as z:
 name=next(n for n in z.namelist() if n.startswith('Payload/') and n.endswith('.app/Info.plist'))
 info=plistlib.loads(z.read(name));assert info['NSMicrophoneUsageDescription'] and info['NSBluetoothAlwaysUsageDescription']
report=dict(built=True,compiledUIKitCoreBluetooth=True,compiledAVAudioEngine=True,compiledReplayKit=True,compiledVideoToolbox=True,appMirroringInVMTested=False,ipa=str(ipa),ipaSHA256=sha(ipa),ipaBytes=ipa.stat().st_size,
 bundleID=info['CFBundleIdentifier'],minimumOS=info['MinimumOSVersion'],sdk='iPhoneOS27.1.sdk',tool='xtool 1.24.0 / Swift 6.4.1',
 sourceSHA256=pins,producerSHA256=sha(Path(__file__)),signedForPhysicalPhone=False,installedInVM=False,launchedInVM=False,
 microphoneCaptureInVMTested=False,physicalMicrophoneTested=False,phoneToHeadunitAudioTransportImplemented=False)
report_path.write_bytes((json.dumps(report,indent=2)+'\n').encode());print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
