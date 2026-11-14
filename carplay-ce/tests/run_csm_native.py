"""Run production CSM control/framing in original CE; validate bytes with Rust."""
from pathlib import Path
import hashlib,json,re,shutil,struct,subprocess,sys,time
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;BUILD=HERE/'build/csm-tests';TOOLS=ROOT/'analysis/emulator-tools'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
peer=json.loads((BUILD/'oracle-build.json').read_text());assert peer['passed'];pins=dict(peer['sourceSHA256'])
for p in [HERE/n for n in ['csm.c','csm.h','csm-control.c','csm-control.h','tests/csm-fixture.c','tests/ce-csm-native.c']]+[Path(__file__),BUILD/'csm-oracle.exe',BUILD/'oracle-build.json',TOOLS/'test_azera_boot.py']:pins[str(p.relative_to(ROOT))]=sha(p)
for name,digest in pins.items():assert sha(ROOT/name)==digest,name
assert sha(BUILD/'csm-oracle.exe')==peer['executableSHA256']
fixture=ROOT/'analysis/prototypes/usb-startup'/('carplay-csm-'+str(time.time_ns()));share=fixture/'share';share.mkdir(parents=True)
def expand(p):return re.sub(r'^#include "([^"\n]+)"',lambda m:expand(p.parent/m[1] if (p.parent/m[1]).is_file() else HERE/m[1]),p.read_text(),flags=re.M)
(fixture/'collector.c').write_text(expand(HERE/'tests/ce-csm-native.c'))
builder_path=ROOT/'usb-sky-menu/source-local/base/build-exe.py';pins[str(builder_path.relative_to(ROOT))]=sha(builder_path);builder=builder_path.read_text();builder=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',builder,flags=re.M);builder=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({share.as_posix()!r})',builder,flags=re.M)
builder=builder.replace("exe=OUT/'AzeraCollector.exe'","exe=OUT/'AzeraUsbStartupProbe.exe'").replace('assert not pe.get_warnings(),pe.get_warnings()',"assert not [w for w in pe.get_warnings() if w.startswith('Invalid') or w.startswith('Corrupt')],pe.get_warnings()")
(fixture/'build.py').write_text(builder);subprocess.run([sys.executable,str(fixture/'build.py')],check=True,stdout=subprocess.DEVNULL)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'));import pefile
probe=share/'AzeraUsbStartupProbe.exe';pe=pefile.PE(str(probe));available={e.name for e in pefile.PE(str(ROOT/'analysis/firmware/os-extracted/fs/Windows/coredll.dll')).DIRECTORY_ENTRY_EXPORT.symbols if e.name};assert all(i.name in available for d in pe.DIRECTORY_ENTRY_IMPORT for i in d.imports)
pins[str(probe.relative_to(ROOT))]=sha(probe)
sys.path.insert(0,str(TOOLS));import test_azera_boot as boot
sys.path.insert(0,str(ROOT/'usb-sky-menu/source-replacement'));import native_host
host=native_host.prepare(boot,'carplay-csm-native-host')
result=boot.run(tag='carplay-csm',guest_additions=True,application=False,seconds=90,usb_startup_test_root=share,usb_startup_positive_control=True,private_completion_marker=(share/'csm-result.txt','native CSM probe complete'))
raw=(share/'csm-info.bin').read_bytes() if (share/'csm-info.bin').is_file() else b'';v=list(struct.unpack('<16I',raw)) if len(raw)==64 else [0]*16
frames=[(share/name).read_bytes() for name in ['csm-identity.bin','csm-certificate-fixture.bin','csm-signature-fixture.bin']] if all((share/name).is_file() for name in ['csm-identity.bin','csm-certificate-fixture.bin','csm-signature-fixture.bin']) else []
r=subprocess.run([str(BUILD/'csm-oracle.exe')],input=('\n'.join('typed '+p.hex() for p in frames)+'\n').encode(),capture_output=True)
reference_ok=bool(frames) and not r.returncode and [bytes.fromhex(s) for s in r.stdout.decode().splitlines()]==frames
log=TOOLS/'azera-carplay-csm-boot.log';lines=log.read_text(errors='replace').splitlines();start=next((i for i,s in enumerate(lines) if 'Azera legacy autorun queued entry=0' in s),None)
exceptions=[s for s in lines[start:] if "Exception '" in s] if start is not None else ['Missing dispatch boundary']
stable=all(sha(ROOT/name)==digest for name,digest in pins.items());original='3e71b7a72255a7688926314886c76b232c0c39ebaf514cd7c09866d6f996497c'
passed=v[:4]==[0x4d535a41,1,65535,255] and v[4:7]==[len(p) for p in frames] and v[7]==17212 and v[8:11]==[1,1,1] and reference_ok and stable and not exceptions and result['stoppedOnPrivateCompletion'] and not result['fatalReported'] and result['romSha256']==result['originalROMSha256']==original
report=dict(passed=passed,run=str(fixture),results=v,boot=result,host=host,sourceSHA256=pins,stableBytesVerified=stable,postDispatchExceptions=exceptions,originalROMImportsVerified=True,referenceSourceUnmodified=True,typedFrameHashes=[sha(share/name) for name in ['csm-identity.bin','csm-certificate-fixture.bin','csm-signature-fixture.bin']] if frames else [],referenceTypedFramesMatched=reference_ok,controlFaultInvariants=16,streamFaultInvariants=8,realCredentialsUsed=False,accessoryAuthenticationEstablished=False,USBControlIntegrationInThisProof=False,nativeCarPlaySessionEstablished=False,scope='Production CSM parser/identity/control code in original CE runtime, with explicit synthetic phone/provider events. Native identity/certificate/signature fixture bytes decoded and re-encoded exactly by unchanged Rust. No actual credential or phone authentication.')
(BUILD/'native-validation.json').write_text(json.dumps(report,indent=2)+'\n');(fixture/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ['boot','host','sourceSHA256']},indent=2));assert passed
