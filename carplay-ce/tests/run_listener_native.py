"""Production TCP listeners in original CE runtime versus Linux kernel clients."""
from pathlib import Path
import hashlib,json,re,shutil,struct,subprocess,sys,time
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;TOOLS=ROOT/'analysis/emulator-tools'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
meta_path=HERE/'build/ip6/build.json';meta=json.loads(meta_path.read_text());assert meta['passed']
pins=dict(meta['sourceSHA256']);archive=Path(meta['archive']);assert sha(archive)==meta['archiveSHA256']
for p in [archive,meta_path,HERE/'ce-net.h',HERE/'tests/ce-ip6-native.c',HERE/'tests/ce-listener-native.c',HERE/'tests/linux-listener-peer.py',Path(__file__)]:pins[str(p.relative_to(ROOT))]=sha(p)
for name,digest in pins.items():assert sha(ROOT/name)==digest,name
fixture=ROOT/'analysis/prototypes/usb-startup'/('carplay-listener-'+str(time.time_ns()));share=fixture/'share';share.mkdir(parents=True)
helpers=(HERE/'tests/ce-ip6-native.c').read_text().split('static int datagrams(')[0]
source=(HERE/'tests/ce-listener-native.c').read_text().replace('/* @NETWORK_HELPERS@ */',helpers).replace('#include "ce-net.h"',(HERE/'ce-net.h').read_text()).replace('#include "ip6.h"',(HERE/'ip6.h').read_text())
(fixture/'collector.c').write_text(source)
builder=(ROOT/'usb-sky-menu/source-local/base/build-exe.py').read_text()
builder=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',builder,flags=re.M)
builder=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({share.as_posix()!r})',builder,flags=re.M)
builder=builder.replace("exe=OUT/'AzeraCollector.exe'","exe=OUT/'AzeraUsbStartupProbe.exe'").replace('.data : { *(.data*) }','.data : { LONG(0); *(.data*) }')
builder=builder.replace("'imports.o','-target'","'imports.o',"+repr(str(archive))+",'-target'")
builder=builder.replace('assert not pe.get_warnings(),pe.get_warnings()',"assert not [w for w in pe.get_warnings() if w.startswith('Invalid') or w.startswith('Corrupt')],pe.get_warnings()")
(fixture/'build.py').write_text(builder);subprocess.run([sys.executable,str(fixture/'build.py')],check=True,stdout=subprocess.DEVNULL)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'));import pefile
probe=share/'AzeraUsbStartupProbe.exe';rom=ROOT/'analysis/firmware/os-extracted/fs/Windows';available={e.name for e in pefile.PE(str(rom/'coredll.dll')).DIRECTORY_ENTRY_EXPORT.symbols if e.name}
pe=pefile.PE(str(probe));assert all(i.name in available for d in pe.DIRECTORY_ENTRY_IMPORT for i in d.imports)
pins[str(probe.relative_to(ROOT))]=sha(probe);bss=next(s.Misc_VirtualSize for s in pe.sections if s.Name.startswith(b'.data'))
(share/'LISTENER-ONLY.marker').write_text('Native CE IPv6 listeners, isolated local Linux TCP clients.\n')
shutil.copyfile(HERE/'tests/linux-listener-peer.py',fixture/'linux-listener-peer.py')
def wsl(path):
 s=path.resolve().as_posix();return '/mnt/'+s[0].lower()+s[2:]
sys.path.insert(0,str(TOOLS));import test_azera_boot as boot
sys.path.insert(0,str(ROOT/'usb-sky-menu/source-replacement'));import native_host
host=native_host.prepare(boot,'carplay-listener-native-host');peer=None;linux=None
try:
 with (fixture/'linux-launch.log').open('wb') as log:
  peer=subprocess.Popen(['wsl','-d','VPhoneLab','--','unshare','-n','python3',wsl(fixture/'linux-listener-peer.py'),wsl(share)],stdout=log,stderr=log)
  deadline=time.monotonic()+15
  while not (share/'linux-listener-ready.json').exists():
   if peer.poll() is not None or time.monotonic()>deadline:raise RuntimeError('Linux IPv6 peer failed: '+str(fixture/'linux-launch.log'))
   time.sleep(.05)
  result=boot.run(tag='carplay-listener',guest_additions=True,application=False,seconds=180,usb_startup_test_root=share,usb_startup_positive_control=True,private_completion_marker=(share/'listener-result.txt','native TCP listener complete'))
finally:
 if peer is not None:
  (share/'linux-listener-stop').touch()
  try:peer.wait(timeout=10)
  except subprocess.TimeoutExpired:peer.terminate();peer.wait(timeout=5)
  if (share/'linux-listener-result.json').is_file():linux=json.loads((share/'linux-listener-result.json').read_text())
raw=(share/'listener-info.bin').read_bytes() if (share/'listener-info.bin').is_file() else b'';v=list(struct.unpack('<32I',raw)) if len(raw)==128 else [0]*32
lines=(TOOLS/'azera-carplay-listener-boot.log').read_text(errors='replace').splitlines();start=next((i for i,s in enumerate(lines) if 'Azera legacy autorun queued entry=0' in s),None)
exceptions=[s for s in lines[start:] if "Exception '" in s] if start is not None else ['Missing dispatch boundary']
stable=all(sha(ROOT/name)==digest for name,digest in pins.items())
peer_ok=linux is not None and linux['error'] is None and not linux['clientErrors'] and linux['threadsClosed'] and linux['connections']==linux['closed']==6 and linux['epochs']==linux['busyRejected']==2 and linux['sent']==linux['received']==56220 and [i['ifname'] for i in linux['interfacesAfterStop']]==['lo']
passed=v[:2]==[0x4c535a41,1] and all(v[i]==2 for i in [2,3,4,5,10,11,12,13,14,15]) and all(v[i]==6 for i in [6,9,16,17]) and v[7]==v[8]==56220 and v[21]==1 and v[26]==0 and v[27]>0 and peer_ok and stable and not exceptions and result['stoppedOnPrivateCompletion'] and not result['fatalReported']
report=dict(passed=bool(passed),run=str(fixture),results=v,linuxPeer=linux,boot=result,host=host,sourceSHA256=pins,stableBytesVerified=stable,postDispatchExceptions=exceptions,originalROMImportsVerified=True,probeBytes=probe.stat().st_size,probeDataVirtualBytes=bss,lwipVersion=meta['lwipVersion'],lwipCommit=meta['upstreamCommit'],realLinuxIPv6Stack=True,realLinuxTCPClients=True,CEWinsockIPv6Enabled=False,USBTransportInThisProof=False,physicalPhoneTested=False,nativeCarPlaySessionEstablished=False)
shutil.copyfile(TOOLS/'azera-carplay-listener-boot.log',fixture/'boot.log')
out=HERE/'build/listener-tests';out.mkdir(parents=True,exist_ok=True);(out/'native-validation.json').write_text(json.dumps(report,indent=2)+'\n');(fixture/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ['boot','host','sourceSHA256']},indent=2));assert passed
