"""Original CE ROM probe of pinned ARM crypto, compared with independent bytes."""
from pathlib import Path
import argparse,hashlib,hmac,json,re,struct,subprocess,sys,time
from cryptography.hazmat.primitives import hashes,serialization
from cryptography.hazmat.primitives.asymmetric import ed25519,x25519
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305
from cryptography.hazmat.primitives.kdf.hkdf import HKDF
args=argparse.ArgumentParser();args.add_argument('--isolated-host',action='store_true');args=args.parse_args()
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;TOOLS=ROOT/'analysis/emulator-tools';OUT=HERE/'build/crypto-tests'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
meta_path=HERE/'build/crypto/build.json';meta=json.loads(meta_path.read_text());assert meta['passed'];pins=dict(meta['sourceSHA256']);archive=Path(meta['archive']);assert sha(archive)==meta['archiveSHA256']
arm_path=OUT/'validation.json';arm=json.loads(arm_path.read_text());assert arm['passed'] and arm['compiledARM'];pins.update(arm['sourceSHA256'])
for p in [meta_path,arm_path,archive,HERE/'tests/ce-crypto-native.c',Path(__file__)]:pins[str(p.relative_to(ROOT))]=sha(p)
for name,digest in pins.items():assert sha(ROOT/name)==digest,name
fixture=ROOT/'analysis/prototypes/usb-startup'/('crypto-'+str(time.time_ns()));share=fixture/'share';share.mkdir(parents=True)
source=(HERE/'tests/ce-crypto-native.c').read_text().replace('#include "crypto.h"',(HERE/'crypto.h').read_text());(fixture/'collector.c').write_text(source)
template=ROOT/'usb-sky-menu/source-local/base/build-exe.py';pins[str(template.relative_to(ROOT))]=sha(template);builder=template.read_text()
builder=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',builder,flags=re.M);builder=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({share.as_posix()!r})',builder,flags=re.M)
builder=builder.replace("exe=OUT/'AzeraCollector.exe'","exe=OUT/'AzeraUsbStartupProbe.exe'").replace('.data : { *(.data*) }','.data : { LONG(0); *(.data*) }')
assert "'imports.o','-target'" in builder;builder=builder.replace("'imports.o','-target'","'imports.o',"+repr(str(archive))+",'-target'")
(fixture/'build.py').write_text(builder);subprocess.run([sys.executable,str(fixture/'build.py')],check=True,stdout=subprocess.DEVNULL)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'));import pefile
probe=share/'AzeraUsbStartupProbe.exe';pe=pefile.PE(str(probe));available={s.name for s in pefile.PE(str(ROOT/'analysis/firmware/os-extracted/fs/Windows/coredll.dll')).DIRECTORY_ENTRY_EXPORT.symbols if s.name}
assert all(d.dll.lower()==b'coredll.dll' and all(i.name in available for i in d.imports) for d in pe.DIRECTORY_ENTRY_IMPORT)
pins[str(probe.relative_to(ROOT))]=sha(probe);(share/'AZERA-CRYPTO-EMULATOR-ONLY.marker').write_text('Deterministic test keys, native CPU probe only.\n')
key=bytes(range(1,33));peer=bytes(range(100,132));nonce=bytes(range(12));message=b'Azera pairing primitive native CE test';ad=b'control';salt=b'Pair-Verify-Encrypt-Salt';info=b'Pair-Verify-Encrypt-Info'
ed=ed25519.Ed25519PrivateKey.from_private_bytes(key);x=x25519.X25519PrivateKey.from_private_bytes(key)
pub=lambda p:p.public_key().public_bytes(serialization.Encoding.Raw,serialization.PublicFormat.Raw)
expected=b''.join([hashlib.sha512(message).digest(),hmac.digest(key,message,'sha512'),HKDF(hashes.SHA512(),32,salt,info).derive(key),pub(x),x.exchange(x25519.X25519PublicKey.from_public_bytes(peer)),pub(ed),ed.sign(message),ChaCha20Poly1305(key).encrypt(nonce,message,ad),message])
(share/'crypto-expected.bin').write_bytes(expected);pins[str((share/'crypto-expected.bin').relative_to(ROOT))]=sha(share/'crypto-expected.bin')
sys.path.insert(0,str(TOOLS));import test_azera_boot as boot
sys.path.insert(0,str(ROOT/'usb-sky-menu/source-replacement'));import native_host
host=native_host.prepare(boot,'crypto-native-host')
for p in [Path(native_host.__file__),Path(boot.__file__),ROOT/'analysis/firmware/original-os.nb0',boot.HOST/'cerf.exe']:pins[str(p.relative_to(ROOT))]=sha(p)
result=boot.run(tag='crypto',guest_additions=True,application=False,seconds=120,usb_startup_test_root=share,usb_startup_positive_control=True,private_completion_marker=(share/'crypto-result.txt','native crypto complete'))
raw=(share/'crypto-info.bin').read_bytes() if (share/'crypto-info.bin').exists() else b'';values=list(struct.unpack('<32I',raw)) if len(raw)==128 else []
lines=(TOOLS/'azera-crypto-boot.log').read_text(errors='replace').splitlines();start=next((i for i,s in enumerate(lines) if 'Azera legacy autorun queued entry=0' in s),None);exceptions=[s for s in lines[start:] if "Exception '" in s] if start is not None else ['Missing dispatch boundary']
actual=(share/'crypto-output.bin').read_bytes() if (share/'crypto-output.bin').exists() else b'';stable=all(sha(ROOT/name)==digest for name,digest in pins.items())
passed=values[:2]==[0x43525a41,1] and values[2:12]==[0]*10 and values[12:20]==[1]*8 and values[20:22]==[len(expected),1] and not any(values[22:]) and actual==expected and stable and not exceptions and result['stoppedOnPrivateCompletion'] and not result['fatalReported']
report=dict(passed=passed,run=str(fixture),results=values,sourceSHA256=pins,stableBytesVerified=stable,postDispatchExceptions=exceptions,boot=result,host=host,originalROMImportsVerified=True,probeBytes=probe.stat().st_size,expectedBytes=len(expected),capturedOutputSHA256=sha(share/'crypto-output.bin') if actual else None,independentReferenceBytesMatched=actual==expected,backendSourcesUnmodified=True,CeGenRandomCallsSucceeded=bool(values and values[15:19]==[1]*4),entropyQualityProven=False,deterministicFixtureKeysOnly=True,pairingVerified=False,normalAppIntegrated=False,physicalPhoneTested=False)
(OUT/'native-validation.json').write_text(json.dumps(report,indent=2)+'\n');(fixture/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ['sourceSHA256','boot','host']},indent=2));assert passed
