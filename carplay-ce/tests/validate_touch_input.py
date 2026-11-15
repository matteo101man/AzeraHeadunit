"""Run integer HID/CE touch routing on ARM through the actual event cipher."""
from pathlib import Path
import contextlib,io,random,subprocess
source=Path(__file__).with_name('validate_event_service.py').read_text()
with contextlib.redirect_stdout(io.StringIO()):exec(compile(source[:source.index('cases=[]')],str(Path(__file__)),'exec'))
service_out=OUT;OUT=HERE/'build/touch-input-tests';OUT.mkdir(exist_ok=True)
reference_path=HERE/'tests/reference/hid-source.json';reference=json.loads(reference_path.read_text());pins[str(reference_path.relative_to(ROOT))]=base.sha(reference_path)
for name,item in reference['files'].items():
 p=reference_path.parent/name;assert base.sha(p)==item['sha256'];pins[str(p.relative_to(ROOT))]=base.sha(p)
oracle_source=(HERE/'tests/hid-touch-oracle.rs').read_text().replace('@@NUM@@',(reference_path.parent/'livi-num.rs').as_posix()).replace('@@HID@@',(reference_path.parent/'livi-hid.rs').as_posix()).replace('@@BPLIST@@',(ROOT/'analysis/carplay-research/projection-reference/native/crates/livi-cp/src/bplist.rs').as_posix())
if not (OUT/'oracle.exe').is_file() or not (OUT/'oracle.rs').is_file() or (OUT/'oracle.rs').read_text()!=oracle_source:
 (OUT/'oracle.rs').write_text(oracle_source);base.run(['rustc','--edition=2024','-Awarnings','-O',OUT/'oracle.rs','-o',OUT/'oracle.exe'])
def oracle(command):
 r=subprocess.run([str(OUT/'oracle.exe')],input=(command+'\n').encode(),capture_output=True);assert r.returncode==0,r.stderr;return bytes.fromhex(r.stdout.decode().strip())
service_fixture=(service_out/'fixture.c').read_text().replace('uint32_t Run(uint32_t op)','uint32_t ServiceRun(uint32_t op)')
(OUT/'fixture.c').write_text((HERE/'tests/touch-input-arm.c').read_text().replace('/* @SERVICE_FIXTURE@ */',service_fixture))
sources=[p for p in sources if p!=service_out/'fixture.c']+[HERE/'hid-touch.c',HERE/'touch-input.c',OUT/'fixture.c']
for p in [*sources,HERE/'hid-touch.h',HERE/'touch-input.h',HERE/'tests/touch-input-arm.c',HERE/'tests/hid-touch-oracle.rs',HERE/'tests/validate_event_service.py',Path(__file__),OUT/'oracle.exe']:pins[str(p.relative_to(ROOT))]=base.sha(p)
objects=[]
for p in sources:
 obj=OUT/(p.stem+'.o');base.run([base.zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O2','-ffreestanding','-fno-builtin','-I',HERE,'-I',HERE/'tests','-c',p,'-o',obj]);objects.append(obj)
(OUT/'layout.ld').write_text((service_out/'layout.ld').read_text());base.run([base.zig,'build-exe',*objects,base.srp_archive,base.archive,'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',OUT/'layout.ld','-fentry=Run','-femit-bin='+str(OUT/'harness.elf')])
base.u=base.Uc(base.UC_ARCH_ARM,base.UC_MODE_ARM);base.u.mem_map(0x10000,0x600000);base.u.mem_map(0x700000,0x100000)
with (OUT/'harness.elf').open('rb') as f:
 e=base.ELFFile(f);base.symbols={s.name:s['st_value'] for s in e.get_section_by_name('.symtab').iter_symbols()}
 for s in e.iter_sections():
  if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS':base.u.mem_write(s['sh_addr'],s.data())
def read_symbol(name,n):return bytes(base.u.mem_read(base.symbols[name],n))
def tm():call(105);return list(struct.unpack('<32I',read_symbol('touch_meta',128)))
def pointer(kind,x=0,y=0):put('kind',kind);put('x',x&0xffffffff);put('y',y&0xffffffff);return call(101)
def ce(msg,x=0,y=0):put('message',msg);put('lparam',(x&65535)|((y&65535)<<16));return call(103)
def begin():call(104);start();assert call(100)==0
def drain():
 for _ in range(10000):
  r=call(102);assert r in [0,1];assert call(61) in [0,1]
  if not tm()[2] and not meta()[12] and not owner.meta()[21]:return
 raise AssertionError(('touch stalled',tm(),meta()))
checks=[]
for x,y in [(800,480),(1,1),(32767,32767),(1280,720)]:
 put('x_max',x);put('y_max',y);assert call(107)==0 and call(109)==0
 encoded=read_symbol('device',4);n=struct.unpack('<I',encoded)[0];device=read_symbol('device',0) if not n else bytes(base.u.mem_read(base.symbols['device']+53264,n))
 assert device==oracle(f'device {x} {y} azera-main');decoded=plistlib.loads(device);assert decoded['hidDescriptor']==read_symbol('descriptor',109) and decoded['displayUUID']=='azera-main' and decoded['uuid']=='2a2a2a2a'
for bad in [0,32768,65535]:put('x_max',bad);assert call(107)==2 and read_symbol('descriptor',109)==bytes(109) and call(109)==2 and read_symbol('device',4)==bytes(4)
put('x_max',800);put('y_max',480);checks.append('explicit device plists/descriptors match unchanged Rust reference for valid pixel maxima; invalid signed HID maxima erase output')
rng=random.Random(1411)
for n in [0,1,2]:
 for _ in range(24):
  contacts=[(rng.randrange(65536),rng.randrange(65536),rng.randrange(2)) for _ in range(n)];base.u.mem_write(base.symbols['contacts'],b''.join(struct.pack('<3I',*p) for p in contacts)+bytes(24-12*n));put('contact_count',n);assert call(108)==0;assert read_symbol('report',12)==oracle('report '+' '.join(str(v) for p in contacts for v in p))
put('contact_count',3);assert call(108)==2 and read_symbol('report',12)==bytes(12);put('contact_count',1);base.u.mem_write(base.symbols['contacts'],struct.pack('<3I',65536,0,1));assert call(108)==2
checks.append('72 two-slot touch reports match unchanged Rust bytes; report count and coordinate violations are rejected without partial output')
begin();assert pointer(1,0,0)==0 and tm()[2]==0;assert pointer(1,100,40)==0;assert pointer(2,400,220)==0;assert pointer(2,699,399)==0;assert pointer(3,2147483647,-2147483648)==0;assert tm()[2]==3 and tm()[5]==1;drain();out=output();assert len(out)==3
wants=[(0,0,1),(800,480,1),(800,0,0)]
for p,(x,y,down) in zip(out,wants):
 body=plistlib.loads(p.split(b'\r\n\r\n',1)[1]);assert body==dict(type='hidSendReport',uuid='2a2a2a2a',hidReport=oracle(f'report {x} {y} {down}'))
checks.append('letterbox rejection, drag coalescing, extreme-coordinate clamping and release produce actual independently decrypted event commands')
begin();assert ce(0x201,100,40)==0 and ce(0x200,400,220)==0 and ce(0x202,699,399)==0;drain();middle=plistlib.loads(output()[1].split(b'\r\n\r\n',1)[1])['hidReport'];assert middle==oracle('report 401 241 1');assert ce(0x999)==1
for msg in [8,0x1f,0x215]:
 begin();assert ce(0x201,300,200)==0;drain();assert ce(msg)==0 and tm()[2:4]==[1,1] and pointer(1,400,220)==1;drain();assert tm()[1:4]==[0,0,0] and plistlib.loads(output()[-1].split(b'\r\n\r\n',1)[1])['hidReport'][1]==0
checks.append('CE pen-message adapter maps signed coordinates with integer rounding; focus loss/capture loss/cancel send all-up before allowing new gestures')
begin()
for _ in range(8):assert pointer(1,100,40)==0 and pointer(3,100,40)==0
assert tm()[2]==16 and pointer(1,200,100)==6 and tm()[1:4]==[0,1,1] and tm()[6]==1;assert pointer(1,200,100)==1;drain();assert len(output())==1 and plistlib.loads(output()[0].split(b'\r\n\r\n',1)[1])['hidReport'][1]==0
checks.append('queue overload discards unsent gestures and prioritizes exactly one release instead of leaving a remote contact pressed')
begin()
for _ in range(4):assert pointer(1,100,40)==0 and pointer(3,100,40)==0
drain();assert meta()[1]==8;assert pointer(1,200,100)==0;assert call(102)==1 and tm()[2]==1
incoming([packet(8)]);poll(lambda m:m[6]==1);assert call(102)==0;assert tm()[2]==0 and tm()[8]==9
checks.append('event-command eight-slot backpressure retains the next report without consuming it or assigning a sequence early')
begin();assert pointer(1,300,200)==0;call(73);assert call(102)==3 and call(106)==1 and owner.meta()[0]==1
begin();assert pointer(1,300,200)==0;call(104);assert call(106)==1 and meta()[0]==1 and call(102)==3
checks.append('stale backend generations and explicit stop erase input; they do not stop a replacement event backend or replay across sessions')
begin();call(104)
for offset,value in [(0,-32769),(4,32768),(8,1),(12,32768),(16,0),(20,32768)]:
 old=read_symbol('viewport',24);base.u.mem_write(base.symbols['viewport']+offset,struct.pack('<I',value&0xffffffff));assert call(100)==2 and call(106)==1;base.u.mem_write(base.symbols['viewport'],old)
assert call(100)==0;call(104);checks.append('invalid viewport origins/extents/pixel maxima are rejected while the owner remains erased')
report=dict(passed=True,compiledARM=True,groups=len(checks),checks=checks,contextBytes=tm()[11],sourceSHA256=pins,armSHA256=base.sha(OUT/'harness.elf'),unchangedRustHIDReference=True,actualPairedEventAEAD=True,integerMappingOnly=True,maxQueuedReports=16,nativeWndProcWired=False,receiverInfoAdvertised=False,physicalTouchscreenTested=False)
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
