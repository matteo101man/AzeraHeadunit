"""Original-ROM pair-verify and encrypted records against independent PC fixtures."""
from pathlib import Path
import hashlib,json,re,struct,subprocess,sys,time
from cryptography.hazmat.primitives import hashes,serialization
from cryptography.hazmat.primitives.asymmetric import ed25519,x25519
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305
from cryptography.hazmat.primitives.kdf.hkdf import HKDF
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;OUT=HERE/'build/control-cipher-tests';TOOLS=ROOT/'analysis/emulator-tools'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
arm_path=OUT/'validation.json';arm=json.loads(arm_path.read_text());assert arm['passed'] and arm['compiledARM'];pins=dict(arm['sourceSHA256']);archive=HERE/'build/crypto/libazera-crypto.a'
for name,digest in pins.items():assert sha(ROOT/name)==digest,name
fixture=ROOT/'analysis/prototypes/usb-startup'/('control-cipher-'+str(time.time_ns()));share=fixture/'share';share.mkdir(parents=True)
def expand(p):return re.sub(r'^#include "([^"\n]+)"',lambda m:expand(p.parent/m[1] if (p.parent/m[1]).exists() else HERE/m[1]),p.read_text(),flags=re.M)
(fixture/'collector.c').write_text(expand(HERE/'tests/ce-control-cipher-native.c'))
template=ROOT/'usb-sky-menu/source-local/base/build-exe.py';builder=template.read_text();builder=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',builder,flags=re.M);builder=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({share.as_posix()!r})',builder,flags=re.M)
builder=builder.replace("exe=OUT/'AzeraCollector.exe'","exe=OUT/'AzeraUsbStartupProbe.exe'").replace('.data : { *(.data*) }','.data : { LONG(0); *(.data*) }');assert "'imports.o','-target'" in builder;builder=builder.replace("'imports.o','-target'","'imports.o',"+repr(str(archive))+",'-target'")
(fixture/'build.py').write_text(builder);subprocess.run([sys.executable,str(fixture/'build.py')],check=True,stdout=subprocess.DEVNULL)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'));import pefile
pe=pefile.PE(str(share/'AzeraUsbStartupProbe.exe'));available={s.name for s in pefile.PE(str(ROOT/'analysis/firmware/os-extracted/fs/Windows/coredll.dll')).DIRECTORY_ENTRY_EXPORT.symbols if s.name};assert all(d.dll.lower()==b'coredll.dll' and all(i.name in available for i in d.imports) for d in pe.DIRECTORY_ENTRY_IMPORT)
public=lambda k:k.public_key().public_bytes(serialization.Encoding.Raw,serialization.PublicFormat.Raw)
tlv=lambda fields:b''.join(bytes([k,len(v)])+v for k,v in fields)
phone=ed25519.Ed25519PrivateKey.from_private_bytes(bytes(range(33,65)));client=x25519.X25519PrivateKey.from_private_bytes(bytes(range(101,133)));own=x25519.X25519PrivateKey.from_private_bytes(bytes(range(71,103)));identity=ed25519.Ed25519PrivateKey.from_private_bytes(bytes(range(1,33)));shared=client.exchange(own.public_key());hkdf=lambda salt,info:HKDF(hashes.SHA512(),32,salt,info).derive(shared);key=hkdf(b'Pair-Verify-Encrypt-Salt',b'Pair-Verify-Encrypt-Info')
sub=tlv([(1,b'AZERA-CIPHER'),(10,identity.sign(public(own)+b'AZERA-CIPHER'+public(client)))]);m2=tlv([(6,b'\2'),(3,public(own)),(5,ChaCha20Poly1305(key).encrypt(b'\0'*4+b'PV-Msg02',sub,b''))]);signature=phone.sign(public(client)+b'phone'+public(own));m3=tlv([(6,b'\3'),(5,ChaCha20Poly1305(key).encrypt(b'\0'*4+b'PV-Msg03',tlv([(1,b'phone'),(10,signature)]),b''))])
read=hkdf(b'Control-Salt',b'Control-Write-Encryption-Key');write=hkdf(b'Control-Salt',b'Control-Read-Encryption-Key')
def record(key,p,counter):head=struct.pack('<H',len(p));return head+ChaCha20Poly1305(key).encrypt(b'\0'*4+struct.pack('<Q',counter),p,head)
payloads=[b'',b'OPTIONS * RTSP/1.0\r\nCSeq: 1\r\n\r\n',bytes((i*13+7)&255 for i in range(16385)),bytes((i*37+11)&255 for i in range(65535))]
incoming=b''.join(record(read,p,i) for i,p in enumerate(payloads));outgoing=b'';counter=0
for p in payloads:
 for at in range(0,max(1,len(p)),16384):outgoing+=record(write,p[at:at+16384],counter);counter+=1
fixtures={'controller-key.bin':public(phone),'pair-M1.bin':tlv([(6,b'\1'),(3,public(client))]),'pair-M3.bin':m3,'pair-M2.expected':m2,'pair-M4.expected':b'\6\1\4','cipher-input.bin':incoming,'cipher-output.expected':outgoing}
for name,p in fixtures.items():(share/name).write_bytes(p)
(share/'AZERA-CIPHER-EMULATOR-ONLY.marker').write_text('Deterministic keys, CPU/file fixture only, no physical phone.\n')
for p in [arm_path,HERE/'tests/ce-control-cipher-native.c',Path(__file__),template,share/'AzeraUsbStartupProbe.exe',ROOT/'analysis/firmware/original-os.nb0',*[share/n for n in fixtures]]:pins[str(p.relative_to(ROOT))]=sha(p)
sys.path.insert(0,str(TOOLS));import test_azera_boot as boot
sys.path.insert(0,str(ROOT/'usb-sky-menu/source-replacement'));import native_host
host=native_host.prepare(boot,'cipher-native-host')
result=boot.run(tag='control-cipher',guest_additions=True,application=False,seconds=150,usb_startup_test_root=share,usb_startup_positive_control=True,private_completion_marker=(share/'cipher-result.txt','encrypted control complete'))
raw=(share/'cipher-info.bin').read_bytes() if (share/'cipher-info.bin').exists() else b'';values=list(struct.unpack('<32I',raw)) if len(raw)==128 else []
matches=all((share/n).is_file() and (share/n).read_bytes()==p for n,p in {'pair-M2.out':m2,'pair-M4.out':b'\6\1\4','cipher-output.bin':outgoing}.items());lines=(TOOLS/'azera-control-cipher-boot.log').read_text(errors='replace').splitlines();start=next((i for i,s in enumerate(lines) if 'Azera legacy autorun queued entry=0' in s),None);exceptions=[s for s in lines[start:] if "Exception '" in s] if start is not None else ['No dispatch boundary'];stable=all(sha(ROOT/n)==h for n,h in pins.items())
passed=values[:2]==[0x45435a41,1] and values[2:9]==[1]*7 and values[9:12]==[4,sum(map(len,payloads)),65535] and values[12]>0 and values[13]==counter and values[14:19]==[1]*5 and not any(values[19:]) and matches and stable and not exceptions and result['stoppedOnPrivateCompletion'] and not result['fatalReported']
report=dict(passed=passed,run=str(fixture),results=values,sourceSHA256=pins,stableBytesVerified=stable,postDispatchExceptions=exceptions,boot=result,host=host,originalROMImportsVerified=True,nativePairVerifyAndCipherHandoff=True,independentExpectedBytesMatched=matches,inputRecords=4,outputRecords=counter,plaintextBytes=sum(map(len,payloads)),maximumIncomingPayload=65535,outputBytes=len(outgoing),realCredentialsUsed=False,fixtureEntropyAndLookupOnly=True,RTSPTransportIntegrated=False,nativeUSBEncryptedControlTested=False,physicalPhoneTested=False,scope='Original-ROM CE pair-verify plus encrypted record stream against independent Python PC file fixtures. Exact M2/M4, gated cipher handoff, fragmented/pipelined input, empty and 65535-byte records, 16KiB output chunks, partial output acknowledgement and secret erasure. CPU/files only; no TCP/USB projection session.')
(OUT/'native-validation.json').write_text(json.dumps(report,indent=2)+'\n');(fixture/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ['sourceSHA256','boot','host']},indent=2));assert passed
