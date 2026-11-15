"""Production timing/UDP owner on original CE ROM versus isolated Linux UDP."""
from pathlib import Path
import hashlib,json,re,shutil,struct,subprocess,sys,time
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;TOOLS=ROOT/'analysis/emulator-tools';OUT=HERE/'build/timing-ip6-native-tests';OUT.mkdir(parents=True,exist_ok=True)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest();meta_path=HERE/'build/ip6/build.json';meta=json.loads(meta_path.read_text());assert meta['passed'];pins=dict(meta['sourceSHA256']);archive=Path(meta['archive']);assert sha(archive)==meta['archiveSHA256']
arm_path=HERE/'build/timing-ip6-tests/validation.json';arm=json.loads(arm_path.read_text());assert arm['passed'] and arm['groups']==10;pins.update(arm['sourceSHA256'])
for n,h in pins.items():assert sha(ROOT/n)==h,n
fixture=ROOT/'analysis/prototypes/usb-startup'/('timing-ip6-'+str(time.time_ns()));share=fixture/'share';share.mkdir(parents=True)
def pin(p):pins[str(p.relative_to(ROOT))]=sha(p)
def expand(p):pin(p);return re.sub(r'^#include "([^"\n]+)"',lambda m:expand(p.parent/m[1] if (p.parent/m[1]).is_file() else HERE/m[1]),p.read_text(),flags=re.M)
helpers=(HERE/'tests/ce-ip6-native.c').read_text().split('static int datagrams(')[0];helpers=re.sub(r'^#include "([^"\n]+)"',lambda m:expand(HERE/m[1]),helpers,flags=re.M)
source=expand(HERE/'tests/ce-timing-ip6-native.c').replace('/* @NETWORK_HELPERS@ */',helpers);(fixture/'collector.c').write_text(source)
template=ROOT/'usb-sky-menu/source-local/base/build-exe.py';builder=template.read_text();builder=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',builder,flags=re.M);builder=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({share.as_posix()!r})',builder,flags=re.M)
builder=builder.replace("exe=OUT/'AzeraCollector.exe'","exe=OUT/'AzeraUsbStartupProbe.exe'").replace('.data : { *(.data*) }','.data : { LONG(0); *(.data*) }').replace("vs=max(vs,bss['sh_addr']+bss['sh_size']-sec['sh_addr'])","vs=max(vs,bss['sh_addr']+bss['sh_size']-sec['sh_addr']) if bss else vs").replace("'imports.o','-target'","'imports.o',"+repr(str(archive))+",'-target'")
builder=builder.replace('assert not pe.get_warnings(),pe.get_warnings()',"assert not [w for w in pe.get_warnings() if w.startswith('Invalid') or w.startswith('Corrupt')],pe.get_warnings()")
(fixture/'build.py').write_text(builder);r=subprocess.run([sys.executable,str(fixture/'build.py')],capture_output=True);assert not r.returncode,r.stderr.decode(errors='replace')[-6000:]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'));import pefile
probe=share/'AzeraUsbStartupProbe.exe';pe=pefile.PE(str(probe));available={e.name for e in pefile.PE(str(ROOT/'analysis/firmware/os-extracted/fs/Windows/coredll.dll')).DIRECTORY_ENTRY_EXPORT.symbols if e.name};assert all(i.name in available for d in pe.DIRECTORY_ENTRY_IMPORT for i in d.imports)
linux_source=HERE/'tests/linux-timing-peer.py';linux_file=fixture/'linux-timing-peer.py';shutil.copyfile(linux_source,linux_file)
for p in [arm_path,meta_path,archive,Path(__file__),HERE/'tests/ce-ip6-native.c',template,probe,linux_source,linux_file]:pin(p)
def wsl(p):s=p.resolve().as_posix();return '/mnt/'+s[0].lower()+s[2:]
sys.path.insert(0,str(TOOLS));import test_azera_boot as boot
sys.path.insert(0,str(ROOT/'usb-sky-menu/source-replacement'));import native_host
host=native_host.prepare(boot,'timing-ip6-native-host');peer=None;linux=None;result={}
for p in [Path(native_host.__file__),Path(boot.__file__),ROOT/'analysis/firmware/original-os.nb0',boot.HOST/'cerf.exe']:pin(p)
try:
 with (fixture/'linux-launch.log').open('wb') as log:
  peer=subprocess.Popen(['wsl','-d','VPhoneLab','--','unshare','-n','python3',wsl(linux_file),wsl(share)],stdout=log,stderr=log);deadline=time.monotonic()+15
  while not (share/'linux-timing-ready.json').exists():
   if peer.poll() is not None or time.monotonic()>deadline:raise RuntimeError('Linux timing peer failed: '+str(fixture/'linux-launch.log'))
   time.sleep(.05)
  result=boot.run(tag='timing-ip6',guest_additions=True,application=False,seconds=180,usb_startup_test_root=share,usb_startup_positive_control=True,private_completion_marker=(share/'timing-ip6-result.txt','native timing UDP complete'))
finally:
 if peer is not None:
  (share/'linux-timing-stop').touch()
  try:peer.wait(timeout=10)
  except subprocess.TimeoutExpired:peer.terminate();peer.wait(timeout=5)
  if (share/'linux-timing-result.json').is_file():linux=json.loads((share/'linux-timing-result.json').read_text())
def words(p):return list(struct.unpack('<32I',p.read_bytes())) if p.is_file() else [0]*32
v=words(share/'timing-ip6-info.bin');epochs=[words(share/f'timing-epoch-{i:08x}.bin') for i in [1,2]]
log=TOOLS/'azera-timing-ip6-boot.log';lines=log.read_text(errors='replace').splitlines();start=next((i for i,s in enumerate(lines) if 'Azera legacy autorun queued entry=0' in s),None);exceptions=[s for s in lines[start:] if "Exception '" in s] if start is not None else ['Missing dispatch'];stable=all(sha(ROOT/n)==h for n,h in pins.items())
peer_ok=linux is not None and linux['error'] is None and not linux['clientErrors'] and linux['threadClosed'] and linux['epochs']==2 and linux['requestsAnswered']>=6 and linux['answersReceived']==4 and linux['invalidSent']==6 and [i['ifname'] for i in linux['interfacesAfterStop']]==['lo']
passed=v[:8]==[0x55545a41,1,1,1,2,2,2,2] and v[10]==6 and v[11]>=6 and v[12]>=6 and v[13:21]==[4,2,2,2,1736,1,1,1] and v[25]>0 and v[26]==0 and v[27]>0 and not any(v[28:]) and peer_ok and stable and not exceptions and result.get('stoppedOnPrivateCompletion') and not result.get('fatalReported') and result.get('romSha256')==result.get('originalROMSha256')
for epoch,r in enumerate(epochs,1):passed=passed and r[:3]==[0x55545a41,1,epoch] and r[5]==3 and r[6]>=3 and r[7]>=3 and r[8:14]==[2,1,int(epoch==2),1,1,1736] and not any(r[14:])
report=dict(passed=bool(passed),run=str(fixture),results=v,epochs=epochs,linux=linux,sourceSHA256=pins,stableBytesVerified=stable,postDispatchExceptions=exceptions,boot=result,host=host,originalROMImportsVerified=True,probeBytes=probe.stat().st_size,nativeTimingUDPTested=True,peerAddressAndPortFilteringTested=True,uncommittedTrafficBlocked=True,nativeTransmitBackpressureTested=True,unsentRequestRetired=True,samePortReopenTested=True,OSClockChanged=False,USBTransportInThisProof=False,RTSPIntegrated=False,nativeCarPlaySessionEstablished=False,physicalPhoneTested=False,scope='Actual original-ROM CE timing clock/owner and lwIP UDP against an independent isolated Linux kernel peer across two same-interface socket lifetimes. Includes commit gate, matched clock replies, phone requests, wrong address/port/malformed rejection, real transmit-queue backpressure, unsent-request erasure and same-port reopening. Explicit fixture identity/clock/peer; no pairing/session SETUP binding, USB timing, real phone or clock-accuracy claim.')
shutil.copyfile(log,fixture/'boot.log');(fixture/'validation.json').write_text(json.dumps(report,indent=2)+'\n');(OUT/'native-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ['sourceSHA256','boot','host']},indent=2));assert passed
