"""Actual CE screen receiver decrypts real H.264; host decoder verifies pixels."""
from pathlib import Path
import hashlib,json,re,shutil,struct,subprocess,sys,time
from screen_native_vectors import create,verify_decoded
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;TOOLS=ROOT/'analysis/emulator-tools';OUT=HERE/'build/screen-native-tests';OUT.mkdir(parents=True,exist_ok=True)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest();arm_path=HERE/'build/screen-stream-tests/validation.json';arm=json.loads(arm_path.read_text());assert arm['passed'] and arm['compiledARM'] and arm['groups']==11;pins=dict(arm['sourceSHA256'])
for n,h in pins.items():assert sha(ROOT/n)==h,n
fixture=ROOT/'analysis/prototypes/usb-startup'/('screen-stream-'+str(time.time_ns()));share=fixture/'share';share.mkdir(parents=True)
vectors=create(share)
def pin(p):pins[str(p.relative_to(ROOT))]=sha(p)
def expand(p):pin(p);return re.sub(r'^#include "([^"\n]+)"',lambda m:expand(p.parent/m[1] if (p.parent/m[1]).is_file() else HERE/m[1]),p.read_text(encoding='utf-8'),flags=re.M)
(fixture/'collector.c').write_text(expand(HERE/'tests/ce-screen-native.c'),encoding='utf-8')
template=ROOT/'usb-sky-menu/source-local/base/build-exe.py';builder=template.read_text();builder=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',builder,flags=re.M);builder=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({share.as_posix()!r})',builder,flags=re.M)
archive=HERE/'build/crypto/libazera-crypto.a';builder=builder.replace("exe=OUT/'AzeraCollector.exe'","exe=OUT/'AzeraUsbStartupProbe.exe'").replace('.data : { *(.data*) }','.data : { LONG(0); *(.data*) }').replace("'imports.o','-target'","'imports.o',"+repr(str(archive))+",'-target'")
(fixture/'build.py').write_text(builder);subprocess.run([sys.executable,str(fixture/'build.py')],check=True,stdout=subprocess.DEVNULL)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'));import pefile
probe=share/'AzeraUsbStartupProbe.exe';pe=pefile.PE(str(probe));available={e.name for e in pefile.PE(str(ROOT/'analysis/firmware/os-extracted/fs/Windows/coredll.dll')).DIRECTORY_ENTRY_EXPORT.symbols if e.name};assert all(d.dll.lower()==b'coredll.dll' and all(i.name in available for i in d.imports) for d in pe.DIRECTORY_ENTRY_IMPORT)
for p in [arm_path,HERE/'tests/screen_native_vectors.py',Path(__file__),template,probe,share/'screen-wire.bin',share/'screen-vectors.json',share/'source.h264',share/'key.expected',share/'config.expected',*share.glob('frame-*.expected')]:pin(p)
sys.path.insert(0,str(TOOLS));import test_azera_boot as boot
sys.path.insert(0,str(ROOT/'usb-sky-menu/source-replacement'));import native_host
host=native_host.prepare(boot,'screen-stream-native-host')
for p in [Path(native_host.__file__),Path(boot.__file__),ROOT/'analysis/firmware/original-os.nb0',boot.HOST/'cerf.exe']:pin(p)
result=boot.run(tag='screen-stream',guest_additions=True,application=False,seconds=180,usb_startup_test_root=share,usb_startup_positive_control=True,private_completion_marker=(share/'screen-result.txt','native screen stream complete'))
values=list(struct.unpack('<32I',(share/'screen-info.bin').read_bytes()));decoded=False
if values[7]==6:decoded=verify_decoded(share,vectors)
matches=(share/'config.bin').is_file() and (share/'config.bin').read_bytes()==(share/'config.expected').read_bytes()
log=TOOLS/'azera-screen-stream-boot.log';lines=log.read_text(errors='replace').splitlines();start=next((i for i,s in enumerate(lines) if 'Azera legacy autorun queued entry=0' in s),None);exceptions=[s for s in lines[start:] if "Exception '" in s] if start is not None else ['Missing dispatch'];stable=all(sha(ROOT/n)==h for n,h in pins.items())
passed=values[:7]==[0x56535a41,1,1,1,1,1,1] and values[7:12]==[6,6,1,1,1] and values[12:14]==[1048576,arm['contextBytes']] and values[14]==max(vectors['frameBytes']) and values[15]==vectors['wireBytes'] and values[16]==len((share/'config.expected').read_bytes()) and values[17]>1 and values[18:22]==[1,1,1,7] and not any(values[22:]) and decoded and matches and stable and not exceptions and result['stoppedOnPrivateCompletion'] and not result['fatalReported'] and result['romSha256']==result['originalROMSha256']
report=dict(passed=bool(passed),run=str(fixture),results=values,vectors=vectors,sourceSHA256=pins,stableBytesVerified=stable,postDispatchExceptions=exceptions,boot=result,host=host,originalROMImportsVerified=True,probeBytes=probe.stat().st_size,codecConfigMatched=matches,nativeFrameBytesMatched=decoded,hostDecodedPixelsMatched=decoded,nativeScreenStreamTested=True,transport='fragmented CE file reads; no TCP/USB screen stream',RTSPIntegrated=False,hardwareDecoderTested=False,nativeCarPlaySessionEstablished=False,physicalPhoneTested=False,scope='Actual original-ROM CE screen framing/HKDF/decryption of six independently encrypted real 800x480 H264 access units, retained outputs and erasure. Exported frame bytes decode on the PC to exactly the source pixels. Explicit fixture shared secret; no paired control handoff, advertised screen, native TCP/USB media or CE hardware decoder.')
shutil.copyfile(log,fixture/'boot.log');(fixture/'validation.json').write_text(json.dumps(report,indent=2)+'\n');(OUT/'native-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ['sourceSHA256','boot','host']},indent=2));assert passed
