"""Original CE ROM: actual ARM decode, GDI presentation/readback and erasure."""
from pathlib import Path
import hashlib,json,re,shutil,struct,subprocess,sys,time
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;TOOLS=ROOT/'analysis/emulator-tools';OUT=HERE/'build/h264-video-native-tests';OUT.mkdir(parents=True,exist_ok=True)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest();arm_path=HERE/'build/h264-tests/validation.json';arm=json.loads(arm_path.read_text());assert arm['passed'] and arm['compiledARM'] and arm['groups']==6;pins=dict(arm['sourceSHA256'])
for n,h in pins.items():assert sha(ROOT/n)==h,n
fixture=ROOT/'analysis/prototypes/usb-startup'/('h264-video-'+str(time.time_ns()));share=fixture/'share';share.mkdir(parents=True)
def pin(p):pins[str(p.relative_to(ROOT))]=sha(p)
def expand(p):
 pin(p);return re.sub(r'^#include "([^"\n]+)"',lambda m:expand(p.parent/m[1] if (p.parent/m[1]).is_file() else HERE/m[1]),p.read_text(encoding='utf-8'),flags=re.M)
(fixture/'collector.c').write_text(expand(HERE/'tests/ce-h264-video-native.c'),encoding='utf-8')
assets=HERE/'build/h264-tests/vectors';shutil.copyfile(assets/'config.expected',share/'config.bin')
for i in range(1,7):shutil.copyfile(assets/f'frame-{i}.expected',share/f'frame-{i}.bin')
build=json.loads((HERE/'build/h264/build.json').read_text());archive=Path(build['archive']);assert sha(archive)==build['archiveSHA256'];pin(archive)
template=ROOT/'usb-sky-menu/source-local/base/build-exe.py';pin(template);builder=template.read_text();builder=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',builder,flags=re.M);builder=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({share.as_posix()!r})',builder,flags=re.M)
builder=builder.replace("exe=OUT/'AzeraCollector.exe'","exe=OUT/'AzeraUsbStartupProbe.exe'").replace('.data : { *(.data*) }','.data : { LONG(0); *(.data*) }').replace("'imports.o','-target'","'imports.o',"+repr(str(archive))+",'-target'")
(fixture/'build.py').write_text(builder);r=subprocess.run([sys.executable,str(fixture/'build.py')],capture_output=True);assert not r.returncode,r.stderr.decode(errors='replace')[-6000:]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'));import pefile
probe=share/'AzeraUsbStartupProbe.exe';pe=pefile.PE(str(probe));available={e.name for e in pefile.PE(str(ROOT/'analysis/firmware/os-extracted/fs/Windows/coredll.dll')).DIRECTORY_ENTRY_EXPORT.symbols if e.name};assert all(d.dll.lower()==b'coredll.dll' and all(i.name in available for i in d.imports) for d in pe.DIRECTORY_ENTRY_IMPORT)
for p in [arm_path,Path(__file__),probe,*share.iterdir()]:pin(p)
sys.path.insert(0,str(TOOLS));import test_azera_boot as boot
sys.path.insert(0,str(ROOT/'usb-sky-menu/source-replacement'));import native_host
host=native_host.prepare(boot,'h264-video-native-host')
for p in [Path(native_host.__file__),Path(boot.__file__),ROOT/'analysis/firmware/original-os.nb0',boot.HOST/'cerf.exe']:pin(p)
result=boot.run(tag='h264-video',guest_additions=True,application=False,seconds=240,usb_startup_test_root=share,usb_startup_positive_control=True,private_completion_marker=(share/'h264-video-result.txt','native h264 video complete'))
values=list(struct.unpack('<32I',(share/'h264-video-info.bin').read_bytes()));actual=b''.join((share/f'decoded-{i}.bin').read_bytes() for i in range(1,7)) if values[5]==6 else b''
rgb=(share/'last-rgb565.bin').read_bytes() if (share/'last-rgb565.bin').is_file() else b'';display=(share/'display-rgb565.bin').read_bytes() if (share/'display-rgb565.bin').is_file() else b''
decode=list(struct.unpack('<6I',(share/'decode-ms.bin').read_bytes())) if values[15] else [];render=list(struct.unpack('<6I',(share/'render-ms.bin').read_bytes())) if values[15] else []
log=TOOLS/'azera-h264-video-boot.log';lines=log.read_text(errors='replace').splitlines();start=next((i for i,s in enumerate(lines) if 'Azera legacy autorun queued entry=0' in s),None);exceptions=[s for s in lines[start:] if "Exception '" in s] if start is not None else ['Missing dispatch'];stable=all(sha(ROOT/n)==h for n,h in pins.items())
passed=values[:8]==[0x56445a41,1,1,1,1,6,3456000,6] and values[8]==arm['peakPoolBytes'] and values[9:21]==[0,2,arm['contextBytes'],48,1,1,1,1,1,1,1,1] and values[21]>0 and not any(values[22:]) and hashlib.sha256(actual).hexdigest()==arm['decodedSHA256'] and len(rgb)==768000 and rgb==display and stable and not exceptions and result['stoppedOnPrivateCompletion'] and not result['fatalReported'] and result['romSha256']==result['originalROMSha256']
report=dict(passed=bool(passed),run=str(fixture),results=values,sourceSHA256=pins,stableBytesVerified=stable,postDispatchExceptions=exceptions,boot=result,host=host,originalROMImportsVerified=True,probeBytes=probe.stat().st_size,decodedSHA256=hashlib.sha256(actual).hexdigest(),RGB565SHA256=hashlib.sha256(rgb).hexdigest(),displayReadbackSHA256=hashlib.sha256(display).hexdigest(),guestDecodeMS=decode,guestRenderMS=render,nativeCEDecodingTested=values[5]==6,nativeGDIPresentationTested=values[14]==1,physicalPerformanceMeasured=False,hardwareDecoderTested=False,networkDecoderIntegrated=False,nativeCarPlaySessionEstablished=False,physicalPhoneTested=False,scope='Original CE ROM decodes six real WVGA Baseline H264 frames in the bounded ARM h264bsd owner, converts YUV420 to RGB565 with integers, blits into a real fullscreen CE window and reads display pixels back through GDI. Files supply the same screen test access units; no PC decoding inside the guest. Byte/pixel identity, borrowed output, full pool and GDI resource cleanup. No timing/network/input/UI coupling, DSP acceleration, audio, MFi or physical phone/car performance claim.')
shutil.copyfile(log,fixture/'boot.log');(fixture/'validation.json').write_text(json.dumps(report,indent=2)+'\n');(OUT/'native-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ['sourceSHA256','boot','host']},indent=2));assert passed
