"""Check codec addressing and observer APIs under the unchanged original CE ROM."""
from pathlib import Path
import hashlib,importlib.util,json,re,shutil,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
src=HERE/'native-probe';stage=HERE/'native-staging';src.mkdir(exist_ok=True);stage.mkdir(exist_ok=True)
shutil.copyfile(HERE/'native-probe.c',src/'collector.c')
shutil.copyfile(HERE/'scene/codec-anchors.h',src/'codec-anchors.h')
code=(ROOT/'usb-sky-menu/source-local/base/build-exe.py').read_text()
code=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',code,flags=re.M)
code=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({stage.as_posix()!r});OUT.mkdir(exist_ok=True)',code,flags=re.M)
code=code.replace("exe=OUT/'AzeraCollector.exe'","exe=OUT/'AzeraSkyMenu.exe'")
code=code.replace('assert not pe.get_warnings(),pe.get_warnings()',"assert all(w == 'Imported symbols contain entries typical of packed executables.' for w in pe.get_warnings()),pe.get_warnings()")
(src/'build.py').write_text(code)
subprocess.run([sys.executable,str(src/'build.py')],check=True,stdout=subprocess.DEVNULL)
sys.path.insert(0,str(ROOT/'analysis/emulator-tools'));import test_azera_boot
tag='internal-audio-abi';report=test_azera_boot.run(tag=tag,guest_additions=True,application=True,
 seconds=40,startup='homebrew',homebrew_folder=stage,stop_on_private_exception=True)
log=ROOT/f'analysis/emulator-tools/azera-{tag}-boot.log';text=log.read_text(errors='replace')
result={'passed':'AUDIO PROBE PASS:' in text and 'AUDIO PROBE FAIL:' not in text,
 'purpose':'Native CE module addressing/API compatibility only; no music or microphone opened',
 'probe_sha256':hashlib.sha256((stage/'AzeraSkyMenu.exe').read_bytes()).hexdigest(),
 'log':str(log),'boot':report,'physical_audio_tested':False,'playback_tested':False}
(HERE/'native-abi-validation.json').write_text(json.dumps(result,indent=2)+'\n')
print(json.dumps(result,indent=2));assert result['passed']
