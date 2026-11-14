"""Exercise the CE adapter with the real registry; attempt optional original selector load.
Private guest-only key scoped to Apple PID12AF/release7FFE, no real USB IO.
"""
from pathlib import Path
import hashlib,json,re,struct,subprocess,sys,time
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;TOOLS=ROOT/'analysis/emulator-tools'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
files=[HERE/'ce-config.h',HERE/'ce-config.c',HERE/'ce-config-probe.c',Path(__file__),TOOLS/'test_azera_boot.py',ROOT/'analysis/firmware/os-extracted/fs/Windows/usbd.dll']
pins={str(p.relative_to(ROOT)):sha(p) for p in files}
tag='carplay-config-'+str(time.time_ns());fixture=ROOT/'analysis/prototypes/usb-startup'/tag;share=fixture/'share';share.mkdir(parents=True)
adapter=(HERE/'ce-config.c').read_text().replace('#include "ce-config.h"',(HERE/'ce-config.h').read_text())
source=(HERE/'ce-config-probe.c').read_text().replace('#include "ce-config.c"',adapter);(fixture/'collector.c').write_text(source)
builder=(ROOT/'usb-sky-menu/source-local/base/build-exe.py').read_text();builder=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',builder,flags=re.M);builder=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({share.as_posix()!r})',builder,flags=re.M)
builder=builder.replace("exe=OUT/'AzeraCollector.exe'","exe=OUT/'AzeraUsbStartupProbe.exe'").replace('assert not pe.get_warnings(),pe.get_warnings()',"assert not [w for w in pe.get_warnings() if w.startswith('Invalid') or w.startswith('Corrupt')],pe.get_warnings()")
builder=builder.replace('.data : { *(.data*) }','.data : { LONG(0); *(.data*) }')
(fixture/'build.py').write_text(builder);subprocess.run([sys.executable,str(fixture/'build.py')],check=True,stdout=subprocess.DEVNULL)
(share/'AZERA-CP-CONFIG-EMULATOR-ONLY.marker').write_bytes(struct.pack('<I',0x4c424143))
probe=share/'AzeraUsbStartupProbe.exe';pins[str(probe.relative_to(ROOT))]=sha(probe)
sys.path.insert(0,str(TOOLS));import test_azera_boot as boot
sys.path.insert(0,str(ROOT/'usb-sky-menu/source-replacement'));import native_host
host=native_host.prepare(boot,'carplay-config-native-host');pins[str((boot.HOST/'cerf.exe').relative_to(ROOT))]=sha(boot.HOST/'cerf.exe')
result=boot.run(tag=tag,guest_additions=True,application=False,seconds=80,usb_startup_test_root=share,usb_startup_positive_control=True,private_completion_marker=(share/'config-result.txt','PASS config probe'))
raw=(share/'config-info.bin').read_bytes() if (share/'config-info.bin').is_file() else b''
values=struct.unpack('<24I',raw) if len(raw)==96 else (0,)*24
text=(TOOLS/f'azera-{tag}-boot.log').read_text(errors='replace');exceptions=[s for s in text.splitlines() if "Exception '" in s and "'AzeraUsbStartupProbe.exe'" in s]
stable=all(sha(ROOT/name)==value for name,value in pins.items())
adapter_checks=[4,8,9,10,12,13,14,15,17,19]
selector_checks=[3,5,6,7,11,16]
selector_passed=bool(values[2]) and all(values[i]==1 for i in selector_checks)
passed=values[:2]==(0x43435a41,1) and all(values[i]==1 for i in adapter_checks) and values[20:22]==(4,0x4c424143) and (not values[2] or selector_passed) and stable and result['stoppedOnPrivateCompletion'] and not result['fatalReported'] and not exceptions
report=dict(passed=passed,run=str(fixture),results=list(values),boot=result,host=host,sourceSHA256=pins,stableBytesVerified=stable,privateExceptions=exceptions,
 adapterCheckFields=adapter_checks,originalSelectorNativeTested=bool(values[2]),originalSelectorNativePassed=selector_passed,originalDriverLoadError=values[22],
 scope='Real CE registry and durable preference recovery. Original selector loading is reported separately and may be unavailable; original selector has a distinct ARM fixture test. No USB driver registered, device reset, bulk transfer, NCM/IP, iAP2 session, authentication or video.',nativeCarPlaySessionEstablished=False,normalAppIntegrated=False,physicalReadiness=False)
out=HERE/'build/config-tests';out.mkdir(parents=True,exist_ok=True);(out/'native-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ('sourceSHA256','boot','host')},indent=2))
(fixture/'validation.json').write_text(json.dumps(report,indent=2)+'\n')
if not passed:raise SystemExit(1)
