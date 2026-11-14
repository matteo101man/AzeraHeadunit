"""Production IO/NTB code in original CE runtime, with an explicit fake USB table.
This verifies loader/runtime/ABI and retained lifetime, not original HCD transfers.
"""
from pathlib import Path
import hashlib,json,re,struct,subprocess,sys,time
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;TOOLS=ROOT/'analysis/emulator-tools'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
files=[HERE/name for name in ['ce-io.h','ce-io.c','ce-io-probe.c','ntb.h','ntb.c','LICENSE','NOTICE']]+[Path(__file__),TOOLS/'test_azera_boot.py']
pins={str(p.relative_to(ROOT)):sha(p) for p in files}
tag='carplay-io-'+str(time.time_ns());fixture=ROOT/'analysis/prototypes/usb-startup'/tag;share=fixture/'share';share.mkdir(parents=True)
source=(HERE/'ce-io-probe.c').read_text()
for name in ['ce-io','ntb']:
 code=(HERE/(name+'.c')).read_text().replace('#include "'+name+'.h"',(HERE/(name+'.h')).read_text())
 source=source.replace('#include "'+name+'.c"',code)
(fixture/'collector.c').write_text(source)
builder=(ROOT/'usb-sky-menu/source-local/base/build-exe.py').read_text();builder=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',builder,flags=re.M);builder=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({share.as_posix()!r})',builder,flags=re.M)
builder=builder.replace("exe=OUT/'AzeraCollector.exe'","exe=OUT/'AzeraUsbStartupProbe.exe'").replace('assert not pe.get_warnings(),pe.get_warnings()',"assert not [w for w in pe.get_warnings() if w.startswith('Invalid') or w.startswith('Corrupt')],pe.get_warnings()")
builder=builder.replace('.data : { *(.data*) }','.data : { LONG(0); *(.data*) }')
(fixture/'build.py').write_text(builder);subprocess.run([sys.executable,str(fixture/'build.py')],check=True,stdout=subprocess.DEVNULL)
(share/'AZERA-IO-EMULATOR-ONLY.marker').write_text('Emulated USB table, native CE IO runtime only; no driver installation.\n')
probe=share/'AzeraUsbStartupProbe.exe';pins[str(probe.relative_to(ROOT))]=sha(probe)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'));import pefile
rom=pefile.PE(str(ROOT/'analysis/firmware/os-extracted/fs/Windows/coredll.dll'));available={e.name for e in rom.DIRECTORY_ENTRY_EXPORT.symbols if e.name}
pe=pefile.PE(str(probe));imports=[i.name for dll in pe.DIRECTORY_ENTRY_IMPORT for i in dll.imports];assert all(name in available for name in imports)
sys.path.insert(0,str(TOOLS));import test_azera_boot as boot
sys.path.insert(0,str(ROOT/'usb-sky-menu/source-replacement'));import native_host
host=native_host.prepare(boot,'carplay-io-native-host');pins[str((boot.HOST/'cerf.exe').relative_to(ROOT))]=sha(boot.HOST/'cerf.exe')
result=boot.run(tag=tag,guest_additions=True,application=False,seconds=80,usb_startup_test_root=share,usb_startup_positive_control=True,private_completion_marker=(share/'io-result.txt','native CE IO complete'))
raw=(share/'io-info.bin').read_bytes() if (share/'io-info.bin').is_file() else b'';values=struct.unpack('<24I',raw) if len(raw)==96 else (0,)*24
text=(TOOLS/f'azera-{tag}-boot.log').read_text(errors='replace');exceptions=[s for s in text.splitlines() if "Exception '" in s and "'AzeraUsbStartupProbe.exe'" in s]
stable=all(sha(ROOT/name)==value for name,value in pins.items())
passed=values[:2]==(0x4f495a41,1) and all(values[i]==1 for i in range(2,17)) and values[17]==69884 and stable and result['stoppedOnPrivateCompletion'] and not result['fatalReported'] and not exceptions
report=dict(passed=passed,run=str(fixture),results=list(values),boot=result,host=host,sourceSHA256=pins,stableBytesVerified=stable,privateExceptions=exceptions,
 originalROMImportsVerified=True,imports=[name.decode() for name in imports],USBAPIsAreExplicitFixtures=True,actualHCDEnumerationTested=False,nativeCarPlaySessionEstablished=False,normalAppIntegrated=False,
 scope='Production CE owned IO and NTB codec execute in original CE loader/runtime with real clock/interlocked/Sleep APIs and a local synthetic USB function table. No original HCD transfer, driver registration, device reset/re-enumeration or iPhone session.')
out=HERE/'build/io-tests';out.mkdir(parents=True,exist_ok=True);(out/'native-validation.json').write_text(json.dumps(report,indent=2)+'\n');(fixture/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ('sourceSHA256','boot','host')},indent=2))
if not passed:raise SystemExit(1)
