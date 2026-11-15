"""ARM audio SETUP parsing and shared screen/audio key reservations."""
from pathlib import Path
import plistlib,random
parent=Path(__file__).with_name('validate_screen_offer.py');source=parent.read_text().split('shared=bytes(range(32))',1)[0]
source=source.replace("OUT=HERE/'build/screen-offer-tests'","OUT=HERE/'build/audio-offer-tests'")
source=source.replace("HERE/'tests/screen-offer-arm.c'","HERE/'audio-stream.c',HERE/'audio-offer.c',HERE/'tests/audio-offer-arm.c'")
exec(compile(source,str(parent),'exec'))
for p in [parent,HERE/'audio-offer.h',HERE/'audio-stream.h']:
 pins[str(p.relative_to(ROOT))]=sha(p)
reference_path=HERE/'tests/reference/audio-setup-reference.json';reference=json.loads(reference_path.read_text());pins[str(reference_path.relative_to(ROOT))]=sha(reference_path)
for name,item in reference['files'].items():
 p=ROOT/'analysis/carplay-research/audio-reference'/name;assert sha(p)==item['sha256'];pins[str(p.relative_to(ROOT))]=sha(p)
# Execute the original Rust format matcher rather than copying its fallback.
stack=(ROOT/'analysis/carplay-research/audio-reference/native/crates/livi-cp/src/stack.rs').read_text()
matcher=stack[stack.index('fn pcm_format('):stack.index('\n#[derive',stack.index('fn pcm_format('))]
oracle=OUT/'formats.rs';oracle.write_text(matcher+'\nfn main(){for arg in std::env::args().skip(1){let n:u64=arg.parse().unwrap();match pcm_format(n){Some((r,c))=>println!("{} {}",r,c),None=>println!("none")}}}\n')
oracle_exe=OUT/'formats.exe';run(['rustc','-O',oracle,'-o',oracle_exe])
formats={0x10:(16000,1),0x20:(16000,2),0x40:(24000,1),0x80:(24000,2),0x400:(44100,1),0x800:(44100,2),0x4000:(48000,1),0x8000:(48000,2)}
rust=subprocess.run([str(oracle_exe),*[str(f) for f in formats]],capture_output=True,check=True).stdout.decode().splitlines()
assert [tuple(map(int,line.split())) for line in rust]==list(formats.values())
for p in [oracle,oracle_exe]:pins[str(p.relative_to(ROOT))]=sha(p)
call(5);view_size,ledger_size,offer_size=struct.unpack('<3I',raw('meta',12));cases=[]
def state():call(5);return struct.unpack('<5I',raw('meta',20))
def fields():return struct.unpack('<11I',raw('offer',44))
def erased():assert raw('offer',offer_size)==bytes(offer_size) and raw('keys',64)==bytes(64)
def packet(identifier=71,kind=100,fmt=0x800,**extra):
 d=dict(type=kind,audioFormat=fmt,streamConnectionID=identifier);d.update(extra);return plistlib.dumps(dict(streams=[d]),fmt=plistlib.FMT_BINARY,sort_keys=False)
def feed(p,op=0):put('input',p);put('input_bytes',len(p));r=call(op);assert raw('parsed',view_size)==bytes(view_size);return r
def offer(identifier=71,kind=100,fmt=0x800,op=0,**extra):return feed(packet(identifier,kind,fmt,**extra),op)
def reset():call(4);assert call(1)==0
for kind in [100,101,102]:
 for fmt,(rate,channels) in formats.items():
  frames=min(rate//20,8192//(channels*2));assert offer(kind=kind,fmt=fmt,framesPerPacket=frames,audioLatencyMs=100)==0
  assert fields()[:8]==(kind,fmt,rate,channels,frames,100,0,1)
cases.append('24 type/PCM combinations agree with the executed unmodified Rust format matcher; duration and buffer bounds hold')
for label,profile in [('media',1),('telephony',2),('speechRecognition',3),('',4),('navigation',4)]:
 assert offer(audioType=label)==0 and fields()[7]==profile
assert offer(dataPort=7001)==0 and fields()[6]==7001
assert offer()==0 and fields()[4:8]==(0,0,0,1)
for port in [0,65535]:assert offer(dataPort=port)==0
cases.append('media/call/speech/alert labels and explicit optional microphone destination survive without granting a device or inventing duration')
for identifier in [0,71,2**53,2**64-1,'71','a'*96,'space id']:
 assert offer(identifier)==0
 expected=str(identifier).encode();data=raw('offer',offer_size);assert data[56:56+len(expected)]==expected
 assert fields()[8:10]==(len(expected),int(isinstance(identifier,int)))
cases.append('uint64 and printable string identifiers retain canonical salt plus original integer/string response identity')
bad=[dict(fmt=f) for f in [0,4,8,0x100,0x200,0x400000,0x800000,0x10000000,0x30,2**32,True,44100.0]]
bad+=[dict(identifier=i) for i in [None,True,71.0,b'71','', 'a'*97,'x\0y','\u00e9']]
bad+=[dict(kind=k) for k in [99,103,110,100.0,True]]
bad+=[dict(framesPerPacket=x) for x in [0,2206,2**32,True,352.0]]
bad+=[dict(dataPort=x) for x in [65536,-1,True,7001.0]]
bad+=[dict(kind=101,dataPort=7001),dict(audioType='x'*65),dict(audioType='x\ny'),dict(audioType=True),dict(audioLatencyMs=2**32)]
for kw in bad:assert offer(**kw)==2,kw;assert raw('offer',offer_size)==bytes(offer_size)
for root in [[],{},dict(streams=[]),dict(streams=[dict(type=100)]),dict(streams=[dict(type=100,audioFormat=0x800,streamConnectionID=71)]*2)]:
 assert feed(plistlib.dumps(root,fmt=plistlib.FMT_BINARY))==2
cases.append('unsupported codecs/rates/masks, missing or ambiguous fields, invalid port/frame bounds and multiple streams reject without fallback')
valid=packet()
for n in range(len(valid)):assert feed(valid[:n])!=0
# Duplicate a root key by changing the dictionary reference, not Python dicts.
p=plistlib.dumps(dict(streams=[dict(type=100,audioFormat=0x800,streamConnectionID=71)],other=1),fmt=plistlib.FMT_BINARY,sort_keys=False)
b=bytearray(p);ow,ref=p[-26:-24];top=int.from_bytes(p[-16:-8],'big');table=int.from_bytes(p[-8:],'big');off=int.from_bytes(p[table+top*ow:table+(top+1)*ow],'big');assert b[off]==0xd2;b[off+1+ref:off+1+ref*2]=b[off+1:off+1+ref];assert feed(b)==2
cases.append('every truncated setup and an independently constructed duplicate dictionary key reject with no borrowed parser data')
reset();assert offer(op=2)==0
expected=b''.join(HKDF(hashes.SHA512(),32,b'DataStream-Salt71',label).derive(bytes(range(32))) for label in [b'DataStream-Output-Encryption-Key',b'DataStream-Input-Encryption-Key'])
assert raw('keys',64)==expected and expected[:32]!=expected[32:]
assert offer('71',op=2)==8;erased();call(3);assert call(1)==0;assert offer(op=2)==8;erased();assert state()[3]==1
cases.append('two direction keys match independent Python HKDF; equivalent IDs and stop/rebegin cannot restart either nonce')
for kw in bad:
 assert offer(op=2,**kw)==2,kw;erased();assert state()[3]==1
cases.append('invalid offers erase both direction keys and allocate no additional ID reservations')
reset();screen=lambda i:plistlib.dumps(dict(streams=[dict(type=110,streamConnectionID=i)]),fmt=plistlib.FMT_BINARY)
assert feed(screen(71),13)==0;assert offer('71',op=2)==8;erased()
reset();assert offer(op=2)==0;assert feed(screen('71'),13)==3
cases.append('the same shared ledger rejects screen-to-audio and audio-to-screen key reuse before allocating transport')
reset()
for i in range(32):assert offer('stream-'+str(i),op=2)==0
assert offer('overflow',op=2)==6;erased();assert state()[3]==32
call(3);call(7);assert call(1)==0 and state()[3]==0;assert offer(op=2)==0 and raw('keys',64)!=expected
call(7);assert offer(op=2)==3;erased();assert state()[4]==0
cases.append('all 32 reservations persist until a fresh verified secret; a changed secret invalidates the old live owner')
for op in [6,8,9,10,11,12]:
 reset();call(op);assert offer(op=2)==3;erased();assert state()[4]==0
cases.append('plaintext, incomplete pairing, retired input/control and wrong cipher generation cannot derive audio keys')
rng=random.Random(20261115)
for _ in range(400):
 b=bytearray(valid)
 for _ in range(rng.randint(1,4)):b[rng.randrange(len(b))]=rng.randrange(256)
 assert feed(b) in [0,2,6]
cases.append('400 deterministic mutated plists remain bounded and retire all parser views')
report=dict(passed=True,compiledARM=True,groups=len(cases),checks=cases,offerBytes=offer_size,sharedLedgerBytes=ledger_size,sourceSHA256=pins,armSHA256=sha(OUT/'harness.elf'),upstreamFormatMatcherExecuted=True,supportedPCMFormats={hex(f):v for f,v in formats.items()},crossScreenAudioNonceBarrierVerified=True,RTSPIntegrated=False,UDPOpened=False,nativeCETested=False,physicalPhoneTested=False,scope='Audio offer parsing and pair-verified shared screen/audio key reservation. Single-stream offers only at this layer; no advertisement, session router binding, socket, codec or factory grant.')
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
