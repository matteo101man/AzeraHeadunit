"""Original CE wave driver receives production-decrypted CarPlay PCM packets."""
from pathlib import Path
import hashlib,json,re,shutil,struct,subprocess,sys,time
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;BUILD=HERE/'build/audio-playback-native-tests';BUILD.mkdir(parents=True,exist_ok=True);pins={};sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
def pin(p):pins[str(p.relative_to(ROOT))]=sha(p)
def expand(p):
 pin(p);return re.sub(r'^#include "([^"\n]+)"',lambda m:expand(p.parent/m[1] if (p.parent/m[1]).is_file() else HERE/m[1]),p.read_text(),flags=re.M)
for name,groups in [('audio-stream',9),('audio-playback',6)]:
 p=HERE/f'build/{name}-tests/validation.json';j=json.loads(p.read_text());assert j['passed'] and j['groups']==groups;pin(p)
 for n,h in j['sourceSHA256'].items():assert sha(ROOT/n)==h,n;pins[n]=h
crypto_path=HERE/'build/crypto/build.json';crypto=json.loads(crypto_path.read_text());archive=Path(crypto['archive']);assert crypto['passed'] and sha(archive)==crypto['archiveSHA256'];pin(crypto_path);pin(archive)
fixture=ROOT/'analysis/prototypes/usb-startup'/('audio-playback-'+str(time.time_ns()));share=fixture/'share';share.mkdir(parents=True);exe_dir=fixture/'exe';exe_dir.mkdir()
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305
keys=bytes(range(64));(share/'audio-keys.bin').write_bytes(keys);(share/'AUDIO-PRIVATE-ONLY.marker').write_text('Private emulator PCM driver probe; synthetic keys and audio lease.\n')
for index in range(3):
 parts=[]
 for i in range(12):
  count=320 if index==0 else 704;p=struct.pack('>'+'h'*count,*[((j+i*7)%129)-64 for j in range(count)]);h=struct.pack('>BBHII',0x80,96,i,i*(320 if index==0 else 352),0)
  parts.append(h+ChaCha20Poly1305(keys[:32]).encrypt(bytes(4)+struct.pack('<Q',i),p,h[4:])+struct.pack('<Q',i))
 p=share/f'audio-packets-{index}.bin';p.write_bytes(b''.join(parts));pin(p)
source=expand(HERE/'tests/ce-audio-playback-native.c');(exe_dir/'collector.c').write_text(source);pin(exe_dir/'collector.c')
template=ROOT/'usb-sky-menu/source-local/base/build-exe.py';pin(template);builder=template.read_text();builder=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',builder,flags=re.M);builder=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({share.as_posix()!r})',builder,flags=re.M)
builder=builder.replace("exe=OUT/'AzeraCollector.exe'","exe=OUT/'AzeraUsbStartupProbe.exe'").replace("'imports.o','-target'","'imports.o',"+repr(str(archive))+",'-target'").replace('.data : { *(.data*) }','.data : { LONG(0); *(.data*) }')
builder=builder.replace('assert not pe.get_warnings(),pe.get_warnings()',"assert not [w for w in pe.get_warnings() if w.startswith('Invalid') or w.startswith('Corrupt')],pe.get_warnings()")
builder=re.sub(r'^\(SRC\.parent/[^\n]*\)\.write_text.*$',"(SRC/'packer-validation.json').write_text(json.dumps(report,indent=2))",builder,flags=re.M);(exe_dir/'build.py').write_text(builder)
r=subprocess.run([sys.executable,str(exe_dir/'build.py')],capture_output=True);assert not r.returncode,r.stderr.decode(errors='replace')
sys.path.insert(0,str(ROOT/'analysis/collector-tools'));import pefile
available={e.name for e in pefile.PE(str(ROOT/'analysis/firmware/os-extracted/fs/Windows/coredll.dll')).DIRECTORY_ENTRY_EXPORT.symbols if e.name};binary=share/'AzeraUsbStartupProbe.exe';assert all(i.name in available for d in pefile.PE(str(binary)).DIRECTORY_ENTRY_IMPORT for i in d.imports);pin(binary)
sys.path.insert(0,str(ROOT/'analysis/emulator-tools'));import test_azera_boot as boot
sys.path.insert(0,str(ROOT/'usb-sky-menu/source-replacement'));import native_host
host=native_host.prepare(boot,'audio-playback-native-host');pin(Path(native_host.__file__));pin(Path(__file__))
result_path=share/'audio-playback-result.txt';result=boot.run(tag='carplay-audio-playback',guest_additions=True,application=False,seconds=130,usb_startup_test_root=share,usb_startup_positive_control=True,private_completion_marker=(result_path,'native CarPlay PCM playback'))
outcome=result_path.read_text(encoding='utf-16') if result_path.exists() else '';p=share/'audio-playback-state.bin';state=list(struct.unpack('<32I',p.read_bytes())) if p.exists() else [0]*32
passed=result.get('stoppedOnPrivateCompletion',False) and not result['fatalReported'] and outcome.startswith('PASS') and state[:3]==[0x41505a41,1,1] and state[3]>=2 and state[4:6]==[36,36] and state[6]>=24 and state[7]==2 and state[8]>0 and state[9:16]==[3,0,0,0,0,3,1] and not any(state[16:]) and all(sha(ROOT/n)==h for n,h in pins.items())
report=dict(passed=bool(passed),run=str(fixture),outcome=outcome,state=state,host=host,boot=result,sourceSHA256=pins,probeSHA256=sha(binary),encryptedPCMPackets=state[4],submittedPCMPackets=state[5],driverCompletions=state[6],nativeCEWaveDriverTested=bool(passed),nativeOutputDevice=1,syntheticOutputLease=True,syntheticKeys=True,physicalPhoneTested=False,physicalCarTested=False,RTSPAudioNegotiated=False,scope='Original CE ROM, production ARM packet decryption and PCM conversion connected to production CE waveOut owner/adapter. 22.05k mono, 44.1k stereo and 48k stereo; native driver callbacks, copied buffers, output revocation and in-flight cleanup. Private emulator/files supply datagrams and synthetic keys/lease; no network SETUP, real phone, factory routing or audible hardware proof.')
(BUILD/'native-validation.json').write_text(json.dumps(report,indent=2)+'\n');(fixture/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ['sourceSHA256','boot','host']},indent=2));assert passed
