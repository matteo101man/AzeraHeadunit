"""Observe original display-driver boot without any guest-additions DDI replacement."""
from pathlib import Path
import hashlib,json,os,shutil,struct,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1];OUT=HERE.parent/'GMarket-replacement-v1-candidate'
digest=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
sys.path.insert(0,str(ROOT/'analysis/emulator-tools'));import test_azera_boot as boot
import native_host
evidence=native_host.prepare(boot,'original-display-boot')
normal=boot.HOST/'cerf.exe';normal_hash=digest(normal)
boot.HOST=ROOT/'analysis/emulator-tools/brightness-host';boot.DEVICE=boot.HOST/'devices/azera-test'
shutil.copyfile(normal.parent/'db.json',boot.HOST/'db.json')
os.environ.pop('CERF_BRIGHTNESS_SUPPRESS_REPLY',None)
result=boot.run(tag='brightness-original-driver-boot',guest_additions=False,application=False,seconds=55,capture_frames=True)
log=ROOT/'analysis/emulator-tools/azera-brightness-original-driver-boot-boot.log';text=log.read_text(errors='replace')
preserved='ddi.dll stub injected' not in text and not result['guestAdditions']
desktop_started='Run \\Windows\\explorer.exe' in text
frames={}
if result.get('capturedFrames'):
 for frame in Path(result['capturedFrames']).glob('*.png'):
  raw=frame.read_bytes()
  if len(raw)>=24 and raw[:8]==b'\x89PNG\r\n\x1a\n':frames[frame.name]=list(struct.unpack('>II',raw[16:24]))
panel_frame=any(size==[800,480] for size in frames.values())
stable=preserved and desktop_started and not result['fatalReported'] and digest(normal)==normal_hash
report={'bootStable':stable,'originalDisplayDriverPreserved':preserved,'brightnessApiVerified':False,
 'scope':'Original display-driver initialization and boot observation, no injected display stub, no brightness API probe or standalone UI acceptance',
 'normalHostUnchanged':digest(normal)==normal_hash,'producerSHA256':digest(Path(__file__)),
 'desktopStartupObserved':desktop_started,'freshScreenshotArtifactObserved':result['freshScreenshot'],
 'freshDisplayFrameObserved':panel_frame,'capturedFrameDimensions':frames,'visualCorrectnessVerified':False,
 'emulatorSHA256':digest(boot.HOST/'cerf.exe'),'bootLogSHA256':digest(log),'nativeHost':evidence,'boot':result}
OUT.mkdir(exist_ok=True);(OUT/'original-display-boot-validation.json').write_text(json.dumps(report,indent=2)+'\n')
shutil.copyfile(log,OUT/'original-display-boot.log')
print(json.dumps({k:report[k] for k in ('bootStable','originalDisplayDriverPreserved','brightnessApiVerified')},indent=2))
if not stable:raise SystemExit(1)
