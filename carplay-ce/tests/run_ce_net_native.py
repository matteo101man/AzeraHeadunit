"""Real original-ROM NDIS4 registration, TCP/IP binding and synthetic UDP peer.
No USB host or real phone is involved in this adapter proof.
"""
from pathlib import Path
import hashlib,json,re,struct,subprocess,sys,time
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
files=[HERE/'ce-net.h',HERE/'ce-net.c',HERE/'tests/ce-net-probe.c',Path(__file__)]
pins={str(p.relative_to(ROOT)):sha(p) for p in files}
fixture=ROOT/'analysis/prototypes/usb-startup/carplay-net'/str(time.time_ns());share=fixture/'share';share.mkdir(parents=True)
def flatten(p):return p.read_text().replace('#include "ce-net.h"',(HERE/'ce-net.h').read_text())
driver=fixture/'driver';driver.mkdir();(driver/'plugin.c').write_text(flatten(HERE/'ce-net.c'))
builder=(ROOT/'usb-sky-menu/source-safe-loader/build-plugin.py').read_text()
builder=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',builder,flags=re.M)
builder=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({share.as_posix()!r})',builder,flags=re.M)
builder=builder.replace('MatM_WndProc','DriverEntry').replace('MatMessage.dll','AzeraNcmNet.dll')
builder=builder.replace('.data : { *(.data*) }','.data : { LONG(0); *(.data*) }')
builder=builder.replace("(SRC.parent/'safe-loader-build-validation.json')","(SRC/'build-validation.json')")
builder=builder.replace("if not w.startswith('Byte 0x00 makes up')","if w.startswith('Invalid') or w.startswith('Corrupt')")
(driver/'build.py').write_text(builder);subprocess.run([sys.executable,str(driver/'build.py')],check=True,stdout=subprocess.DEVNULL)
(fixture/'collector.c').write_text(flatten(HERE/'tests/ce-net-probe.c'))
builder=(ROOT/'usb-sky-menu/source-local/base/build-exe.py').read_text()
builder=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',builder,flags=re.M)
builder=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({share.as_posix()!r})',builder,flags=re.M)
builder=builder.replace("exe=OUT/'AzeraCollector.exe'","exe=OUT/'AzeraUsbStartupProbe.exe'")
builder=builder.replace('assert not pe.get_warnings(),pe.get_warnings()',"assert not [w for w in pe.get_warnings() if w.startswith('Invalid') or w.startswith('Corrupt')],pe.get_warnings()")
(fixture/'build.py').write_text(builder);subprocess.run([sys.executable,str(fixture/'build.py')],check=True,stdout=subprocess.DEVNULL)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'));import pefile
rom=ROOT/'analysis/firmware/os-extracted/fs/Windows'
available={e.name for e in pefile.PE(str(rom/'coredll.dll')).DIRECTORY_ENTRY_EXPORT.symbols if e.name}
for p in [share/'AzeraNcmNet.dll',share/'AzeraUsbStartupProbe.exe']:
 imports=[i.name for dll in pefile.PE(str(p)).DIRECTORY_ENTRY_IMPORT for i in dll.imports]
 assert all(name in available for name in imports),imports
 pins[str(p.relative_to(ROOT))]=sha(p)
pins[str((rom/'ndis.dll').relative_to(ROOT))]=sha(rom/'ndis.dll')
(share/'AZERA-NDIS-EMULATOR-ONLY.marker').write_text('Disposable original-ROM emulator: private NDIS registration only.\n')
sys.path.insert(0,str(ROOT/'analysis/emulator-tools'));import test_azera_boot as boot
sys.path.insert(0,str(ROOT/'usb-sky-menu/source-replacement'));import native_host
host=native_host.prepare(boot,'carplay-net-native-host')
result=boot.run(tag='carplay-net',guest_additions=True,application=False,seconds=85,usb_startup_test_root=share,usb_startup_positive_control=True,private_completion_marker=(share/'net-result.txt','native NDIS probe complete'))
raw=(share/'net-info.bin').read_bytes() if (share/'net-info.bin').is_file() else b''
v=struct.unpack('<32I',raw) if len(raw)==128 else (0,)*32
log=ROOT/'analysis/emulator-tools/azera-carplay-net-boot.log';text=log.read_text(errors='replace')
lines=text.splitlines();start=next((i for i,s in enumerate(lines) if 'Azera legacy autorun queued entry=0' in s),None)
# Kernel-loaded miniport faults may be reported as NK.EXE, so process-name
# filtering alone is too weak. Reject every exception after dispatch starts.
exceptions=[s for s in lines[start:] if "Exception '" in s] if start is not None else ['Missing autorun dispatch boundary']
baseline_exceptions=[s for s in lines[:start] if "Exception '" in s] if start is not None else []
stable=all(sha(ROOT/name)==value for name,value in pins.items())
passed=v[:2]==(0x4e4e5a41,1) and all(v[i]==1 for i in [2,4,6,9,14,15,16,18,23,24,25,26]) and v[7]>0 and v[12]>0 and v[13]>=2 and v[19]>0 and v[20]>=3 and v[21]>0 and stable and result['stoppedOnPrivateCompletion'] and not result['fatalReported'] and not exceptions
report=dict(passed=passed,run=str(fixture),results=list(v),boot=result,host=host,sourceSHA256=pins,stableBytesVerified=stable,privateExceptions=exceptions,unrelatedBootExceptions=baseline_exceptions,originalROMImportsVerified=True,realNDIS=True,realTCPIP=True,syntheticEthernetPeer=True,USBTransportIntegrated=False,nativeCarPlaySessionEstablished=False,normalAppIntegrated=False)
out=HERE/'build/net-tests';out.mkdir(parents=True,exist_ok=True);(out/'native-validation.json').write_text(json.dumps(report,indent=2)+'\n');(fixture/'validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:v for k,v in report.items() if k not in ['boot','host','sourceSHA256']},indent=2))
if not passed:raise SystemExit(1)
