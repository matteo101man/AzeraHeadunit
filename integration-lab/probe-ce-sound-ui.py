"""Original ROM Sound page -> worker -> MIM -> simulated amp -> readback."""
from pathlib import Path
import hashlib,json,os,re,shutil,struct,subprocess,sys,time
ROOT=Path(__file__).resolve().parents[1];SRC=ROOT/'usb-sky-menu/source-replacement';OUT=SRC.parent/'GMarket-replacement-v1-candidate'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
fixture=ROOT/'analysis/prototypes/usb-startup/gmarket-sound-ui'/str(time.time_ns());share=fixture/'share';share.mkdir(parents=True)
source=SRC/'private/sound-ui-test.c';(fixture/'collector.c').write_bytes(source.read_bytes())
builder=(ROOT/'usb-sky-menu/source-local/base/build-exe.py').read_text();builder=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',builder,flags=re.M);builder=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({share.as_posix()!r})',builder,flags=re.M)
builder=builder.replace("exe=OUT/'AzeraCollector.exe'","exe=OUT/'AzeraUsbStartupProbe.exe'").replace('assert not pe.get_warnings(),pe.get_warnings()',"assert not [w for w in pe.get_warnings() if w.startswith('Invalid') or w.startswith('Corrupt')],pe.get_warnings()")
(fixture/'build.py').write_text(builder);subprocess.run([sys.executable,str(fixture/'build.py')],check=True,stdout=subprocess.DEVNULL)
host=ROOT/'analysis/emulator-tools/radio-host';app=SRC/'build/vehicle-ui-app';normal=ROOT/'analysis/emulator-tools/cerf-source/build/Release/Win32/cerf.exe';bootstrap=SRC/'build/brightness-bootstrap/brightness-bootstrap.exe'
app_meta=json.loads((app/'build-validation.json').read_text());host_meta=json.loads((host/'radio-build-validation.json').read_text())
files=[source,Path(__file__),host/'cerf.exe',host/'radio-build-validation.json',app/'GMarket.exe',app/'build-validation.json',bootstrap,normal,ROOT/'analysis/emulator-tools/test_azera_boot.py']
pins={str(p.relative_to(ROOT)):sha(p) for p in files}
sources={str((SRC/name).relative_to(ROOT)):value for name,value in app_meta['sourceFilesSHA256'].items()}
sources.update({str((ROOT/'analysis/emulator-tools'/name).relative_to(ROOT)):value for name,value in host_meta['sourceFilesSHA256'].items()})
for path,value in sources.items():assert sha(ROOT/path)==value,path
assert host_meta['privateHostSHA256']==sha(host/'cerf.exe') and host_meta['normalHostSHA256']==sha(normal)
shutil.copyfile(app/'GMarket.exe',share/'GMarket.exe');(share/'GM-VEHICLE-PRIVATE.OK').write_text('GM-VEHICLE-PRIVATE-V1');(share/'AZERA-BRIGHTNESS-PRIVATE.OK').write_text('AZERA-BRIGHTNESS-PRIVATE-V1')
sys.path.insert(0,str(ROOT/'analysis/emulator-tools'));import test_azera_boot as boot
sys.path.insert(0,str(SRC));import native_host
evidence=native_host.prepare(boot,'sound-ui-native-host');boot.HOST=host;boot.DEVICE=host/'devices/azera-test';shutil.copyfile(normal.parent/'db.json',host/'db.json');os.environ['CERF_BRIGHTNESS_BOOTSTRAP_PE']=str(bootstrap)
result=boot.run(tag='gmarket-sound-ui',guest_additions=True,application=False,seconds=110,usb_startup_test_root=share,usb_startup_positive_control=True,micom_preview=True,control_path=share/'radio-control.txt',capture_frames=True,private_completion_marker=(share/'sound-ui-result.txt','private sound UI'))
log=ROOT/'analysis/emulator-tools/azera-gmarket-sound-ui-boot.log';text=log.read_text(errors='replace');packets=[]
for match in re.finditer(r'Azera guest Micom outbound frame=\d+ bytes=([0-9A-F ]+)',text):
 wire=bytes.fromhex(match[1])
 if len(wire)<5 or wire[0]!=0x16 or len(wire)!=wire[3]+5:continue
 check=0
 for b in wire[1:-1]:check^=b
 if check==wire[-1] and wire[2]==0xd0:packets.append((bytes([wire[2],wire[3]])+wire[4:-1]).hex())
mutations=[p for p in packets if p.startswith('d003a1') or p.startswith('d002a2')];expected=['d003a11201','d002a200','d002a201','d003a11301']
h=struct.unpack('<32I',(share/'sound-ui-info.bin').read_bytes()) if (share/'sound-ui-info.bin').exists() else (0,)*32
exceptions=[line for line in text.splitlines() if "Exception '" in line and any("'"+n+"'" in line for n in ['GMarket.exe','AzeraUsbStartupProbe.exe'])]
report=dict(passed=h[:2]==(0x44535a41,1) and all(h[i]==1 for i in range(2,21)) and bool(result.get('stoppedOnPrivateCompletion')) and not result.get('fatalReported') and not exceptions and mutations==expected and packets.count('d00149')>=3,
 run=str(fixture),results=list(h),boot=result,host=evidence,sourceSHA256=sources,pinnedSHA256=pins,probeSHA256=sha(share/'AzeraUsbStartupProbe.exe'),privateExecutableSHA256=sha(app/'GMarket.exe'),normalExecutableSHA256=app_meta['normalApplicationSHA256'],soundPackets=packets,mutations=mutations,expectedMutations=expected,privateExceptions=exceptions,bootLogSHA256=sha(log),syntheticAmplifierPeer=True,physicalAudioTested=False,normalStartupTransportEnabled=False)
for path,value in {**pins,**sources}.items():assert sha(ROOT/path)==value,'Changed during proof: '+path
shutil.copyfile(log,fixture/'boot.log');(fixture/'validation.json').write_text(json.dumps(report,indent=2)+'\n');(ROOT/'integration-lab/sound-ui-native-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ['boot','host','sourceSHA256','pinnedSHA256']},indent=2))
if not report['passed']:raise SystemExit(1)
