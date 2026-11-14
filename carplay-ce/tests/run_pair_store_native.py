"""Original CE ROM store persistence and independent pair verification."""
from pathlib import Path
import hashlib,json,re,struct,subprocess,sys,time,uuid
from cryptography.hazmat.primitives import hashes,serialization
from cryptography.hazmat.primitives.asymmetric import ed25519,x25519
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305
from cryptography.hazmat.primitives.kdf.hkdf import HKDF
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;OUT=HERE/'build/pair-store-tests';TOOLS=ROOT/'analysis/emulator-tools'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
arm_path=OUT/'validation.json';arm=json.loads(arm_path.read_text());assert arm['passed'] and arm['compiledARM'];pins=dict(arm['sourceSHA256']);archive=HERE/'build/crypto/libazera-crypto.a'
for name,digest in pins.items():assert sha(ROOT/name)==digest,name
fixture=ROOT/'analysis/prototypes/usb-startup'/('pair-store-'+str(time.time_ns()));share=fixture/'share';share.mkdir(parents=True)
def expand(p):return re.sub(r'^#include "([^"\n]+)"',lambda m:expand(p.parent/m[1] if (p.parent/m[1]).exists() else HERE/m[1]),p.read_text(),flags=re.M)
(fixture/'collector.c').write_text(expand(HERE/'tests/ce-pair-store-native.c'))
template=ROOT/'usb-sky-menu/source-local/base/build-exe.py';builder=template.read_text();builder=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',builder,flags=re.M);builder=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({share.as_posix()!r})',builder,flags=re.M)
builder=builder.replace("exe=OUT/'AzeraCollector.exe'","exe=OUT/'AzeraUsbStartupProbe.exe'").replace('.data : { *(.data*) }','.data : { LONG(0); *(.data*) }');assert "'imports.o','-target'" in builder;builder=builder.replace("'imports.o','-target'","'imports.o',"+repr(str(archive))+",'-target'")
(fixture/'build.py').write_text(builder);subprocess.run([sys.executable,str(fixture/'build.py')],check=True,stdout=subprocess.DEVNULL)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'));import pefile
probe=share/'AzeraUsbStartupProbe.exe';pe=pefile.PE(str(probe));available={s.name for s in pefile.PE(str(ROOT/'analysis/firmware/os-extracted/fs/Windows/coredll.dll')).DIRECTORY_ENTRY_EXPORT.symbols if s.name};assert all(d.dll.lower()==b'coredll.dll' and all(i.name in available for i in d.imports) for d in pe.DIRECTORY_ENTRY_IMPORT)
public=lambda k:k.public_key().public_bytes(serialization.Encoding.Raw,serialization.PublicFormat.Raw)
entropy=bytes(range(1,49));identifier=bytearray(entropy[32:]);identifier[6]=(identifier[6]&15)|64;identifier[8]=(identifier[8]&63)|128;identity=str(uuid.UUID(bytes=bytes(identifier))).encode()
phone=ed25519.Ed25519PrivateKey.from_private_bytes(bytes(range(33,65)));client=x25519.X25519PrivateKey.from_private_bytes(bytes(range(101,133)));own=x25519.X25519PrivateKey.from_private_bytes(bytes(range(71,103)));accessory=ed25519.Ed25519PrivateKey.from_private_bytes(entropy[:32]);shared=client.exchange(own.public_key());hkdf=lambda salt,info:HKDF(hashes.SHA512(),32,salt,info).derive(shared);key=hkdf(b'Pair-Verify-Encrypt-Salt',b'Pair-Verify-Encrypt-Info')
tlv=lambda fields:b''.join(bytes([k,len(v)])+v for k,v in fields)
sub=tlv([(1,identity),(10,accessory.sign(public(own)+identity+public(client)))]);m2=tlv([(6,b'\2'),(3,public(own)),(5,ChaCha20Poly1305(key).encrypt(b'\0'*4+b'PV-Msg02',sub,b''))]);signature=phone.sign(public(client)+b'phone'+public(own));m3=tlv([(6,b'\3'),(5,ChaCha20Poly1305(key).encrypt(b'\0'*4+b'PV-Msg03',tlv([(1,b'phone'),(10,signature)]),b''))])
fixtures={'controller-key.bin':public(phone),'pair-M1.bin':tlv([(6,b'\1'),(3,public(client))]),'pair-M3.bin':m3,'pair-M2.expected':m2,'pair-M4.expected':b'\6\1\4','pair-read.expected':hkdf(b'Control-Salt',b'Control-Write-Encryption-Key'),'pair-write.expected':hkdf(b'Control-Salt',b'Control-Read-Encryption-Key')}
def expected_slot(generation,count):
 p=bytearray(1280);p[:8]=b'AZCPDB01';struct.pack_into('<4I',p,8,1,generation,count,len(identity));p[24:24+len(identity)]=identity;p[120:152]=entropy[:32]
 if count:struct.pack_into('<I',p,152,5);p[156:161]=b'phone';p[252:284]=public(phone)
 p[1216:]=hashlib.sha512(p[:1216]).digest();return bytes(p)
fixtures['carplay-a.expected']=expected_slot(3,0);fixtures['carplay-b.expected']=expected_slot(4,1)
for name,p in fixtures.items():(share/name).write_bytes(p)
(share/'AZERA-STORE-EMULATOR-ONLY.marker').write_text('Deterministic fixture identity/controller; never real phone credentials.\n')
for p in [arm_path,HERE/'tests/ce-pair-store-native.c',Path(__file__),template,probe,*[share/n for n in fixtures]]:pins[str(p.relative_to(ROOT))]=sha(p)
sys.path.insert(0,str(TOOLS));import test_azera_boot as boot
sys.path.insert(0,str(ROOT/'usb-sky-menu/source-replacement'));import native_host
host=native_host.prepare(boot,'pair-store-native-host')
for p in [Path(native_host.__file__),Path(boot.__file__),ROOT/'analysis/firmware/original-os.nb0',boot.HOST/'cerf.exe']:pins[str(p.relative_to(ROOT))]=sha(p)
result=boot.run(tag='pair-store',guest_additions=True,application=False,seconds=150,usb_startup_test_root=share,usb_startup_positive_control=True,private_completion_marker=(share/'store-result.txt','pair store complete'))
raw=(share/'store-info.bin').read_bytes() if (share/'store-info.bin').exists() else b'';values=list(struct.unpack('<32I',raw)) if len(raw)==128 else []
pairs=[('pair-M2.out','pair-M2.expected'),('pair-M4.out','pair-M4.expected'),('pair-read.out','pair-read.expected'),('pair-write.out','pair-write.expected'),('carplay-a.db','carplay-a.expected'),('carplay-b.db','carplay-b.expected')]
matches=all((share/a).is_file() and (share/a).read_bytes()==(share/b).read_bytes() for a,b in pairs);lines=(TOOLS/'azera-pair-store-boot.log').read_text(errors='replace').splitlines();start=next((i for i,s in enumerate(lines) if 'Azera legacy autorun queued entry=0' in s),None);exceptions=[s for s in lines[start:] if "Exception '" in s] if start is not None else ['Missing dispatch boundary'];stable=all(sha(ROOT/n)==h for n,h in pins.items())
passed=values[:2]==[0x53505a41,1] and values[2:19]==[1]*17 and values[19:21]==[arm['contextBytes'],1280] and not any(values[21:]) and matches and stable and not exceptions and result['stoppedOnPrivateCompletion'] and not result['fatalReported'] and result['romSha256']==result['originalROMSha256']
report=dict(passed=passed,run=str(fixture),results=values,sourceSHA256=pins,stableBytesVerified=stable,postDispatchExceptions=exceptions,boot=result,host=host,originalROMImportsVerified=True,probeBytes=probe.stat().st_size,independentFilesMatched=matches,expectedComparisons=len(pairs),persistedGenerations=[3,4],nativeStoreReloadTested=True,nativePairVerifyAfterReloadTested=True,nativeRevocationAfterReloadTested=True,nativeCorruptionRefusalTested=True,explicitFixtureRestorationOnly=True,CeGenRandomCalls=2,entropyQualityProven=False,realCredentialsUsed=False,secureStorageAtRest=False,normalAppIntegrated=False,physicalPhoneTested=False,powerLossTested=False,scope='Original unmodified CE ROM file storage/reload, paired-controller revocation, corruption refusal without reprovisioning, explicit test-only restoration, actual pair verification and secret retirement. Deterministic fixture identity/ephemeral keys; separate CeGenRandom reachability calls discarded. No physical power-loss, production private storage selection, real phone enrollment or full CarPlay session.')
(OUT/'native-validation.json').write_text(json.dumps(report,indent=2)+'\n');(fixture/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ['sourceSHA256','boot','host']},indent=2));assert passed
