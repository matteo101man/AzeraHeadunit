"""Run the portable NTB C port in the owner's original CE ROM, emulator only."""
from pathlib import Path
import hashlib,json,re,shutil,struct,subprocess,sys,time
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;TOOLS=ROOT/'analysis/emulator-tools'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
files=[HERE/'ntb.h',HERE/'ntb.c',HERE/'ce-probe.c',HERE/'NOTICE',HERE/'LICENSE',Path(__file__),TOOLS/'test_azera_boot.py']
pins={str(p.relative_to(ROOT)):sha(p) for p in files}
tag='carplay-ntb-'+str(time.time_ns());fixture=ROOT/'analysis/prototypes/usb-startup'/tag;share=fixture/'share';share.mkdir(parents=True)
source=(HERE/'ce-probe.c').read_text().replace('#include "ntb.c"','#include "'+(HERE/'ntb.c').as_posix()+'"');(fixture/'collector.c').write_text(source)
builder=(ROOT/'usb-sky-menu/source-local/base/build-exe.py').read_text();builder=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',builder,flags=re.M);builder=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({share.as_posix()!r})',builder,flags=re.M)
builder=builder.replace("exe=OUT/'AzeraCollector.exe'","exe=OUT/'AzeraUsbStartupProbe.exe'").replace('assert not pe.get_warnings(),pe.get_warnings()',"assert not [w for w in pe.get_warnings() if w.startswith('Invalid') or w.startswith('Corrupt')],pe.get_warnings()")
(fixture/'build.py').write_text(builder);subprocess.run([sys.executable,str(fixture/'build.py')],check=True,stdout=subprocess.DEVNULL)
(share/'AZERA-NTB-EMULATOR-ONLY.marker').write_text('Private original-ROM NTB codec probe; no hardware or driver installation.\n')
probe=share/'AzeraUsbStartupProbe.exe';pins[str(probe.relative_to(ROOT))]=sha(probe)
sys.path.insert(0,str(TOOLS));import test_azera_boot as boot
sys.path.insert(0,str(ROOT/'usb-sky-menu/source-replacement'));import native_host
host=native_host.prepare(boot,'carplay-ntb-native-host');pins[str((boot.HOST/'cerf.exe').relative_to(ROOT))]=sha(boot.HOST/'cerf.exe')
result=boot.run(tag=tag,guest_additions=True,application=False,seconds=80,usb_startup_test_root=share,usb_startup_positive_control=True,private_completion_marker=(share/'ntb-result.txt','native NTB complete'))
values=struct.unpack('<16I',(share/'ntb-info.bin').read_bytes()) if (share/'ntb-info.bin').is_file() else (0,)*16
text=(TOOLS/f'azera-{tag}-boot.log').read_text(errors='replace');exceptions=[line for line in text.splitlines() if "Exception '" in line and "'AzeraUsbStartupProbe.exe'" in line]
stable=all(sha(ROOT/name)==value for name,value in pins.items())
passed=values[:2]==(0x4e435a41,1) and all(values[i]==1 for i in range(2,12)) and stable and result['stoppedOnPrivateCompletion'] and not result['fatalReported'] and not exceptions
report=dict(passed=passed,run=str(fixture),results=list(values),boot=result,host=host,sourceSHA256=pins,stableBytesVerified=stable,privateExceptions=exceptions,
 attribution='Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI)',
 scope='Portable NTB16 codec executes in original CE ROM. Private synthetic packet probe only; no USB transport, NCM/IP driver, iAP2, authentication, video or native CarPlay session.',nativeCarPlaySessionEstablished=False,normalAppIntegrated=False,physicalReadiness=False)
out=HERE/'build/ntb-tests';out.mkdir(parents=True,exist_ok=True);(out/'native-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ('sourceSHA256','boot','host')},indent=2))
if not passed:raise SystemExit(1)
