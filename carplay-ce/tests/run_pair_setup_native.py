"""Original CE ROM M1..M6 persistence followed by pair verification, file peer."""
from pathlib import Path
import hashlib,json,re,struct,subprocess,sys,time
from pair_setup_vectors import vectors,tlv,public,hkdf
from cryptography.hazmat.primitives.asymmetric import x25519,ed25519
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;OUT=HERE/'build/pair-setup-tests';TOOLS=ROOT/'analysis/emulator-tools'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
arm_path=OUT/'validation.json';arm=json.loads(arm_path.read_text());assert arm['passed'] and arm['compiledARM'];pins=dict(arm['sourceSHA256']);archives=[HERE/'build/srp/libazera-srp.a',HERE/'build/crypto/libazera-crypto.a']
for name,digest in pins.items():assert sha(ROOT/name)==digest,name
fixture=ROOT/'analysis/prototypes/usb-startup'/('pair-setup-'+str(time.time_ns()));share=fixture/'share';share.mkdir(parents=True)
def expand(p):return re.sub(r'^#include "([^"\n]+)"',lambda m:expand(p.parent/m[1] if (p.parent/m[1]).exists() else HERE/m[1]),p.read_text(),flags=re.M)
(fixture/'collector.c').write_text(expand(HERE/'tests/ce-pair-setup-native.c'))
template=ROOT/'usb-sky-menu/source-local/base/build-exe.py';builder=template.read_text();builder=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',builder,flags=re.M);builder=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({share.as_posix()!r})',builder,flags=re.M)
builder=builder.replace("exe=OUT/'AzeraCollector.exe'","exe=OUT/'AzeraUsbStartupProbe.exe'").replace('.data : { *(.data*) }','.data : { LONG(0); *(.data*) }');assert "'imports.o','-target'" in builder;builder=builder.replace("'imports.o','-target'","'imports.o',"+','.join(repr(str(a)) for a in archives)+",'-target'")
(fixture/'build.py').write_text(builder);subprocess.run([sys.executable,str(fixture/'build.py')],check=True,stdout=subprocess.DEVNULL)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'));import pefile
probe=share/'AzeraUsbStartupProbe.exe';pe=pefile.PE(str(probe));available={s.name for s in pefile.PE(str(ROOT/'analysis/firmware/os-extracted/fs/Windows/coredll.dll')).DIRECTORY_ENTRY_EXPORT.symbols if s.name};assert all(d.dll.lower()==b'coredll.dll' and all(i.name in available for i in d.imports) for d in pe.DIRECTORY_ENTRY_IMPORT)
v=vectors();fixtures={**{'setup-'+name+'.bin':v[name] for name in ['M1','M3','M5']},**{'setup-'+name+'.expected':v[name] for name in ['M2','M4','M6']},'setup-key.expected':v['key']}
phone=v['phone'];client=x25519.X25519PrivateKey.from_private_bytes(bytes(range(101,133)));own=x25519.X25519PrivateKey.from_private_bytes(bytes(range(71,103)));accessory=ed25519.Ed25519PrivateKey.from_private_bytes(v['seed']);shared=client.exchange(own.public_key());enc=hkdf(shared,b'Pair-Verify-Encrypt-Salt',b'Pair-Verify-Encrypt-Info')
sub=tlv([(1,v['identifier']),(10,accessory.sign(public(own)+v['identifier']+public(client)))]);pv2=tlv([(6,b'\2'),(3,public(own)),(5,ChaCha20Poly1305(enc).encrypt(b'\0'*4+b'PV-Msg02',sub,b''))]);sig=phone.sign(public(client)+b'phone'+public(own));pv3=tlv([(6,b'\3'),(5,ChaCha20Poly1305(enc).encrypt(b'\0'*4+b'PV-Msg03',tlv([(1,b'phone'),(10,sig)]),b''))])
fixtures.update({'verify-M1.bin':tlv([(6,b'\1'),(3,public(client))]),'verify-M3.bin':pv3,'verify-M2.expected':pv2,'verify-M4.expected':b'\6\1\4','verify-keys.expected':hkdf(shared,b'Control-Salt',b'Control-Write-Encryption-Key')+hkdf(shared,b'Control-Salt',b'Control-Read-Encryption-Key')})
def expected_slot(g,count):
 p=bytearray(1280);p[:8]=b'AZCPDB01';struct.pack_into('<4I',p,8,1,g,count,len(v['identifier']));p[24:24+len(v['identifier'])]=v['identifier'];p[120:152]=v['seed']
 if count:struct.pack_into('<I',p,152,5);p[156:161]=b'phone';p[252:284]=public(phone)
 p[1216:]=hashlib.sha512(p[:1216]).digest();return bytes(p)
fixtures.update({'carplay-a.expected':expected_slot(1,0),'carplay-b.expected':expected_slot(2,1)})
for name,p in fixtures.items():(share/name).write_bytes(p)
(share/'AZERA-ENROLL-EMULATOR-ONLY.marker').write_text('Deterministic standard enrollment fixture; no physical phone or real credentials.\n')
for p in [arm_path,HERE/'tests/ce-pair-setup-native.c',Path(__file__),template,probe,*[share/n for n in fixtures]]:pins[str(p.relative_to(ROOT))]=sha(p)
sys.path.insert(0,str(TOOLS));import test_azera_boot as boot
sys.path.insert(0,str(ROOT/'usb-sky-menu/source-replacement'));import native_host
host=native_host.prepare(boot,'pair-setup-native-host')
for p in [Path(native_host.__file__),Path(boot.__file__),ROOT/'analysis/firmware/original-os.nb0',boot.HOST/'cerf.exe']:pins[str(p.relative_to(ROOT))]=sha(p)
result=boot.run(tag='pair-setup',guest_additions=True,application=False,seconds=180,usb_startup_test_root=share,usb_startup_positive_control=True,private_completion_marker=(share/'setup-result.txt','native enrollment complete'))
raw=(share/'setup-info.bin').read_bytes() if (share/'setup-info.bin').exists() else b'';values=list(struct.unpack('<32I',raw)) if len(raw)==128 else []
pairs=[*[('setup-'+n+'.out','setup-'+n+'.expected') for n in ['M2','M4','M6']],('setup-key.out','setup-key.expected'),('verify-M2.out','verify-M2.expected'),('verify-M4.out','verify-M4.expected'),('verify-keys.out','verify-keys.expected'),('carplay-a.db','carplay-a.expected'),('carplay-b.db','carplay-b.expected')]
matches=all((share/a).is_file() and (share/a).read_bytes()==(share/b).read_bytes() for a,b in pairs);lines=(TOOLS/'azera-pair-setup-boot.log').read_text(errors='replace').splitlines();start=next((i for i,s in enumerate(lines) if 'Azera legacy autorun queued entry=0' in s),None);exceptions=[s for s in lines[start:] if "Exception '" in s] if start is not None else ['Missing dispatch boundary'];stable=all(sha(ROOT/n)==h for n,h in pins.items())
passed=values[:2]==[0x45505a41,1] and values[2:19]==[1]*17 and values[19:21]==[arm['contextBytes'],3776] and not any(values[21:]) and matches and stable and not exceptions and result['stoppedOnPrivateCompletion'] and not result['fatalReported'] and result['romSha256']==result['originalROMSha256']
report=dict(passed=passed,run=str(fixture),results=values,sourceSHA256=pins,stableBytesVerified=stable,postDispatchExceptions=exceptions,boot=result,host=host,originalROMImportsVerified=True,probeBytes=probe.stat().st_size,independentFilesMatched=matches,expectedComparisons=len(pairs),nativeStandardEnrollmentTested=True,nativeDurableControllerSaveTested=True,nativePairVerifyAfterEnrollmentAndReload=True,M6CommitBeforeKeyClaimVerified=True,secretAndHandleRetirementVerified=True,persistedGenerations=[1,2],realCredentialsUsed=False,RTSPIntegrated=False,nativeUSBEnrollmentTested=False,normalAppIntegrated=False,physicalPhoneTested=False,scope='Original unmodified CE ROM M1..M6 standard persistent enrollment with actual CE file save/reload, followed by actual pair verification. Independent pre-boot Python phone bytes, signatures, keys and database slots. Deterministic entropy and CPU/file transport fixture; no RTSP/USB enrollment, MFi4/transient mode or physical phone.')
(OUT/'native-validation.json').write_text(json.dumps(report,indent=2)+'\n');(fixture/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ['sourceSHA256','boot','host']},indent=2));assert passed
