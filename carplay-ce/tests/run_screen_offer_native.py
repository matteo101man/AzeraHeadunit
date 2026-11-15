"""Actual CE control verification -> typed offer -> unique screen key -> video."""
from pathlib import Path
import hashlib,json,plistlib,re,shutil,struct,subprocess,sys,time
from screen_native_vectors import create,verify_decoded
from channel_native_vectors import request,tlv,public
from cryptography.hazmat.primitives import hashes
from cryptography.hazmat.primitives.asymmetric import ed25519,x25519
from cryptography.hazmat.primitives.kdf.hkdf import HKDF
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;TOOLS=ROOT/'analysis/emulator-tools';OUT=HERE/'build/screen-offer-native-tests';OUT.mkdir(parents=True,exist_ok=True)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest();pins={}
def pin(p):pins[str(p.relative_to(ROOT))]=sha(p)
def checked(p):
 j=json.loads(p.read_text());assert j['passed'];pin(p)
 for n,h in j['sourceSHA256'].items():assert sha(ROOT/n)==h,n;pins[n]=h
 return j
arm=checked(HERE/'build/screen-offer-tests/validation.json');assert arm['groups']==10
crypto=checked(HERE/'build/crypto/build.json');srp=checked(HERE/'build/srp/build.json');archives=[Path(srp['archive']),Path(crypto['archive'])]
for p,j in zip(archives,[srp,crypto]):assert sha(p)==j['archiveSHA256'];pin(p)
fixture=ROOT/'analysis/prototypes/usb-startup'/('screen-offer-'+str(time.time_ns()));share=fixture/'share';share.mkdir(parents=True);vectors=create(share)
client=x25519.X25519PrivateKey.from_private_bytes(bytes(range(101,133)));server=x25519.X25519PrivateKey.from_private_bytes(bytes(range(71,103)));identity=ed25519.Ed25519PrivateKey.from_private_bytes(bytes(range(1,33)));phone=ed25519.Ed25519PrivateKey.from_private_bytes(bytes(range(33,65)));shared=client.exchange(server.public_key())
hkdf=lambda salt,info:HKDF(hashes.SHA512(),32,salt,info).derive(shared);pairkey=hkdf(b'Pair-Verify-Encrypt-Salt',b'Pair-Verify-Encrypt-Info')
m1=tlv([(6,b'\1'),(3,public(client))]);sub=tlv([(1,b'AZERA-CIPHER'),(10,identity.sign(public(server)+b'AZERA-CIPHER'+public(client)))]);m2=tlv([(6,b'\2'),(3,public(server)),(5,ChaCha20Poly1305(pairkey).encrypt(bytes(4)+b'PV-Msg02',sub,b''))]);sub=tlv([(1,b'phone'),(10,phone.sign(public(client)+b'phone'+public(server)))]);m3=tlv([(6,b'\3'),(5,ChaCha20Poly1305(pairkey).encrypt(bytes(4)+b'PV-Msg03',sub,b''))])
requests=[request('POST','/pair-verify',1,m1),request('POST','/pair-verify',2,m3)];oracle=HERE/'build/rtsp-tests/oracle.exe';oracle_meta=json.loads((oracle.parent/'validation.json').read_text());assert oracle_meta['passed'] and sha(oracle)==oracle_meta['oracleSHA256'];pin(oracle);pin(oracle.parent/'validation.json')
commands=[q.hex()+' 200 '+p.hex()+' '+b'Content-Type'.hex()+' '+b'application/pairing+tlv8'.hex() for q,p in zip(requests,[m2,b'\6\1\4'])];r=subprocess.run([str(oracle)],input=('\n'.join(commands)+'\n').encode(),capture_output=True);assert r.returncode==0;rsp=[bytes.fromhex(line.split()[-1]) for line in r.stdout.decode().splitlines()];assert len(rsp)==2
for name,data in [('controller.pub',public(phone)),('pair-M1.request',requests[0]),('pair-M3.request',requests[1]),('pair-M2.expected',rsp[0]),('pair-M4.expected',rsp[1])]: (share/name).write_bytes(data)
for identifier in [71,72,73,'71']:
 name='string-71' if isinstance(identifier,str) else str(identifier);(share/f'offer-{name}.bin').write_bytes(plistlib.dumps(dict(streams=[dict(type=110,streamConnectionID=identifier)]),fmt=plistlib.FMT_BINARY,sort_keys=False))
key=hkdf(b'DataStream-Salt71',b'DataStream-Output-Encryption-Key');(share/'key.expected').write_bytes(key);(share/'key-71.expected').write_bytes(key);(share/'key-72.expected').write_bytes(hkdf(b'DataStream-Salt72',b'DataStream-Output-Encryption-Key'))
wire=(share/'screen-wire.bin').read_bytes();config_end=128+int.from_bytes(wire[:4],'little');unknown_end=config_end+128+int.from_bytes(wire[config_end:config_end+4],'little');rebuilt=wire[:unknown_end]
for i in range(1,7):
 p=(share/f'frame-{i}.expected').read_bytes();h=bytearray(128);struct.pack_into('<I',h,0,len(p)+16);rebuilt+=h+ChaCha20Poly1305(key).encrypt(bytes(4)+struct.pack('<Q',i-1),p,bytes(h))
assert len(rebuilt)==vectors['wireBytes'];(share/'screen-wire.bin').write_bytes(rebuilt);vectors['controlPairingCoupled']=True;(share/'screen-vectors.json').write_text(json.dumps(vectors,indent=2)+'\n')
def expand(p):pin(p);return re.sub(r'^#include "([^"\n]+)"',lambda m:expand(p.parent/m[1] if (p.parent/m[1]).is_file() else HERE/m[1]),p.read_text(encoding='utf-8'),flags=re.M)
(fixture/'collector.c').write_text(expand(HERE/'tests/ce-screen-offer-native.c'),encoding='utf-8')
template=ROOT/'usb-sky-menu/source-local/base/build-exe.py';pin(template);builder=template.read_text();builder=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',builder,flags=re.M);builder=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({share.as_posix()!r})',builder,flags=re.M)
builder=builder.replace("exe=OUT/'AzeraCollector.exe'","exe=OUT/'AzeraUsbStartupProbe.exe'").replace('.data : { *(.data*) }','.data : { LONG(0); *(.data*) }').replace("'imports.o','-target'","'imports.o',"+','.join(repr(str(p)) for p in archives)+",'-target'");(fixture/'build.py').write_text(builder);subprocess.run([sys.executable,str(fixture/'build.py')],check=True,stdout=subprocess.DEVNULL)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'));import pefile
probe=share/'AzeraUsbStartupProbe.exe';pe=pefile.PE(str(probe));available={e.name for e in pefile.PE(str(ROOT/'analysis/firmware/os-extracted/fs/Windows/coredll.dll')).DIRECTORY_ENTRY_EXPORT.symbols if e.name};assert all(d.dll.lower()==b'coredll.dll' and all(i.name in available for i in d.imports) for d in pe.DIRECTORY_ENTRY_IMPORT)
for p in [HERE/'tests/screen_native_vectors.py',HERE/'tests/channel_native_vectors.py',Path(__file__),probe,*share.iterdir()]:
 if p.is_file():pin(p)
sys.path.insert(0,str(TOOLS));import test_azera_boot as boot
sys.path.insert(0,str(ROOT/'usb-sky-menu/source-replacement'));import native_host
host=native_host.prepare(boot,'screen-offer-native-host')
for p in [Path(native_host.__file__),Path(boot.__file__),ROOT/'analysis/firmware/original-os.nb0',boot.HOST/'cerf.exe']:pin(p)
result=boot.run(tag='screen-offer',guest_additions=True,application=False,seconds=180,usb_startup_test_root=share,usb_startup_positive_control=True,private_completion_marker=(share/'offer-result.txt','native screen offer complete'))
values=list(struct.unpack('<32I',(share/'offer-info.bin').read_bytes()));decoded=verify_decoded(share,vectors) if values[20]==6 else False;matches=all((share/a).is_file() and (share/a).read_bytes()==(share/b).read_bytes() for a,b in [('pair-M2.out','pair-M2.expected'),('pair-M4.out','pair-M4.expected'),('key-71.out','key-71.expected'),('key-72.out','key-72.expected'),('config.bin','config.expected')])
log=TOOLS/'azera-screen-offer-boot.log';lines=log.read_text(errors='replace').splitlines();start=next((i for i,s in enumerate(lines) if 'Azera legacy autorun queued entry=0' in s),None);exceptions=[s for s in lines[start:] if "Exception '" in s] if start is not None else ['Missing dispatch'];stable=all(sha(ROOT/n)==h for n,h in pins.items())
passed=values[:2]==[0x4f535a41,1] and values[2:17]==[1]*15 and values[17:19]==[arm['viewBytes'],arm['ledgerBytes']] and values[19]>0 and values[20:25]==[6,len(rebuilt),2,1,39] and not any(values[25:]) and matches and decoded and stable and not exceptions and result['stoppedOnPrivateCompletion'] and not result['fatalReported'] and result['romSha256']==result['originalROMSha256']
report=dict(passed=bool(passed),run=str(fixture),results=values,vectors=vectors,sourceSHA256=pins,stableBytesVerified=stable,postDispatchExceptions=exceptions,boot=result,host=host,originalROMImportsVerified=True,probeBytes=probe.stat().st_size,actualControlHandshakeTested=True,partialM4CannotAuthorizeTested=bool(values[7]),duplicateIDAfterRestartRejected=bool(values[13]),keyHandoffToScreenTested=bool(decoded and matches),nativeFrameBytesMatched=decoded,hostDecodedPixelsMatched=decoded,RTSPSetupDispatchIntegrated=False,TCPMediaInThisProof=False,USBMediaInThisProof=False,hardwareDecoderTested=False,physicalPhoneTested=False,scope='Original-ROM CE actual M1-M4 control-channel verification and final-response key claim, validated binary-plist offer and persistent nonsecret ID ledger, derived-key decryption of six real H264 frames. Explicit fixture trust/entropy, file-driven protocol inputs/sink; no RTSP SETUP route, screen listener, USB media, native decoder or physical phone.')
shutil.copyfile(log,fixture/'boot.log');(fixture/'validation.json').write_text(json.dumps(report,indent=2)+'\n');(OUT/'native-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ['sourceSHA256','boot','host']},indent=2));assert passed
