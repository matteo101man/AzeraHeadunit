"""Native CE screen TCP owner against an isolated, real Linux TCP sender."""
from pathlib import Path
import hashlib,json,re,shutil,struct,subprocess,sys,time
from screen_native_vectors import create,verify_decoded
from cryptography.hazmat.primitives import hashes
from cryptography.hazmat.primitives.kdf.hkdf import HKDF
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;TOOLS=ROOT/'analysis/emulator-tools';OUT=HERE/'build/screen-ip6-native-tests';OUT.mkdir(parents=True,exist_ok=True)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest();pins={}
def pin(p):pins[str(p.relative_to(ROOT))]=sha(p)
def checked(p):
 j=json.loads(p.read_text());assert j['passed'];pin(p)
 for n,h in j['sourceSHA256'].items():assert sha(ROOT/n)==h,n;pins[n]=h
 return j
arm=checked(HERE/'build/screen-ip6-tests/validation.json');assert arm['groups']==9
ip6=checked(HERE/'build/ip6/build.json');crypto=checked(HERE/'build/crypto/build.json');archives=[Path(ip6['archive']),Path(crypto['archive'])]
for p,j in zip(archives,[ip6,crypto]):assert sha(p)==j['archiveSHA256'];pin(p)
fixture=ROOT/'analysis/prototypes/usb-startup'/('screen-ip6-'+str(time.time_ns()));share=fixture/'share';share.mkdir(parents=True);vectors=create(share)
normal=(share/'screen-wire.bin').read_bytes();config=normal[:128+int.from_bytes(normal[:4],'little')];badkey=HKDF(hashes.SHA512(),32,b'DataStream-Salt72',b'DataStream-Output-Encryption-Key').derive(bytes(range(32)));plain=b'never expose a tampered video frame';header=bytearray(128);struct.pack_into('<I',header,0,len(plain)+16);sealed=bytearray(ChaCha20Poly1305(badkey).encrypt(bytes(12),plain,bytes(header)));sealed[-1]^=1;(share/'screen-bad-wire.bin').write_bytes(config+header+sealed)
def expand(p):pin(p);return re.sub(r'^#include "([^"\n]+)"',lambda m:expand(p.parent/m[1] if (p.parent/m[1]).is_file() else HERE/m[1]),p.read_text(encoding='utf-8'),flags=re.M)
helper_path=HERE/'tests/ce-ip6-native.c';pin(helper_path);helpers=helper_path.read_text().split('static int datagrams(')[0];helpers=re.sub(r'^#include "([^"\n]+)"',lambda m:expand(HERE/m[1]),helpers,flags=re.M)
(fixture/'collector.c').write_text(expand(HERE/'tests/ce-screen-ip6-native.c').replace('/* @NETWORK_HELPERS@ */',helpers),encoding='utf-8')
template=ROOT/'usb-sky-menu/source-local/base/build-exe.py';pin(template);builder=template.read_text();builder=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',builder,flags=re.M);builder=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({share.as_posix()!r})',builder,flags=re.M)
builder=builder.replace("exe=OUT/'AzeraCollector.exe'","exe=OUT/'AzeraUsbStartupProbe.exe'").replace('.data : { *(.data*) }','.data : { LONG(0); *(.data*) }').replace("'imports.o','-target'","'imports.o',"+','.join(repr(str(p)) for p in archives)+",'-target'")
(fixture/'build.py').write_text(builder);subprocess.run([sys.executable,str(fixture/'build.py')],check=True,stdout=subprocess.DEVNULL)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'));import pefile
probe=share/'AzeraUsbStartupProbe.exe';pe=pefile.PE(str(probe));available={e.name for e in pefile.PE(str(ROOT/'analysis/firmware/os-extracted/fs/Windows/coredll.dll')).DIRECTORY_ENTRY_EXPORT.symbols if e.name};assert all(d.dll.lower()==b'coredll.dll' and all(i.name in available for i in d.imports) for d in pe.DIRECTORY_ENTRY_IMPORT)
peer_source=HERE/'tests/linux-screen-peer.py';peer_path=fixture/peer_source.name;shutil.copyfile(peer_source,peer_path)
for p in [HERE/'tests/screen_native_vectors.py',Path(__file__),probe,peer_source,peer_path,*share.glob('*.expected'),share/'screen-wire.bin',share/'screen-bad-wire.bin',share/'screen-vectors.json',share/'source.h264']:pin(p)
def wsl(p):s=p.resolve().as_posix();return '/mnt/'+s[0].lower()+s[2:]
sys.path.insert(0,str(TOOLS));import test_azera_boot as boot
sys.path.insert(0,str(ROOT/'usb-sky-menu/source-replacement'));import native_host
host=native_host.prepare(boot,'screen-ip6-native-host')
for p in [Path(native_host.__file__),Path(boot.__file__),ROOT/'analysis/firmware/original-os.nb0',boot.HOST/'cerf.exe']:pin(p)
peer=None;linux=None
try:
 with (fixture/'linux-launch.log').open('wb') as log:
  peer=subprocess.Popen(['wsl','-d','VPhoneLab','--','unshare','-n','python3',wsl(peer_path),wsl(share)],stdout=log,stderr=log);deadline=time.monotonic()+15
  while not (share/'linux-screen-ready.json').is_file():
   if peer.poll() is not None or time.monotonic()>deadline:raise RuntimeError('Linux screen peer failed: '+str(fixture/'linux-launch.log'))
   time.sleep(.05)
  result=boot.run(tag='screen-ip6',guest_additions=True,application=False,seconds=200,usb_startup_test_root=share,usb_startup_positive_control=True,private_completion_marker=(share/'screen-tcp-result.txt','native TCP screen stream complete'))
finally:
 if peer is not None:
  (share/'linux-screen-stop').touch()
  try:peer.wait(timeout=10)
  except subprocess.TimeoutExpired:peer.terminate();peer.wait(timeout=5)
  if (share/'linux-screen-result.json').is_file():linux=json.loads((share/'linux-screen-result.json').read_text())
values=list(struct.unpack('<32I',(share/'screen-tcp-info.bin').read_bytes()));decoded=verify_decoded(share,vectors) if values[6]==6 else False
log=TOOLS/'azera-screen-ip6-boot.log';lines=log.read_text(errors='replace').splitlines();start=next((i for i,s in enumerate(lines) if 'Azera legacy autorun queued entry=0' in s),None);exceptions=[s for s in lines[start:] if "Exception '" in s] if start is not None else ['Missing dispatch'];stable=all(sha(ROOT/n)==h for n,h in pins.items())
peer_ok=linux is not None and linux['error'] is None and not linux['clientErrors'] and linux['threadClosed'] and linux['connections']==linux['closed']==2 and linux['normalEOF'] and linux['badReset'] and linux['sent']==[len(normal),(share/'screen-bad-wire.bin').stat().st_size] and linux['framesToLinux']>0 and linux['framesToCE']>0 and [i['ifname'] for i in linux['interfacesAfterStop']]==['lo']
config_ok=all((share/n).is_file() and (share/n).read_bytes()==(share/'config.expected').read_bytes() for n in ['config.bin','config-bad.bin'])
passed=values[:16]==[0x4e535a41,1,1,1,1,1,6,1,4,0,1,1,1,1,1,1] and values[16:20]==[len(normal),(share/'screen-bad-wire.bin').stat().st_size,1048576,arm['contextBytes']] and values[20]==1 and values[22]>0 and values[23]>0 and values[27]>0 and not any(values[i] for i in [21,24,25,26,28,29,30,31]) and decoded and config_ok and peer_ok and stable and not exceptions and result['stoppedOnPrivateCompletion'] and not result['fatalReported'] and result['romSha256']==result['originalROMSha256']
report=dict(passed=bool(passed),run=str(fixture),results=values,vectors=vectors,linux=linux,sourceSHA256=pins,stableBytesVerified=stable,postDispatchExceptions=exceptions,boot=result,host=host,originalROMImportsVerified=True,probeBytes=probe.stat().st_size,realLinuxTCPPeer=True,nativeScreenTCPTested=True,nativeFrameBytesMatched=decoded,hostDecodedPixelsMatched=decoded,tamperedFrameRejected=bool(values[8]==4 and values[9]==0 and peer_ok),decoderBackpressureVerified=bool(values[20]),RTSPIntegrated=False,USBMediaInThisProof=False,hardwareDecoderTested=False,nativeCarPlaySessionEstablished=False,physicalPhoneTested=False,scope='Original-ROM CE lwIP accepted TCP screen owner receives six real independently encrypted H264 access units from an isolated Linux TCP sender, preserves consumer backpressure, cleanly closes and resets a fresh-key tampered second stream. Ethernet crosses a file bridge, not USB. Fixture shared secret, no RTSP screen setup, paired-control handoff, native decoder or physical phone.')
shutil.copyfile(log,fixture/'boot.log');(fixture/'validation.json').write_text(json.dumps(report,indent=2)+'\n');(OUT/'native-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ['sourceSHA256','boot','host']},indent=2));assert passed
