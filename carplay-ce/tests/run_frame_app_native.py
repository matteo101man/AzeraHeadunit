"""Real GMarket CarPlay page consumes decoded frames from a separate CE process."""
from pathlib import Path
import hashlib,json,re,shutil,struct,subprocess,sys,time
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;TOOLS=ROOT/'analysis/emulator-tools';OUT=HERE/'build/frame-app-tests';OUT.mkdir(parents=True,exist_ok=True)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest();pins={}
def pin(p):pins[str(p.relative_to(ROOT))]=sha(p)
for name,groups in [('video-frame',7),('h264',6)]:
 p=HERE/'build'/f'{name}-tests/validation.json';j=json.loads(p.read_text());assert j['passed'] and j['compiledARM'] and j['groups']==groups;pin(p)
 for n,h in j['sourceSHA256'].items():assert sha(ROOT/n)==h,n;pins[n]=h
 assert sha(p.parent/'harness.elf')==j['armSHA256'];pin(p.parent/'harness.elf')
build=json.loads((HERE/'build/h264/build.json').read_text());archive=Path(build['archive']);assert sha(archive)==build['archiveSHA256'];pin(archive)
app_out=ROOT/'usb-sky-menu/GMarket-replacement-v1-candidate';app=json.loads((app_out/'build-validation.json').read_text());assert app['originalROMImportsVerified'] and not app['takeoverEnabled']
for n,h in app['sourceFilesSHA256'].items():
 p=ROOT/'usb-sky-menu/source-replacement'/n;assert sha(p)==h,n;pin(p)
pin(app_out/'build-validation.json');pin(app_out/'GMarket.exe');assert sha(app_out/'GMarket.exe')==app['sha256']
fixture=ROOT/'analysis/prototypes/usb-startup'/('frame-app-'+str(time.time_ns()));share=fixture/'share';share.mkdir(parents=True)
shutil.copyfile(app_out/'GMarket.exe',share/'GMarket.exe')
def expand(p):
 pin(p);return re.sub(r'^#include "([^"\n]+)"',lambda m:expand(p.parent/m[1] if (p.parent/m[1]).is_file() else HERE/m[1]),p.read_text(encoding='utf-8'),flags=re.M)
assets=HERE/'build/h264-tests/vectors';shutil.copyfile(assets/'config.expected',share/'config.bin')
for i in range(1,7):shutil.copyfile(assets/f'frame-{i}.expected',share/f'frame-{i}.bin')
text=expand(HERE/'tests/ce-frame-publisher-native.c');text=text.replace('void CollectorEntry(void)',expand(HERE/'tests/ce-frame-app-ui.c')+'\nvoid CollectorEntry(void)')
text=text.replace('{800,480,80,48,640,384}','{800,480,100,60,600,360}').replace('AzeraFrameViewer.exe','GMarket.exe')
text=text.replace('mutex=CreateMutexW(0,0,CP_VIDEO_FRAME_LOCK);','if(!ui_control_begin())goto finish;mutex=CreateMutexW(0,0,CP_VIDEO_FRAME_LOCK);ui_frame_mutex=mutex;')
text=text.replace('record[5]=(U32)(uintptr_t)child[2];','record[5]=(U32)(uintptr_t)child[2];if(!ui_begin())goto finish;')
text=text.replace('filename(path,NW("\\\\DiskB\\\\ui-frame-ack-"),i);start=GetTickCount();','if(!ui_ack(i))goto finish;filename(path,NW("\\\\DiskB\\\\ui-frame-ack-"),i);start=GetTickCount();')
assert 'if(!ui_ack(i))goto finish;' in text
text=text.replace('if(child[0]){start=GetTickCount();','ui_finish();if(child[0]){start=GetTickCount();')
(fixture/'collector.c').write_text(text,encoding='utf-8')
template=ROOT/'usb-sky-menu/source-local/base/build-exe.py';pin(template);builder=template.read_text();builder=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',builder,flags=re.M);builder=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({share.as_posix()!r})',builder,flags=re.M);builder=builder.replace("exe=OUT/'AzeraCollector.exe'","exe=OUT/'AzeraUsbStartupProbe.exe'").replace('.data : { *(.data*) }','.data : { LONG(0); *(.data*) }').replace("'imports.o','-target'","'imports.o',"+repr(str(archive))+",'-target'");(fixture/'build.py').write_text(builder)
r=subprocess.run([sys.executable,str(fixture/'build.py')],capture_output=True);assert not r.returncode,r.stderr.decode(errors='replace')[-6000:]
for p in [fixture/'collector.c',fixture/'build.py',Path(__file__),*share.iterdir()]:pin(p)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'));import pefile
available={e.name for e in pefile.PE(str(ROOT/'analysis/firmware/os-extracted/fs/Windows/coredll.dll')).DIRECTORY_ENTRY_EXPORT.symbols if e.name}
for n in ['AzeraUsbStartupProbe.exe','GMarket.exe']:
 pe=pefile.PE(str(share/n));assert all(d.dll.lower()==b'coredll.dll' and all(i.name in available for i in d.imports) for d in pe.DIRECTORY_ENTRY_IMPORT)
sys.path.insert(0,str(TOOLS));import test_azera_boot as boot
sys.path.insert(0,str(ROOT/'usb-sky-menu/source-replacement'));import native_host
host=native_host.prepare(boot,'frame-app-native-host')
for p in [Path(native_host.__file__),Path(boot.__file__),ROOT/'analysis/firmware/original-os.nb0',boot.HOST/'cerf.exe']:pin(p)
result=boot.run(tag='frame-app',guest_additions=True,application=False,seconds=240,usb_startup_test_root=share,usb_startup_positive_control=True,private_completion_marker=(share/'frame-publisher-result.txt','native shared frame complete'))
publisher=list(struct.unpack('<32I',(share/'frame-publisher-info.bin').read_bytes()));ui=list(struct.unpack('<32I',(share/'frame-app-info.bin').read_bytes()))
log=TOOLS/'azera-frame-app-boot.log';lines=log.read_text(errors='replace').splitlines();start=next((i for i,s in enumerate(lines) if 'Azera legacy autorun queued entry=0' in s),None);exceptions=[s for s in lines[start:] if "Exception '" in s] if start is not None else ['Missing dispatch'];stable=all(sha(ROOT/n)==h for n,h in pins.items())
pub_ok=publisher[:5]==[0x46505a41,1,1,1,1] and publisher[5]>0 and publisher[6:12]==[6,6,6,1490512,1,1] and publisher[12:21]==[0,1,1,1,1,1,1,768128,44] and not any(publisher[21:24]) and publisher[24:26]==[1,1] and not any(publisher[26:])
ui_ok=ui[:7]==[0x41465a41,1,1,1,1,6,21] and ui[7]>=2 and ui[8]>=6 and ui[9:12]==[1,1,1] and ui[12]>=2 and ui[13]>=6 and ui[14:20]==[1]*6 and ui[20:22]==[1,1] and not any(ui[22:])
passed=pub_ok and ui_ok and stable and not exceptions and result['stoppedOnPrivateCompletion'] and not result['fatalReported'] and result['romSha256']==result['originalROMSha256']
report=dict(passed=bool(passed),run=str(fixture),publisherResults=publisher,UIResults=ui,sourceSHA256=pins,stableBytesVerified=stable,postDispatchExceptions=exceptions,boot=result,host=host,originalROMImportsVerified=True,appExecutableSHA256=app['sha256'],normalGMarketWired=bool(ui_ok),physicalPhoneTested=False,liveNetworkFrameChannelTested=False,scope='Actual GMarket CarPlay page and separate native CE publisher. Public status is a local fixture, H264 comes from file access units, real CE shared-frame IPC/worker/UI-thread GDI draw and pen navigation. Six viewport captures, page leave/reopen, producer withdrawal and cooperative app shutdown. Original ROM; no physical phone, network coupling, touch-to-HID or audio.')
shutil.copyfile(log,fixture/'boot.log');(fixture/'validation.json').write_text(json.dumps(report,indent=2)+'\n');(OUT/'native-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ['sourceSHA256','boot','host']},indent=2));assert passed
