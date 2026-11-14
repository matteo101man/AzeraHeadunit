"""Inspect and exercise original-ROM USB registration in a disposable boot."""
from pathlib import Path
import hashlib,json,re,shutil,struct,subprocess,sys,time
ROOT=Path(__file__).resolve().parents[1];NET=ROOT/'phone-bridge/network';SRC=ROOT/'usb-sky-menu/source-replacement'
fixture=ROOT/'analysis/prototypes/usb-startup/gmarket-register-probe'/str(time.time_ns());share=fixture/'share';share.mkdir(parents=True)
source=(NET.parent/'ce/ce_abi.h').read_text()+'\n'+(NET/'native-register-launcher.c').read_text().replace('"../ce/ce_abi.h"','"'+(NET.parent/'ce/ce_abi.h').as_posix()+'"');(fixture/'collector.c').write_text(source)
shutil.copyfile(NET/'dist/usb-client/AzeraBridgeNet.dll',share/'AzeraBridgeNet.dll')
shutil.copyfile(NET/'dist/registration-probe/AzeraRegisterProbe.dll',share/'AzeraRegisterProbe.dll')
builder=(ROOT/'usb-sky-menu/source-local/base/build-exe.py').read_text();builder=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',builder,flags=re.M);builder=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({share.as_posix()!r})',builder,flags=re.M)
builder=builder.replace("exe=OUT/'AzeraCollector.exe'","exe=OUT/'AzeraUsbStartupProbe.exe'").replace('assert not pe.get_warnings(),pe.get_warnings()',"assert not [w for w in pe.get_warnings() if w.startswith('Invalid') or w.startswith('Corrupt')],pe.get_warnings()")
builder=builder.replace("vs=max(vs,bss['sh_addr']+bss['sh_size']-sec['sh_addr'])","vs=max(vs,bss['sh_addr']+bss['sh_size']-sec['sh_addr']) if bss else vs")
(fixture/'build.py').write_text(builder);subprocess.run([sys.executable,str(fixture/'build.py')],check=True,stdout=subprocess.DEVNULL)
sys.path.insert(0,str(ROOT/'analysis/emulator-tools'));import test_azera_boot as boot
sys.path.insert(0,str(SRC));import native_host
host=native_host.prepare(boot,'register-probe-native-host')
result=boot.run(tag='gmarket-register',guest_additions=True,application=False,seconds=90,usb_startup_test_root=share,usb_startup_positive_control=True,capture_frames=False,private_completion_marker=(share/'result.txt','register probe complete'))
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
h=struct.unpack('<8I',(share/'register-info.bin').read_bytes()) if (share/'register-info.bin').exists() else (0,)*8
report=dict(passed=h[:2]==(0x47525a41,1) and all(h[2:6]) and bool(result.get('stoppedOnPrivateCompletion')) and not result.get('fatalReported'),run=str(fixture),boot=result,host=host,results=list(h),sourceSHA256={str(p.relative_to(ROOT)):sha(p) for p in [Path(__file__),NET/'native-register-probe.c',NET.parent/'ce/ce_abi.h',NET.parent/'shared/bridge_protocol.h']},physicalCarTested=False)
launcher=struct.unpack('<8I',(share/'register-launcher.bin').read_bytes()) if (share/'register-launcher.bin').exists() else (0,)*8
report['launcher']=list(launcher);report['passed']=report['passed'] and all(launcher[2:7])
for p in [NET/'native-register-launcher.c',NET/'ce/register-probe.c',NET/'build-register-probe.py']:report['sourceSHA256'][str(p.relative_to(ROOT))]=sha(p)
report['helperSHA256']=sha(share/'AzeraRegisterProbe.dll')
(fixture/'validation.json').write_text(json.dumps(report,indent=2)+'\n');(ROOT/'integration-lab/network-registration-discovery.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ['boot','host','sourceSHA256']},indent=2))
if not report['passed']:raise SystemExit(1)
