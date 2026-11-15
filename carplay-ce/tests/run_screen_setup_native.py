"""Actual CE control verification -> typed offer -> unique screen key -> video."""
from pathlib import Path
import hashlib,json,plistlib,re,shutil,struct,subprocess,sys,time
from screen_native_vectors import create,verify_decoded
from channel_native_vectors import request,tlv,public
from cryptography.hazmat.primitives import hashes
from cryptography.hazmat.primitives.asymmetric import ed25519,x25519
from cryptography.hazmat.primitives.kdf.hkdf import HKDF
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;TOOLS=ROOT/'analysis/emulator-tools';OUT=HERE/'build/screen-setup-native-tests';OUT.mkdir(parents=True,exist_ok=True)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest();pins={}
def pin(p):pins[str(p.relative_to(ROOT))]=sha(p)
def checked(p):
 j=json.loads(p.read_text());assert j['passed'];pin(p)
 for n,h in j['sourceSHA256'].items():assert sha(ROOT/n)==h,n;pins[n]=h
 return j
arm=checked(HERE/'build/screen-setup-tests/validation.json');assert arm['groups']==10
crypto=checked(HERE/'build/crypto/build.json');srp=checked(HERE/'build/srp/build.json');ip6=checked(HERE/'build/ip6/build.json');archives=[Path(ip6['archive']),Path(srp['archive']),Path(crypto['archive'])]
for p,j in zip(archives,[ip6,srp,crypto]):assert sha(p)==j['archiveSHA256'];pin(p)
fixture=ROOT/'analysis/prototypes/usb-startup'/('screen-setup-'+str(time.time_ns()));share=fixture/'share';share.mkdir(parents=True);vectors=create(share)
client=x25519.X25519PrivateKey.from_private_bytes(bytes(range(101,133)));server=x25519.X25519PrivateKey.from_private_bytes(bytes(range(71,103)));identity=ed25519.Ed25519PrivateKey.from_private_bytes(bytes(range(1,33)));phone=ed25519.Ed25519PrivateKey.from_private_bytes(bytes(range(33,65)));shared=client.exchange(server.public_key())
hkdf=lambda salt,info:HKDF(hashes.SHA512(),32,salt,info).derive(shared);pairkey=hkdf(b'Pair-Verify-Encrypt-Salt',b'Pair-Verify-Encrypt-Info')
m1=tlv([(6,b'\1'),(3,public(client))]);sub=tlv([(1,b'AZERA-CIPHER'),(10,identity.sign(public(server)+b'AZERA-CIPHER'+public(client)))]);m2=tlv([(6,b'\2'),(3,public(server)),(5,ChaCha20Poly1305(pairkey).encrypt(bytes(4)+b'PV-Msg02',sub,b''))]);sub=tlv([(1,b'phone'),(10,phone.sign(public(client)+b'phone'+public(server)))]);m3=tlv([(6,b'\3'),(5,ChaCha20Poly1305(pairkey).encrypt(bytes(4)+b'PV-Msg03',sub,b''))])
from info_native_vectors import tree
oracle=HERE/'build/rtsp-tests/oracle.exe';plist_oracle=HERE/'build/bplist-tests/oracle.exe'
for exe in [oracle,plist_oracle]:
 j=json.loads((exe.parent/'validation.json').read_text());assert j['passed'] and sha(exe)==j['oracleSHA256'];pin(exe);pin(exe.parent/'validation.json')
r=subprocess.run([str(plist_oracle)],input=(tree(dict(streams=[dict(type=110,dataPort=45400)])).hex()+'\n').encode(),capture_output=True);assert r.returncode==0;setup_reply=bytes.fromhex(r.stdout.decode().strip())
def offer(i):return plistlib.dumps(dict(streams=[dict(type=110,streamConnectionID=i)]),fmt=plistlib.FMT_BINARY,sort_keys=False)
requests=[request('POST','/pair-verify',1,m1),request('POST','/pair-verify',2,m3),request('SETUP','rtsp://headunit/session',3,offer(71)),request('SETUP','rtsp://headunit/session',4,offer(71)),request('SETUP','rtsp://headunit/session',5,offer(72)),request('TEARDOWN','rtsp://headunit/session',6,plistlib.dumps(dict(streams=[dict(type=110)]),fmt=plistlib.FMT_BINARY)),request('SETUP','rtsp://headunit/session',7,offer(72)),request('SETUP','rtsp://headunit/session',8,offer(73))]
statuses=[200,200,200,500,200,200,500,200];bodies=[m2,b'\6\1\4',setup_reply,b'',setup_reply,b'',b'',setup_reply];types=['application/pairing+tlv8']*2+['application/x-apple-binary-plist',None,'application/x-apple-binary-plist',None,None,'application/x-apple-binary-plist'];commands=[]
for q,status,body,ct in zip(requests,statuses,bodies,types):
 line=q.hex()+' '+str(status)+' '+(body.hex() if body else '-')
 if ct:line+=' '+b'Content-Type'.hex()+' '+ct.encode().hex()
 commands.append(line)
r=subprocess.run([str(oracle)],input=('\n'.join(commands)+'\n').encode(),capture_output=True);assert r.returncode==0;responses=[bytes.fromhex(line.split()[-1]) for line in r.stdout.decode().splitlines()];assert len(responses)==8
for i,(q,p) in enumerate(zip(requests,responses),1):(share/f'setup-request-{i}.bin').write_bytes(q);(share/f'setup-response-{i}.expected').write_bytes(p)
(share/'controller.pub').write_bytes(public(phone));(share/'setup-reply.expected').write_bytes(setup_reply)
def expand(p):pin(p);return re.sub(r'^#include "([^"\n]+)"',lambda m:expand(p.parent/m[1] if (p.parent/m[1]).is_file() else HERE/m[1]),p.read_text(encoding='utf-8'),flags=re.M)
helper_path=HERE/'tests/ce-ip6-native.c';pin(helper_path);helpers=helper_path.read_text().split('static int datagrams(')[0];helpers=re.sub(r'^#include "([^"\n]+)"',lambda m:expand(HERE/m[1]),helpers,flags=re.M)
(fixture/'collector.c').write_text(expand(HERE/'tests/ce-screen-setup-native.c').replace('/* @NETWORK_HELPERS@ */',helpers),encoding='utf-8')
template=ROOT/'usb-sky-menu/source-local/base/build-exe.py';pin(template);builder=template.read_text();builder=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',builder,flags=re.M);builder=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({share.as_posix()!r})',builder,flags=re.M)
builder=builder.replace("exe=OUT/'AzeraCollector.exe'","exe=OUT/'AzeraUsbStartupProbe.exe'").replace('.data : { *(.data*) }','.data : { LONG(0); *(.data*) }').replace("'imports.o','-target'","'imports.o',"+','.join(repr(str(p)) for p in archives)+",'-target'");(fixture/'build.py').write_text(builder);subprocess.run([sys.executable,str(fixture/'build.py')],check=True,stdout=subprocess.DEVNULL)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'));import pefile
probe=share/'AzeraUsbStartupProbe.exe';pe=pefile.PE(str(probe));available={e.name for e in pefile.PE(str(ROOT/'analysis/firmware/os-extracted/fs/Windows/coredll.dll')).DIRECTORY_ENTRY_EXPORT.symbols if e.name};assert all(d.dll.lower()==b'coredll.dll' and all(i.name in available for i in d.imports) for d in pe.DIRECTORY_ENTRY_IMPORT)
peer_source=HERE/'tests/linux-screen-setup-peer.py';peer_path=fixture/peer_source.name;shutil.copyfile(peer_source,peer_path)
for p in [HERE/'tests/screen_native_vectors.py',HERE/'tests/channel_native_vectors.py',HERE/'tests/info_native_vectors.py',Path(__file__),probe,peer_source,peer_path,*share.iterdir()]:
 if p.is_file():pin(p)
def wsl(p):s=p.resolve().as_posix();return '/mnt/'+s[0].lower()+s[2:]
sys.path.insert(0,str(TOOLS));import test_azera_boot as boot
sys.path.insert(0,str(ROOT/'usb-sky-menu/source-replacement'));import native_host
host=native_host.prepare(boot,'screen-setup-native-host')
for p in [Path(native_host.__file__),Path(boot.__file__),ROOT/'analysis/firmware/original-os.nb0',boot.HOST/'cerf.exe']:pin(p)
peer=None;linux=None
try:
 with (fixture/'linux-launch.log').open('wb') as log:
  peer=subprocess.Popen(['wsl','-d','VPhoneLab','--','unshare','-n','/tmp/azera-channel-venv/bin/python',wsl(peer_path),wsl(share)],stdout=log,stderr=log);deadline=time.monotonic()+15
  while not (share/'linux-screen-ready.json').is_file():
   if peer.poll() is not None or time.monotonic()>deadline:raise RuntimeError('Linux setup peer failed: '+str(fixture/'linux-launch.log'))
   time.sleep(.05)
  result=boot.run(tag='screen-setup',guest_additions=True,application=False,seconds=240,usb_startup_test_root=share,usb_startup_positive_control=True,private_completion_marker=(share/'screen-setup-result.txt','native RTSP screen setup complete'))
finally:
 if peer is not None:
  (share/'linux-screen-stop').touch()
  try:peer.wait(timeout=10)
  except subprocess.TimeoutExpired:peer.terminate();peer.wait(timeout=5)
  if (share/'linux-screen-result.json').is_file():linux=json.loads((share/'linux-screen-result.json').read_text())
values=list(struct.unpack('<32I',(share/'screen-setup-info.bin').read_bytes()));decoded=verify_decoded(share,vectors) if values[8]==6 else False
log=TOOLS/'azera-screen-setup-boot.log';lines=log.read_text(errors='replace').splitlines();start=next((i for i,s in enumerate(lines) if 'Azera legacy autorun queued entry=0' in s),None);exceptions=[s for s in lines[start:] if "Exception '" in s] if start is not None else ['Missing dispatch'];stable=all(sha(ROOT/n)==h for n,h in pins.items())
peer_ok=linux is not None and linux['error'] is None and not linux['clientErrors'] and linux['threadClosed'] and linux['connections']==linux['closed']==2 and linux['RTSPRequests']==8 and linux['encryptedRequests']==6 and linux['statuses']==statuses and linux['screenBytes']==vectors['wireBytes'] and linux['screenEOF'] and [i['ifname'] for i in linux['interfacesAfterStop']]==['lo']
passed=values[:10]==[0x55535a41,1,1,1,1,1,1,1,6,1] and values[10:17]==[1]*7 and values[17]==arm['contextBytes'] and values[18]>0 and values[19:23]==[vectors['wireBytes'],sum(vectors['frameBytes']),3,1048576] and values[23]==values[24]==0 and all(values[i]>0 for i in [25,26,27]) and not any(values[28:]) and decoded and peer_ok and stable and not exceptions and result['stoppedOnPrivateCompletion'] and not result['fatalReported'] and result['romSha256']==result['originalROMSha256']
report=dict(passed=bool(passed),run=str(fixture),results=values,vectors=vectors,linux=linux,sourceSHA256=pins,stableBytesVerified=stable,postDispatchExceptions=exceptions,boot=result,host=host,originalROMImportsVerified=True,probeBytes=probe.stat().st_size,realLinuxTCPPeer=True,actualPairingAndRTSPSetupOverTCP=True,nativeScreenTCPTested=True,duplicateIDsRejected=True,explicitTeardownTested=True,controlDisconnectRetiresScreen=True,nativeFrameBytesMatched=decoded,hostDecodedPixelsMatched=decoded,USBMediaInThisProof=False,hardwareDecoderTested=False,nativeCarPlaySessionEstablished=False,physicalPhoneTested=False,scope='Original-ROM CE actual TCP control pairing and six encrypted RTSP setup/teardown/replay transactions with an independent Linux peer. Paired screen key drives six real H264 frames over a separate TCP connection; explicit teardown and control EOF retire listeners/keys. Fixture identity/trust/entropy, Ethernet file bridge and native file sink; no USB media, native decoder/display, audio, timing/events, MFi or physical phone.')
shutil.copyfile(log,fixture/'boot.log');(fixture/'validation.json').write_text(json.dumps(report,indent=2)+'\n');(OUT/'native-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ['sourceSHA256','boot','host']},indent=2));assert passed
