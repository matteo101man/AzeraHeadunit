"""Probe real CE socket families/providers with original ROM; no network setup."""
from pathlib import Path
import hashlib,json,re,struct,subprocess,sys,time
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;TOOLS=ROOT/'analysis/emulator-tools'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
files=[HERE/'ce-net.h',HERE/'tests/ce-ipv6-capability.c',Path(__file__)]
pins={str(p.relative_to(ROOT)):sha(p) for p in files}
fixture=ROOT/'analysis/prototypes/usb-startup'/('carplay-ipv6-'+str(time.time_ns()));share=fixture/'share';share.mkdir(parents=True)
(fixture/'collector.c').write_text((HERE/'tests/ce-ipv6-capability.c').read_text().replace('#include "ce-net.h"',(HERE/'ce-net.h').read_text()))
builder=(ROOT/'usb-sky-menu/source-local/base/build-exe.py').read_text()
builder=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',builder,flags=re.M)
builder=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({share.as_posix()!r})',builder,flags=re.M)
builder=builder.replace("exe=OUT/'AzeraCollector.exe'","exe=OUT/'AzeraUsbStartupProbe.exe'").replace('.data : { *(.data*) }','.data : { LONG(0); *(.data*) }')
builder=builder.replace('assert not pe.get_warnings(),pe.get_warnings()',"assert not [w for w in pe.get_warnings() if w.startswith('Invalid') or w.startswith('Corrupt')],pe.get_warnings()")
(fixture/'build.py').write_text(builder);subprocess.run([sys.executable,str(fixture/'build.py')],check=True,stdout=subprocess.DEVNULL)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'));import pefile
rom=ROOT/'analysis/firmware/os-extracted/fs/Windows'
available={e.name for e in pefile.PE(str(rom/'coredll.dll')).DIRECTORY_ENTRY_EXPORT.symbols if e.name}
probe=share/'AzeraUsbStartupProbe.exe';assert all(i.name in available for d in pefile.PE(str(probe)).DIRECTORY_ENTRY_IMPORT for i in d.imports)
pins[str(probe.relative_to(ROOT))]=sha(probe)
for name in ['tcpstk.dll','ws2.dll','ws2k.dll','iphlpapi.dll']:pins[str((rom/name).relative_to(ROOT))]=sha(rom/name)
(share/'AZERA-IPV6-EMULATOR-ONLY.marker').write_text('Read-only socket capability and loopback test.\n')
sys.path.insert(0,str(TOOLS));import test_azera_boot as boot
sys.path.insert(0,str(ROOT/'usb-sky-menu/source-replacement'));import native_host
host=native_host.prepare(boot,'carplay-ipv6-native-host')
result=boot.run(tag='carplay-ipv6-capability',guest_additions=True,application=False,seconds=55,usb_startup_test_root=share,usb_startup_positive_control=True,private_completion_marker=(share/'ipv6-result.txt','native IPv6 capability complete'))
raw=(share/'ipv6-info.bin').read_bytes() if (share/'ipv6-info.bin').is_file() else b'';v=list(struct.unpack('<32I',raw)) if len(raw)==128 else [0]*32
log=TOOLS/'azera-carplay-ipv6-capability-boot.log';lines=log.read_text(errors='replace').splitlines();start=next((i for i,s in enumerate(lines) if 'Azera legacy autorun queued entry=0' in s),None)
exceptions=[s for s in lines[start:] if "Exception '" in s] if start is not None else ['Missing dispatch boundary']
stable=all(sha(ROOT/name)==digest for name,digest in pins.items())
passed=v[:2]==[0x36565a41,1] and v[2]==1 and v[3]==0 and v[4]==1 and v[25:28]==[1,1,1] and result['stoppedOnPrivateCompletion'] and not result['fatalReported'] and not exceptions and stable
report=dict(passed=passed,run=str(fixture),results=v,boot=result,host=host,sourceSHA256=pins,stableBytesVerified=stable,postDispatchExceptions=exceptions,ipv4UDPSocket=v[4]==1,ipv6UDPSocket=v[6]==1,ipv6TCPSocket=v[8]==1,ipv6LoopbackVerified=v[17]==1,phoneTested=False,registryModified=False)
out=HERE/'build/ipv6-capability';out.mkdir(parents=True,exist_ok=True);(out/'validation.json').write_text(json.dumps(report,indent=2)+'\n');(fixture/'validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:v for k,v in report.items() if k not in ['boot','host','sourceSHA256']},indent=2));assert passed
