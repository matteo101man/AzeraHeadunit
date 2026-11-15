"""Replay actual iOS ReplayKit pixels through ARM reassembly and original CE GDI.
This is a capture-to-render component test using files, not live USB acceptance.
"""
from pathlib import Path
import hashlib,json,re,struct,subprocess,sys,time
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent
live=sys.argv[1:]==['--live'];assert sys.argv[1:] in ([],['--live'])
proof=ROOT/('integration-lab/ios-live-mirror-validation.json' if live else 'integration-lab/ios-app-mirror-validation.json');ios=json.loads(proof.read_text())
assert ios['passed'] and ios['actualIOSVM'] and ios['appOnly']
w,h=(ios['frames'][0]['width'],ios['frames'][0]['height']) if live else (ios['status']['width'],ios['status']['height']);assert 0<w<=800 and 0<h<=480 and not(w%2 or h%2)
count=len(ios['frames']) if live else 6;assert 1<=count<=6
assets=Path(ios['run'].replace('/mnt/d/','D:/',1));sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
pins={str(proof.relative_to(ROOT)):sha(proof)}
for name,value in ios['sourceSHA256'].items():assert sha(ROOT/'phone-bridge/iphone'/name)==value
fixture=ROOT/'analysis/prototypes/usb-startup'/('ios-rgb565-'+str(time.time_ns()));share=fixture/'share';share.mkdir(parents=True)
wire=bytearray(struct.pack('<3I',w,h,count));images=[]
for i in range(1,count+1):
 p=assets/(f'frame-{i}.bin' if live else f'rgb565-{i}.bin');expected=ios['frames'][i-1]['sha256'] if live else ios['artifacts'][p.name]['sha256'];assert sha(p)==expected;data=p.read_bytes();assert len(data)==w*h*2;images.append(data)
 for offset in range(0,len(data),32700):
  body=struct.pack('<IIIQI',3,w,h,1000000*i,offset)+data[offset:offset+32700];wire+=struct.pack('<I',len(body))+body
(share/'capture-records.bin').write_bytes(wire)
def expand(p):
 pins[str(p.relative_to(ROOT))]=sha(p)
 return re.sub(r'^#include "([^"\n]+)"',lambda m:expand(p.parent/m[1] if (p.parent/m[1]).is_file() else HERE/m[1]),p.read_text(),flags=re.M)
(fixture/'collector.c').write_text(expand(HERE/'tests/ce-mirror-rgb565-native.c'))
template=ROOT/'usb-sky-menu/source-local/base/build-exe.py';pins[str(template.relative_to(ROOT))]=sha(template)
builder=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',template.read_text(),flags=re.M)
builder=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({share.as_posix()!r})',builder,flags=re.M).replace("exe=OUT/'AzeraCollector.exe'","exe=OUT/'AzeraUsbStartupProbe.exe'")
(fixture/'build.py').write_text(builder);r=subprocess.run([sys.executable,str(fixture/'build.py')],capture_output=True);assert not r.returncode,r.stderr.decode(errors='replace')[-4000:]
sys.path.insert(0,str(ROOT/'analysis/emulator-tools'));import test_azera_boot as boot
sys.path.insert(0,str(ROOT/'usb-sky-menu/source-replacement'));import native_host
saved_args=sys.argv;sys.argv=[sys.argv[0]];native_host.prepare(boot,'ios-rgb565-native');sys.argv=saved_args
result=boot.run(tag='ios-rgb565',guest_additions=True,application=False,seconds=240,usb_startup_test_root=share,usb_startup_positive_control=True,private_completion_marker=(share/'mirror-result.txt','native iOS RGB565 complete'))
info=list(struct.unpack('<16I',(share/'mirror-info.bin').read_bytes()))
display=(share/'display-rgb565.bin').read_bytes() if (share/'display-rgb565.bin').exists() else b''
stable=all(sha(ROOT/p)==v for p,v in pins.items())
passed=info[:3]==[0x524d5a41,1,count] and info[4:12]==[1,w,h,1,1,1,1,1] and display==images[-1] and stable and result['stoppedOnPrivateCompletion'] and not result['fatalReported'] and result['romSha256']==result['originalROMSha256']
report=dict(passed=bool(passed),run=str(fixture),results=info,sourceSHA256=pins,producerSHA256=sha(Path(__file__)),iOSCaptureProofSHA256=sha(proof),ipaSHA256=ios['ipaSHA256'],originalROMUnchanged=True,actualReplayKitFrames=6,width=w,height=h,nativeCEReassemblyTested=info[2]==6,nativeGDIReadbackMatched=display==images[-1],centeredWindow=True,borrowedPixelsErased=info[7]==1,physicalPhoneTested=False,physicalCarTested=False,liveUSBTransportTested=False,scope='Six actual iOS VM ReplayKit RGB565 captures replayed through the production ARM chunk reassembler, centered native CE GDI display, exact display readback and cleanup. Private file transport, no screenshots substituted for capture, no native iPhone control, live USB transport, whole-device capture or audio proof.')
report.update(actualReplayKitFrames=count,nativeCEReassemblyTested=info[2]==count,liveVMUSBmuxToPCProven=live,scope='Actual iOS VM ReplayKit RGB565 captures replayed through the production ARM chunk reassembler, centered native CE GDI display, exact display readback and cleanup. Private file transport into CE. No native iPhone control, live CE USB transport, whole-device capture or audio proof.')
out=HERE/'build/ios-rgb565-native-tests';out.mkdir(parents=True,exist_ok=True)
(fixture/'validation.json').write_text(json.dumps(report,indent=2)+'\n');(out/'validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2));assert passed
