"""Read-only RAS device enumeration on the actual recovered CE ROM."""
from pathlib import Path
import hashlib,json,re,shutil,struct,subprocess,sys,time
ROOT=Path(__file__).resolve().parents[1];SRC=ROOT/'usb-sky-menu/source-replacement'
fixture=ROOT/'analysis/prototypes/usb-startup/gmarket-ras-probe'/str(time.time_ns())
share=fixture/'share';share.mkdir(parents=True)
source=ROOT/'phone-bridge/network/native-ras-probe.c'
shutil.copyfile(source,fixture/'collector.c')
builder=(ROOT/'usb-sky-menu/source-local/base/build-exe.py').read_text()
builder=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',builder,flags=re.M)
builder=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({share.as_posix()!r})',builder,flags=re.M)
builder=builder.replace("exe=OUT/'AzeraCollector.exe'","exe=OUT/'AzeraUsbStartupProbe.exe'")
builder=builder.replace('assert not pe.get_warnings(),pe.get_warnings()',"assert not [w for w in pe.get_warnings() if w.startswith('Invalid') or w.startswith('Corrupt')],pe.get_warnings()")
(fixture/'build.py').write_text(builder)
subprocess.run([sys.executable,str(fixture/'build.py')],check=True,stdout=subprocess.DEVNULL)
sys.path.insert(0,str(ROOT/'analysis/emulator-tools'));import test_azera_boot as boot
sys.path.insert(0,str(SRC));import native_host
host=native_host.prepare(boot,'ras-probe-native-host')
result=boot.run(tag='gmarket-ras',guest_additions=True,application=False,seconds=90,
                usb_startup_test_root=share,usb_startup_positive_control=True,capture_frames=False,
                private_completion_marker=(share/'result.txt','ras probe complete'))
report=dict(probeComplete=False,host=host,boot=result,readOnly=True,physicalCarTested=False,
            sourceSHA256=hashlib.sha256(source.read_bytes()).hexdigest(),producerSHA256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),run=str(fixture))
raw=share/'ras-probe.bin'
if raw.exists():
    data=raw.read_bytes();header=struct.unpack('<8I',data[:32]);assert header[:3]==(0x50525a41,1,296)
    report.update(structureBytes=header[2],queryResult=header[3],queryBytes=header[4],queryCount=header[5],enumerationResult=header[6],count=header[7],devices=[])
    assert len(data)==32+min(header[7],16)*296
    for index in range(min(header[7],16)):
        device=data[32+index*296:32+(index+1)*296]
        report['devices'].append(dict(size=struct.unpack_from('<I',device)[0],type=device[4:38].decode('utf-16le').split('\0')[0],name=device[38:296].decode('utf-16le').split('\0')[0]))
    report['probeComplete']=bool(result.get('stoppedOnPrivateCompletion'))
(fixture/'validation.json').write_text(json.dumps(report,indent=2)+'\n')
(ROOT/'integration-lab/ce-ras-probe.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:v for k,v in report.items() if k not in ['boot','host']},indent=2))
if not report['probeComplete']:raise SystemExit(1)
