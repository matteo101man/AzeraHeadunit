"""Native CE file backend, real guest files, independent PC byte comparison."""
from pathlib import Path
import hashlib,json,re,struct,subprocess,sys,time
HERE=Path(__file__).resolve().parent;ROOT=HERE.parent;TOOLS=ROOT/'analysis/emulator-tools';OUT=HERE/'build';OUT.mkdir(parents=True,exist_ok=True)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
fixture=ROOT/'analysis/prototypes/usb-startup'/('pc-files-'+str(time.time_ns()));share=fixture/'share';share.mkdir(parents=True)
def expand(p):return re.sub(r'^#include "([^"\n]+)"',lambda m:expand(p.parent/m[1]),p.read_text(encoding='utf-8'),flags=re.M)
source=expand(HERE/'ce-files.c')+'\n'+(HERE/'native-files-probe.c').read_text(encoding='utf-8').replace('#include "ce-files.h"','')
(fixture/'collector.c').write_text(source,encoding='utf-8')
template=ROOT/'usb-sky-menu/source-local/base/build-exe.py';builder=template.read_text();builder=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',builder,flags=re.M);builder=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({share.as_posix()!r})',builder,flags=re.M)
builder=builder.replace("exe=OUT/'AzeraCollector.exe'","exe=OUT/'AzeraUsbStartupProbe.exe'").replace('.data : { *(.data*) }','.data : { LONG(0); *(.data*) }')
(fixture/'build.py').write_text(builder);subprocess.run([sys.executable,str(fixture/'build.py')],check=True,stdout=subprocess.DEVNULL)
seed=bytes((i*37+11)&255 for i in range(131333));(share/'pc-input.bin').write_bytes(seed)
for i in range(70):(share/f'entry-{i:03}.txt').write_text(str(i))
(share/'AZERA-PC-FILES-EMULATOR-ONLY.marker').write_text('Private file backend test only.\n')
paths=[HERE/'ce-files.c',HERE/'ce-files.h',HERE/'native-files-probe.c',Path(__file__),template,share/'AzeraUsbStartupProbe.exe',share/'pc-input.bin',ROOT/'analysis/firmware/original-os.nb0'];pins={str(p.relative_to(ROOT)):sha(p) for p in paths}
sys.path.insert(0,str(ROOT/'analysis/collector-tools'));import pefile
pe=pefile.PE(str(share/'AzeraUsbStartupProbe.exe'));available={s.name for s in pefile.PE(str(ROOT/'analysis/firmware/os-extracted/fs/Windows/coredll.dll')).DIRECTORY_ENTRY_EXPORT.symbols if s.name}
assert all(d.dll.lower()==b'coredll.dll' and all(i.name in available for i in d.imports) for d in pe.DIRECTORY_ENTRY_IMPORT)
sys.path.insert(0,str(TOOLS));import test_azera_boot as boot
sys.path.insert(0,str(ROOT/'usb-sky-menu/source-replacement'));import native_host
host=native_host.prepare(boot,'pc-files-native-host')
result=boot.run(tag='pc-files',guest_additions=True,application=False,seconds=100,usb_startup_test_root=share,usb_startup_positive_control=True,private_completion_marker=(share/'pc-files-result.txt','native PC files complete'))
raw=(share/'pc-files-info.bin').read_bytes() if (share/'pc-files-info.bin').exists() else b'';values=list(struct.unpack('<32I',raw)) if len(raw)==128 else []
lines=(TOOLS/'azera-pc-files-boot.log').read_text(errors='replace').splitlines();start=next((i for i,s in enumerate(lines) if 'Azera legacy autorun queued entry=0' in s),None);exceptions=[s for s in lines[start:] if "Exception '" in s] if start is not None else ['No dispatch boundary']
copied=share/'pc-資料.bin';stable=all(sha(ROOT/p)==digest for p,digest in pins.items());bytes_match=copied.exists() and copied.read_bytes()==seed
passed=values[:2]==[0x50465a41,1] and values[2:18]==[1]*16 and values[18]==131333 and not any(values[19:]) and bytes_match and stable and not exceptions and result['stoppedOnPrivateCompletion'] and not result['fatalReported']
report=dict(passed=passed,run=str(fixture),results=values,sourceSHA256=pins,stableBytesVerified=stable,postDispatchExceptions=exceptions,boot=result,host=host,originalROMImportsVerified=True,realCEFiles=True,independentPCBytesMatched=bytes_match,transferredBytes=131333,UnicodeDestinationTested=True,physicalUSBConnectionTested=False,PCTransportImplemented=False,desktopStreamingImplemented=False,scope='Native CE file backend: mounted root and directory pagination, chunked read/new-file upload, Unicode name, offset/EOF, refusal of existing destination and wrong job token, partial/short upload abort with temporary cleanup. Private shared guest filesystem fixture, no PC network/USB transport or drag/drop UI yet.')
(OUT/'native-files-validation.json').write_text(json.dumps(report,indent=2)+'\n');(fixture/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ['sourceSHA256','boot','host']},indent=2));assert passed
