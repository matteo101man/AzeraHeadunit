"""Separate CE processes share real decoded RGB and draw a centered viewport."""
from pathlib import Path
import hashlib,json,re,shutil,struct,subprocess,sys,time
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;TOOLS=ROOT/'analysis/emulator-tools';OUT=HERE/'build/frame-native-tests';OUT.mkdir(parents=True,exist_ok=True)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest();pins={}
def pin(p):pins[str(p.relative_to(ROOT))]=sha(p)
for name,groups in [('video-frame',7),('h264',6)]:
 p=HERE/'build'/f'{name}-tests/validation.json';j=json.loads(p.read_text());assert j['passed'] and j['compiledARM'] and j['groups']==groups;pin(p)
 for n,h in j['sourceSHA256'].items():assert sha(ROOT/n)==h,n;pins[n]=h
 assert sha(p.parent/'harness.elf')==j['armSHA256'];pin(p.parent/'harness.elf')
build=json.loads((HERE/'build/h264/build.json').read_text());archive=Path(build['archive']);assert sha(archive)==build['archiveSHA256'];pin(archive)
fixture=ROOT/'analysis/prototypes/usb-startup'/('frame-ui-'+str(time.time_ns()));share=fixture/'share';share.mkdir(parents=True)
def expand(p):
 pin(p);return re.sub(r'^#include "([^"\n]+)"',lambda m:expand(p.parent/m[1] if (p.parent/m[1]).is_file() else HERE/m[1]),p.read_text(encoding='utf-8'),flags=re.M)
assets=HERE/'build/h264-tests/vectors';shutil.copyfile(assets/'config.expected',share/'config.bin')
for i in range(1,7):shutil.copyfile(assets/f'frame-{i}.expected',share/f'frame-{i}.bin')
template=ROOT/'usb-sky-menu/source-local/base/build-exe.py';pin(template)
for sub,source,name in [('',HERE/'tests/ce-frame-publisher-native.c','AzeraUsbStartupProbe.exe'),('viewer',HERE/'tests/ce-frame-ui-native.c','AzeraFrameViewer.exe')]:
 folder=fixture/sub;folder.mkdir(exist_ok=True);(folder/'collector.c').write_text(expand(source),encoding='utf-8');builder=template.read_text();builder=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',builder,flags=re.M);builder=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({share.as_posix()!r})',builder,flags=re.M);builder=builder.replace("exe=OUT/'AzeraCollector.exe'",f"exe=OUT/'{name}'").replace('.data : { *(.data*) }','.data : { LONG(0); *(.data*) }').replace("'imports.o','-target'","'imports.o',"+repr(str(archive))+",'-target'");(folder/'build.py').write_text(builder);r=subprocess.run([sys.executable,str(folder/'build.py')],capture_output=True);assert not r.returncode,r.stderr.decode(errors='replace')[-6000:];pin(folder/'collector.c');pin(folder/'build.py')
sys.path.insert(0,str(ROOT/'analysis/collector-tools'));import pefile
available={e.name for e in pefile.PE(str(ROOT/'analysis/firmware/os-extracted/fs/Windows/coredll.dll')).DIRECTORY_ENTRY_EXPORT.symbols if e.name}
for name in ['AzeraUsbStartupProbe.exe','AzeraFrameViewer.exe']:
 p=share/name;pe=pefile.PE(str(p));assert all(d.dll.lower()==b'coredll.dll' and all(i.name in available for i in d.imports) for d in pe.DIRECTORY_ENTRY_IMPORT);pin(p)
for p in [Path(__file__),*share.iterdir()]:pin(p)
sys.path.insert(0,str(TOOLS));import test_azera_boot as boot
sys.path.insert(0,str(ROOT/'usb-sky-menu/source-replacement'));import native_host
host=native_host.prepare(boot,'frame-ui-native-host')
for p in [Path(native_host.__file__),Path(boot.__file__),ROOT/'analysis/firmware/original-os.nb0',boot.HOST/'cerf.exe']:pin(p)
result=boot.run(tag='frame-ui',guest_additions=True,application=False,seconds=240,usb_startup_test_root=share,usb_startup_positive_control=True,private_completion_marker=(share/'frame-publisher-result.txt','native shared frame complete'))
publisher=list(struct.unpack('<32I',(share/'frame-publisher-info.bin').read_bytes()));ui=list(struct.unpack('<32I',(share/'frame-ui-info.bin').read_bytes()))
log=TOOLS/'azera-frame-ui-boot.log';lines=log.read_text(errors='replace').splitlines();start=next((i for i,s in enumerate(lines) if 'Azera legacy autorun queued entry=0' in s),None);exceptions=[s for s in lines[start:] if "Exception '" in s] if start is not None else ['Missing dispatch'];stable=all(sha(ROOT/n)==h for n,h in pins.items())
pub_ok=publisher[:5]==[0x46505a41,1,1,1,1] and publisher[5]>0 and publisher[6:12]==[6,6,6,1490512,1,1] and publisher[12:21]==[0,1,1,1,1,1,1,768128,44] and not any(publisher[21:24]) and publisher[24:26]==[1,1] and not any(publisher[26:])
ui_ok=ui[:4]==[0x46555a41,1,1,1] and ui[4]==publisher[5] and ui[5:15]==[6,21,900,71,1,80,48,640,1,1] and ui[19:29]==[1,1,1,6,1,1,1,48,128,1] and not any(ui[29:])
passed=pub_ok and ui_ok and stable and not exceptions and result['stoppedOnPrivateCompletion'] and not result['fatalReported'] and result['romSha256']==result['originalROMSha256']
report=dict(passed=bool(passed),run=str(fixture),publisherResults=publisher,UIResults=ui,sourceSHA256=pins,stableBytesVerified=stable,postDispatchExceptions=exceptions,boot=result,host=host,originalROMImportsVerified=True,nativeCrossProcessFrameTested=bool(pub_ok and ui_ok),nativeCenteredPresentationTested=bool(ui_ok),normalGMarketWired=False,physicalPhoneTested=False,scope='Original CE ROM publisher decodes six real WVGA H264 frames, converts RGB565 and publishes through the bounded named frame mapping. A separate CE viewer uses the production frame reader, copies every frame into its own DIB and draws a centered 640x384 viewport at (80,48). Publisher withdrawal invalidates the reader; shared pixels, local caches, decoder pool, GDI and process resources retire. File access-unit fixtures and actual CE APIs; normal GMarket, live network integration of this frame channel and physical phone acceptance remain open.')
shutil.copyfile(log,fixture/'boot.log');(fixture/'validation.json').write_text(json.dumps(report,indent=2)+'\n');(OUT/'native-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ['sourceSHA256','boot','host']},indent=2));assert passed
