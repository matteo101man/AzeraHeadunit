"""Actual original-ROM CE clock execution versus independent timing vectors."""
from pathlib import Path
import hashlib,json,re,shutil,struct,subprocess,sys,time
from timing_vectors import create
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;TOOLS=ROOT/'analysis/emulator-tools';OUT=HERE/'build/timing-native-tests';OUT.mkdir(parents=True,exist_ok=True)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest();arm_path=HERE/'build/timing-tests/validation.json';arm=json.loads(arm_path.read_text());assert arm['passed'] and arm['compiledARM'] and arm['groups']==9;pins=dict(arm['sourceSHA256'])
for n,h in pins.items():assert sha(ROOT/n)==h,n
fixture=ROOT/'analysis/prototypes/usb-startup'/('timing-'+str(time.time_ns()));share=fixture/'share';share.mkdir(parents=True);vectors=create(share)
def pin(p):pins[str(p.relative_to(ROOT))]=sha(p)
def expand(p):pin(p);return re.sub(r'^#include "([^"\n]+)"',lambda m:expand(p.parent/m[1] if (p.parent/m[1]).is_file() else HERE/m[1]),p.read_text(encoding='utf-8'),flags=re.M)
(fixture/'collector.c').write_text(expand(HERE/'tests/ce-timing-native.c'),encoding='utf-8')
template=ROOT/'usb-sky-menu/source-local/base/build-exe.py';builder=template.read_text();builder=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',builder,flags=re.M);builder=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({share.as_posix()!r})',builder,flags=re.M)
builder=builder.replace("exe=OUT/'AzeraCollector.exe'","exe=OUT/'AzeraUsbStartupProbe.exe'").replace('.data : { *(.data*) }','.data : { LONG(0); *(.data*) }').replace("vs=max(vs,bss['sh_addr']+bss['sh_size']-sec['sh_addr'])","vs=max(vs,bss['sh_addr']+bss['sh_size']-sec['sh_addr']) if bss else vs")
(fixture/'build.py').write_text(builder);r=subprocess.run([sys.executable,str(fixture/'build.py')],capture_output=True);assert r.returncode==0,r.stderr.decode(errors='replace')[-6000:]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'));import pefile
probe=share/'AzeraUsbStartupProbe.exe';pe=pefile.PE(str(probe));available={e.name for e in pefile.PE(str(ROOT/'analysis/firmware/os-extracted/fs/Windows/coredll.dll')).DIRECTORY_ENTRY_EXPORT.symbols if e.name};assert all(d.dll.lower()==b'coredll.dll' and all(i.name in available for i in d.imports) for d in pe.DIRECTORY_ENTRY_IMPORT)
for p in [arm_path,Path(__file__),template,probe,share/'timing-commands.bin',share/'timing-expected.bin',share/'timing-vectors.json']:pin(p)
sys.path.insert(0,str(TOOLS));import test_azera_boot as boot
sys.path.insert(0,str(ROOT/'usb-sky-menu/source-replacement'));import native_host
host=native_host.prepare(boot,'timing-native-host')
for p in [Path(native_host.__file__),Path(boot.__file__),ROOT/'analysis/firmware/original-os.nb0',boot.HOST/'cerf.exe']:pin(p)
result=boot.run(tag='timing',guest_additions=True,application=False,seconds=180,usb_startup_test_root=share,usb_startup_positive_control=True,private_completion_marker=(share/'timing-result.txt','native timing clock complete'))
raw=(share/'timing-info.bin').read_bytes();values=list(struct.unpack('<32I',raw));matches=(share/'timing-actual.bin').read_bytes()==(share/'timing-expected.bin').read_bytes()
log=TOOLS/'azera-timing-boot.log';lines=log.read_text(errors='replace').splitlines();start=next((i for i,s in enumerate(lines) if 'Azera legacy autorun queued entry=0' in s),None);exceptions=[s for s in lines[start:] if "Exception '" in s] if start is not None else ['Missing dispatch'];stable=all(sha(ROOT/n)==h for n,h in pins.items())
passed=values[:11]==[0x4d545a41,1,1,vectors['commands'],1,1,1,144,1,1,1] and not any(values[11:]) and matches and stable and not exceptions and result['stoppedOnPrivateCompletion'] and not result['fatalReported'] and result['romSha256']==result['originalROMSha256']
report=dict(passed=bool(passed),run=str(fixture),results=values,vectors=vectors,sourceSHA256=pins,stableBytesVerified=stable,postDispatchExceptions=exceptions,boot=result,host=host,originalROMImportsVerified=True,probeBytes=probe.stat().st_size,actualSHA256=sha(share/'timing-actual.bin'),nativeClockExecuted=True,OSClockChanged=False,UDPTransportTested=False,RTSPIntegrated=False,nativeCarPlaySessionEstablished=False,physicalPhoneTested=False,scope='Original-ROM CE executes the integer CarPlay timing clock over 2083 explicit-time command records matched against an independent Fraction/integer oracle. Includes step, slew, delay filtering, expiry, NTP era and monotonic rollover, malformed input, in-place response and final erasure. File fixture only; UDP/session/event integration and physical phone acceptance remain pending.')
shutil.copyfile(log,fixture/'boot.log');(fixture/'validation.json').write_text(json.dumps(report,indent=2)+'\n');(OUT/'native-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ['sourceSHA256','boot','host']},indent=2));assert passed
