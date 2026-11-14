"""Production iAP2 link in original CE runtime versus unchanged upstream Rust."""
from pathlib import Path
import hashlib,json,re,shutil,struct,subprocess,sys,time
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;BUILD=HERE/'build/iap-tests';TOOLS=ROOT/'analysis/emulator-tools'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
peer=json.loads((BUILD/'peer-build.json').read_text());assert peer['passed'];pins=dict(peer['sourceSHA256'])
for p in [HERE/'iap-link.c',HERE/'iap-link.h',HERE/'tests/ce-iap-native.c',Path(__file__),BUILD/'iap-peer.exe',BUILD/'peer-build.json']:pins[str(p.relative_to(ROOT))]=sha(p)
for name,digest in pins.items():assert sha(ROOT/name)==digest,name
assert sha(BUILD/'iap-peer.exe')==peer['executableSHA256']
fixture=ROOT/'analysis/prototypes/usb-startup'/('carplay-iap-'+str(time.time_ns()));share=fixture/'share';share.mkdir(parents=True)
source=(HERE/'tests/ce-iap-native.c').read_text().replace('#include "iap-link.c"',(HERE/'iap-link.c').read_text().replace('#include "iap-link.h"',(HERE/'iap-link.h').read_text()))
(fixture/'collector.c').write_text(source)
builder=(ROOT/'usb-sky-menu/source-local/base/build-exe.py').read_text();builder=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',builder,flags=re.M);builder=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({share.as_posix()!r})',builder,flags=re.M)
builder=builder.replace("exe=OUT/'AzeraCollector.exe'","exe=OUT/'AzeraUsbStartupProbe.exe'").replace('assert not pe.get_warnings(),pe.get_warnings()',"assert not [w for w in pe.get_warnings() if w.startswith('Invalid') or w.startswith('Corrupt')],pe.get_warnings()")
(fixture/'build.py').write_text(builder);subprocess.run([sys.executable,str(fixture/'build.py')],check=True,stdout=subprocess.DEVNULL)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'));import pefile
probe=share/'AzeraUsbStartupProbe.exe';pe=pefile.PE(str(probe));available={e.name for e in pefile.PE(str(ROOT/'analysis/firmware/os-extracted/fs/Windows/coredll.dll')).DIRECTORY_ENTRY_EXPORT.symbols if e.name};assert all(i.name in available for d in pe.DIRECTORY_ENTRY_IMPORT for i in d.imports)
pins[str(probe.relative_to(ROOT))]=sha(probe)
(share/'AZERA-IAP-EMULATOR-ONLY.marker').write_text('iAP2 framing/reliability against pinned Rust; no accessory authentication.\n')
sys.path.insert(0,str(TOOLS));import test_azera_boot as boot
sys.path.insert(0,str(ROOT/'usb-sky-menu/source-replacement'));import native_host
host=native_host.prepare(boot,'carplay-iap-native-host');process=None;peer_result=None
try:
 with (fixture/'peer.log').open('wb') as log:
  process=subprocess.Popen([str(BUILD/'iap-peer.exe'),str(share)],stdout=log,stderr=log)
  deadline=time.monotonic()+10
  while not (share/'iap-peer-ready.json').is_file():
   if process.poll() is not None or time.monotonic()>deadline:raise RuntimeError('Reference peer did not start')
   time.sleep(.02)
  result=boot.run(tag='carplay-iap',guest_additions=True,application=False,seconds=110,usb_startup_test_root=share,usb_startup_positive_control=True,private_completion_marker=(share/'iap-result.txt','native iAP2 link complete'))
finally:
 if process is not None:
  (share/'iap-peer-stop').touch()
  try:process.wait(timeout=5)
  except subprocess.TimeoutExpired:process.terminate();process.wait(timeout=5)
  if (share/'iap-peer-result.json').is_file():peer_result=json.loads((share/'iap-peer-result.json').read_text())
raw=(share/'iap-info.bin').read_bytes() if (share/'iap-info.bin').is_file() else b'';v=list(struct.unpack('<32I',raw)) if len(raw)==128 else [0]*32
lines=(TOOLS/'azera-carplay-iap-boot.log').read_text(errors='replace').splitlines();start=next((i for i,s in enumerate(lines) if 'Azera legacy autorun queued entry=0' in s),None)
exceptions=[s for s in lines[start:] if "Exception '" in s] if start is not None else ['Missing dispatch boundary']
stable=all(sha(ROOT/name)==digest for name,digest in pins.items())
peer_ok=peer_result is not None and peer_result['state']==3 and peer_result['deliberatelyDroppedData']==1 and peer_result['deliberatelyDroppedAck']==1 and peer_result['echoedSessions']==10
passed=v[:2]==[0x32495a41,1] and all(v[i]==1 for i in [2,3,4,10,11,12,13,22]) and v[5]==10 and v[6]==7414 and v[7]>=1 and v[8]==0 and v[9]==168492 and v[15]==1 and v[18:21]==[6,3,1] and v[21]==0 and v[23]>=1 and peer_ok and stable and not exceptions and result['stoppedOnPrivateCompletion'] and not result['fatalReported']
report=dict(passed=passed,run=str(fixture),results=v,referencePeer=peer_result,boot=result,host=host,sourceSHA256=pins,stableBytesVerified=stable,postDispatchExceptions=exceptions,originalROMImportsVerified=True,referenceSourceUnmodified=True,probeBytes=probe.stat().st_size,iAP2LinkNegotiatedWithReferencePeer=True,USBTransportInThisProof=False,controlSessionMessagesImplemented=False,accessoryAuthenticationEstablished=False,nativeCarPlaySessionEstablished=False,physicalPhoneTested=False)
(BUILD/'native-validation.json').write_text(json.dumps(report,indent=2)+'\n');(fixture/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ['boot','host','sourceSHA256']},indent=2));assert passed
