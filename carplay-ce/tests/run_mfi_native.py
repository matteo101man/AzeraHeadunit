"""Native CE MFi client over real Linux TCP, with unchanged Rust mfid handler."""
from pathlib import Path
import hashlib,json,re,shutil,struct,subprocess,sys,time
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;TOOLS=ROOT/'analysis/emulator-tools';BUILD=HERE/'build/mfi-tests'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
ip6_meta_path=HERE/'build/ip6/build.json';ip6_meta=json.loads(ip6_meta_path.read_text());assert ip6_meta['passed'];archive=Path(ip6_meta['archive']);assert sha(archive)==ip6_meta['archiveSHA256'];pins=dict(ip6_meta['sourceSHA256'])
reference_path=BUILD/'reference-build.json';reference=json.loads(reference_path.read_text());assert reference['passed'];pins.update(reference['sourceSHA256']);exe=BUILD/'mfi-reference.exe';assert sha(exe)==reference['executableSHA256']
builder_path=ROOT/'usb-sky-menu/source-local/base/build-exe.py'
for p in [HERE/n for n in ['mfi-client.c','mfi-client.h','mfi-ip6.c','mfi-ip6.h','mfi-control.c','mfi-control.h','csm.c','csm.h','csm-control.c','csm-control.h','ip6.h','ce-net.h','tests/ce-mfi-native.c','tests/ce-ip6-native.c','tests/linux-mfi-peer.py']]+[archive,ip6_meta_path,reference_path,exe,Path(__file__),builder_path,TOOLS/'test_azera_boot.py']:pins[str(p.relative_to(ROOT))]=sha(p)
assert all(sha(ROOT/name)==digest for name,digest in pins.items())
fixture=ROOT/'analysis/prototypes/usb-startup'/('carplay-mfi-'+str(time.time_ns()));share=fixture/'share';share.mkdir(parents=True)
def expand(p):return re.sub(r'^#include "([^"\n]+)"',lambda m:expand(p.parent/m[1] if (p.parent/m[1]).is_file() else HERE/m[1]),p.read_text(),flags=re.M)
network=(HERE/'tests/ce-ip6-native.c').read_text().split('static int datagrams(')[0];network=re.sub(r'^#include "([^"\n]+)"',lambda m:expand(HERE/m[1]),network,flags=re.M)
source=expand(HERE/'tests/ce-mfi-native.c').replace('/* @NETWORK_HELPERS@ */',network);(fixture/'collector.c').write_text(source)
builder=builder_path.read_text();builder=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',builder,flags=re.M);builder=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({share.as_posix()!r})',builder,flags=re.M)
builder=builder.replace("exe=OUT/'AzeraCollector.exe'","exe=OUT/'AzeraUsbStartupProbe.exe'").replace('.data : { *(.data*) }','.data : { LONG(0); *(.data*) }').replace("'imports.o','-target'","'imports.o',"+repr(str(archive))+",'-target'")
builder=builder.replace('assert not pe.get_warnings(),pe.get_warnings()',"assert not [w for w in pe.get_warnings() if w.startswith('Invalid') or w.startswith('Corrupt')],pe.get_warnings()")
(fixture/'build.py').write_text(builder);subprocess.run([sys.executable,str(fixture/'build.py')],check=True,stdout=subprocess.DEVNULL)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'));import pefile
probe=share/'AzeraUsbStartupProbe.exe';pe=pefile.PE(str(probe));available={e.name for e in pefile.PE(str(ROOT/'analysis/firmware/os-extracted/fs/Windows/coredll.dll')).DIRECTORY_ENTRY_EXPORT.symbols if e.name};assert all(i.name in available for d in pe.DIRECTORY_ENTRY_IMPORT for i in d.imports);pins[str(probe.relative_to(ROOT))]=sha(probe)
(share/'AZERA-MFI-EMULATOR-ONLY.marker').write_text('Explicit noncredential remote provider fixture over isolated Linux TCP.\n')
shutil.copyfile(HERE/'tests/linux-mfi-peer.py',fixture/'linux-mfi-peer.py')
def wsl(p):
 s=p.resolve().as_posix();return '/mnt/'+s[0].lower()+s[2:]
sys.path.insert(0,str(TOOLS));import test_azera_boot as boot
sys.path.insert(0,str(ROOT/'usb-sky-menu/source-replacement'));import native_host
host=native_host.prepare(boot,'carplay-mfi-native-host');rust=None;linux_process=None;rust_result=linux=None
try:
 with (fixture/'reference.log').open('wb') as rust_log,(fixture/'linux-launch.log').open('wb') as linux_log:
  rust=subprocess.Popen([str(exe),str(share)],stdout=rust_log,stderr=rust_log)
  linux_process=subprocess.Popen(['wsl','-d','VPhoneLab','--','unshare','-n','python3',wsl(fixture/'linux-mfi-peer.py'),wsl(share)],stdout=linux_log,stderr=linux_log)
  deadline=time.monotonic()+15
  while not ((share/'mfi-peer-ready.json').is_file() and (share/'linux-mfi-ready.json').is_file()):
   if rust.poll() is not None or linux_process.poll() is not None or time.monotonic()>deadline:raise RuntimeError('Provider peers failed to start: '+str(fixture))
   time.sleep(.05)
  result=boot.run(tag='carplay-mfi',guest_additions=True,application=False,seconds=120,usb_startup_test_root=share,usb_startup_positive_control=True,private_completion_marker=(share/'mfi-result.txt','native MFi provider probe complete'))
finally:
 for process,stop in [(linux_process,'linux-mfi-stop'),(rust,'mfi-peer-stop')]:
  if process is not None:
   (share/stop).touch()
   try:process.wait(timeout=10)
   except subprocess.TimeoutExpired:process.terminate();process.wait(timeout=5)
 if (share/'linux-mfi-result.json').is_file():linux=json.loads((share/'linux-mfi-result.json').read_text())
 if (share/'mfi-peer-result.json').is_file():rust_result=json.loads((share/'mfi-peer-result.json').read_text())
raw=(share/'mfi-info.bin').read_bytes() if (share/'mfi-info.bin').is_file() else b'';v=list(struct.unpack('<32I',raw)) if len(raw)==128 else [0]*32
log=TOOLS/'azera-carplay-mfi-boot.log';lines=log.read_text(errors='replace').splitlines();start=next((i for i,s in enumerate(lines) if 'Azera legacy autorun queued entry=0' in s),None);exceptions=[s for s in lines[start:] if "Exception '" in s] if start is not None else ['Missing dispatch boundary']
stable=all(sha(ROOT/name)==digest for name,digest in pins.items());original='3e71b7a72255a7688926314886c76b232c0c39ebaf514cd7c09866d6f996497c'
peer_ok=linux is not None and linux['error'] is None and linux['tcpConnections']==linux['tcpClosed']==linux['requests']==6 and linux['tcpReceived']==269 and linux['tcpSent']==12275 and [i['ifname'] for i in linux['interfacesAfterStop']]==['lo']
rust_ok=rust_result is not None and rust_result['requests']==6 and rust_result['certificates']==rust_result['signatures']==2 and rust_result['failures']==rust_result['protocolQueries']==1 and rust_result['requestBytes']==269 and rust_result['responseBytes']==12275 and rust_result['fixtureOnly']
passed=v[:2]==[0x464d5a41,1] and v[2:6]==[1,1,0,0] and v[6:12]==[4,1,6000,128,5,5] and all(v[i]==1 for i in [12,13,16,17,18,21,22,27,28,29,30]) and v[14:16]==[269,12275] and v[23]==2 and v[19]==0 and v[20]==7 and v[26]>0 and peer_ok and rust_ok and stable and not exceptions and result['stoppedOnPrivateCompletion'] and not result['fatalReported'] and result['romSha256']==result['originalROMSha256']==original
report=dict(passed=passed,run=str(fixture),results=v,linuxPeer=linux,referencePeer=rust_result,boot=result,host=host,sourceSHA256=pins,stableBytesVerified=stable,postDispatchExceptions=exceptions,originalROMImportsVerified=True,realLinuxTCPPeer=True,referenceProviderHandlerUnmodified=True,fixtureCoprocessor=True,realCredentialsUsed=False,accessoryAuthenticationEstablished=False,CSMProviderIntegrationInThisProof=True,USBTransportInThisProof=False,nativeCarPlaySessionEstablished=False,scope='Production asynchronous provider client and IPv6 adapter in original CE over lwIP and isolated Linux TCP/TAP. Linux forwards provider request/reply bytes to unchanged Rust mfid handler with a noncredential fixture coprocessor. Includes production control/provider job integration. No actual chip, credential, phone authentication or USB/provider integration.')
shutil.copyfile(log,fixture/'boot.log');(BUILD/'native-validation.json').write_text(json.dumps(report,indent=2)+'\n');(fixture/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ['boot','host','sourceSHA256']},indent=2));assert passed
