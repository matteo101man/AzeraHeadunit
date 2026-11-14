"""Original CE ROM SRP-3072 server against an independently generated phone."""
from pathlib import Path
import hashlib,json,re,struct,subprocess,sys,time
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;OUT=HERE/'build/srp-tests';TOOLS=ROOT/'analysis/emulator-tools'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
arm_path=OUT/'validation.json';arm=json.loads(arm_path.read_text());assert arm['passed'] and arm['compiledARM'];pins=dict(arm['sourceSHA256']);archives=[HERE/'build/srp/libazera-srp.a',HERE/'build/crypto/libazera-crypto.a']
for name,digest in pins.items():assert sha(ROOT/name)==digest,name
fixture=ROOT/'analysis/prototypes/usb-startup'/('srp-'+str(time.time_ns()));share=fixture/'share';share.mkdir(parents=True)
def expand(p):return re.sub(r'^#include "([^"\n]+)"',lambda m:expand(p.parent/m[1] if (p.parent/m[1]).exists() else HERE/m[1]),p.read_text(),flags=re.M)
(fixture/'collector.c').write_text(expand(HERE/'tests/ce-srp-native.c'))
template=ROOT/'usb-sky-menu/source-local/base/build-exe.py';builder=template.read_text();builder=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',builder,flags=re.M);builder=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({share.as_posix()!r})',builder,flags=re.M)
builder=builder.replace("exe=OUT/'AzeraCollector.exe'","exe=OUT/'AzeraUsbStartupProbe.exe'").replace('.data : { *(.data*) }','.data : { LONG(0); *(.data*) }');assert "'imports.o','-target'" in builder;builder=builder.replace("'imports.o','-target'","'imports.o',"+','.join(repr(str(a)) for a in archives)+",'-target'")
(fixture/'build.py').write_text(builder);subprocess.run([sys.executable,str(fixture/'build.py')],check=True,stdout=subprocess.DEVNULL)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'));import pefile
probe=share/'AzeraUsbStartupProbe.exe';pe=pefile.PE(str(probe));available={s.name for s in pefile.PE(str(ROOT/'analysis/firmware/os-extracted/fs/Windows/coredll.dll')).DIRECTORY_ENTRY_EXPORT.symbols if s.name};assert all(d.dll.lower()==b'coredll.dll' and all(i.name in available for i in d.imports) for d in pe.DIRECTORY_ENTRY_IMPORT)
rp=ROOT/'analysis/carplay-research/projection-reference/native/crates/livi-cp/src/srp.rs';hex_n=''.join(re.findall(r'[0-9A-F]{20,}',rp.read_text().split('const N_BYTES')[0]));N=int(hex_n,16);assert N.bit_length()==3072
H=lambda *p:hashlib.sha512(b''.join(p)).digest();integer=lambda p:int.from_bytes(p,'big');minimal=lambda n:n.to_bytes(max(1,(n.bit_length()+7)//8),'big');pad=lambda n:n.to_bytes(384,'big');g=5;k=integer(H(pad(N),pad(g)))
salt=bytes(range(16));b=integer(bytes(range(1,33)));a=integer(b'\x42'*32);username=b'Pair-Setup';password=b'3939';x=integer(H(salt,H(username,b':',password)));v=pow(g,x,N);B=(k*v+pow(g,b,N))%N;A=pow(g,a,N);u=integer(H(pad(A),pad(B)));S=pow((B-k*pow(g,x,N))%N,a+u*x,N);key=H(minimal(S));xor=bytes(x^y for x,y in zip(H(pad(N)),H(minimal(g))));proof=H(xor,H(username),salt,pad(A),pad(B),key);server=H(pad(A),proof,key)
expected=pad(B)+key+server;fixtures={'srp-client.bin':pad(A),'srp-proof.bin':proof,'srp-output.expected':expected}
for name,p in fixtures.items():(share/name).write_bytes(p)
(share/'AZERA-SRP-EMULATOR-ONLY.marker').write_text('Deterministic SRP arithmetic fixture only. No real phone.\n')
for p in [arm_path,HERE/'tests/ce-srp-native.c',Path(__file__),template,probe,*[share/n for n in fixtures]]:pins[str(p.relative_to(ROOT))]=sha(p)
sys.path.insert(0,str(TOOLS));import test_azera_boot as boot
sys.path.insert(0,str(ROOT/'usb-sky-menu/source-replacement'));import native_host
host=native_host.prepare(boot,'srp-native-host')
for p in [Path(native_host.__file__),Path(boot.__file__),ROOT/'analysis/firmware/original-os.nb0',boot.HOST/'cerf.exe']:pins[str(p.relative_to(ROOT))]=sha(p)
started=time.monotonic();result=boot.run(tag='srp',guest_additions=True,application=False,seconds=180,usb_startup_test_root=share,usb_startup_positive_control=True,private_completion_marker=(share/'srp-result.txt','native SRP complete'))
raw=(share/'srp-info.bin').read_bytes() if (share/'srp-info.bin').exists() else b'';values=list(struct.unpack('<32I',raw)) if len(raw)==128 else []
actual=(share/'srp-output.bin').read_bytes() if (share/'srp-output.bin').exists() else b'';lines=(TOOLS/'azera-srp-boot.log').read_text(errors='replace').splitlines();start=next((i for i,s in enumerate(lines) if 'Azera legacy autorun queued entry=0' in s),None);exceptions=[s for s in lines[start:] if "Exception '" in s] if start is not None else ['Missing dispatch boundary'];stable=all(sha(ROOT/n)==h for n,h in pins.items())
passed=values[:3]==[0x52535a41,1,0] and values[3:5]==[1,0] and values[5:10]==[1]*5 and values[10]>0 and values[11]>0 and values[12:14]==[arm['contextBytes'],1] and not any(values[14:]) and actual==expected and stable and not exceptions and result['stoppedOnPrivateCompletion'] and not result['fatalReported'] and result['romSha256']==result['originalROMSha256']
report=dict(passed=passed,run=str(fixture),results=values,sourceSHA256=pins,stableBytesVerified=stable,postDispatchExceptions=exceptions,boot=result,host=host,originalROMImportsVerified=True,probeBytes=probe.stat().st_size,independentOutputMatched=actual==expected,independentOutputBytes=512,nativeSRPVerified=True,nativeSecretRetirementVerified=True,emulatedBeginGuestMilliseconds=values[10] if values else None,emulatedVerifyGuestMilliseconds=values[11] if values else None,emulatorRunWallSeconds=round(time.monotonic()-started,3),physicalPerformanceMeasured=False,constantTimeTargetProven=False,realCredentialsUsed=False,pairSetupTLVImplemented=False,physicalPhoneTested=False,scope='SRP arithmetic only on original unmodified CE ROM: challenge, client proof, session key and server proof match independent Python; premature/repeated key claim refused and secrets erased. Deterministic fixture entropy. Guest ticks/emulator wall time are not physical headunit latency. No enrollment TLV, storage, RTSP or USB integration.')
(OUT/'native-validation.json').write_text(json.dumps(report,indent=2)+'\n');(fixture/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ['sourceSHA256','boot','host']},indent=2));assert passed
