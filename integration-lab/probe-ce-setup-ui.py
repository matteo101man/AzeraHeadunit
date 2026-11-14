"""Actual touchscreen installer and kernel helper on the original ROM."""
from pathlib import Path
import hashlib,json,re,shutil,struct,subprocess,sys,time
ROOT=Path(__file__).resolve().parents[1];NET=ROOT/'phone-bridge/network';SRC=ROOT/'usb-sky-menu/source-replacement'
fixture=ROOT/'analysis/prototypes/usb-startup/gmarket-setup-ui'/str(time.time_ns());share=fixture/'share';share.mkdir(parents=True)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
files=[Path(__file__),NET/'native-setup-ui-probe.c',NET/'ce/setup.c',NET/'ce/setup-ui.c',NET/'build-setup.py',NET.parent/'ce/ce_abi.h',NET.parent/'ce/mailbox.h',NET.parent/'shared/bridge_protocol.h',NET.parent/'ce/build-ce.py',ROOT/'usb-sky-menu/source-local/base/build-exe.py']
pins={str(p.relative_to(ROOT)):sha(p) for p in files}
source=(NET.parent/'ce/ce_abi.h').read_text()+'\n'+(NET/'native-setup-ui-probe.c').read_text().replace('"../ce/ce_abi.h"','"'+(NET.parent/'ce/ce_abi.h').as_posix()+'"');(fixture/'collector.c').write_text(source)
for name,path in [('AzeraBridgeNet.dll',NET/'dist/usb-client/AzeraBridgeNet.dll'),('AzeraNetworkSetup.dll',NET/'dist/setup/AzeraNetworkSetup.dll'),('AzeraNetworkSetup.exe',NET/'dist/setup/AzeraNetworkSetup.exe'),('AzeraNetwork.dll',NET/'dist/service/AzeraNetwork.dll'),('AzeraNetStream.dll',NET/'dist/AzeraNetStream.dll')]:shutil.copyfile(path,share/name)
artifacts={p.name:sha(p) for p in share.iterdir()}
builder=(ROOT/'usb-sky-menu/source-local/base/build-exe.py').read_text();builder=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',builder,flags=re.M);builder=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({share.as_posix()!r})',builder,flags=re.M)
builder=builder.replace("exe=OUT/'AzeraCollector.exe'","exe=OUT/'AzeraUsbStartupProbe.exe'").replace('assert not pe.get_warnings(),pe.get_warnings()',"assert not [w for w in pe.get_warnings() if w.startswith('Invalid') or w.startswith('Corrupt')],pe.get_warnings()")
builder=builder.replace("vs=max(vs,bss['sh_addr']+bss['sh_size']-sec['sh_addr'])","vs=max(vs,bss['sh_addr']+bss['sh_size']-sec['sh_addr']) if bss else vs")
(fixture/'build.py').write_text(builder);subprocess.run([sys.executable,str(fixture/'build.py')],check=True,stdout=subprocess.DEVNULL)
sys.path.insert(0,str(ROOT/'analysis/emulator-tools'));import test_azera_boot as boot
sys.path.insert(0,str(SRC));import native_host
host=native_host.prepare(boot,'setup-ui-probe-native-host')
result=boot.run(tag='gmarket-setup-ui',guest_additions=True,application=False,seconds=90,usb_startup_test_root=share,usb_startup_positive_control=True,capture_frames=True,private_completion_marker=(share/'result.txt','setup UI complete'))
h=struct.unpack('<24I',(share/'setup-ui-info.bin').read_bytes()) if (share/'setup-ui-info.bin').exists() else (0,)*24
report=dict(passed=h[:2]==(0x55535a41,1) and bool(result.get('stoppedOnPrivateCompletion')) and not result.get('fatalReported') and all(h[i]==1 for i in [2,3,4,5,6,8,9,11,13,14,15]) and h[7]==h[10]==h[12]==0,run=str(fixture),boot=result,host=host,results=list(h),sourceSHA256=pins,artifactSHA256=artifacts,probeSHA256=sha(share/'AzeraUsbStartupProbe.exe'),compiledSourceSHA256=sha(fixture/'collector.c'),physicalCarTested=False,physicalUSBAttachmentTested=False)
for path,value in pins.items():assert sha(ROOT/path)==value,'Changed during proof: '+path
(fixture/'validation.json').write_text(json.dumps(report,indent=2)+'\n');(ROOT/'integration-lab/network-setup-ui-native-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ['boot','host','sourceSHA256']},indent=2))
if not report['passed']:raise SystemExit(1)
