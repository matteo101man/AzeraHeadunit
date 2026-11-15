"""Execute the mutex-split projection input protocol through real ARM event AEAD."""
from pathlib import Path
import contextlib,io
source=Path(__file__).with_name('validate_touch_input.py').read_text()
with contextlib.redirect_stdout(io.StringIO()):exec(compile(source[:source.index('checks=[]')],str(Path(__file__)),'exec'))
touch_out=OUT;OUT=HERE/'build/projection-input-tests';OUT.mkdir(exist_ok=True)
fixture=(touch_out/'fixture.c').read_text().replace('uint32_t Run(uint32_t op)','uint32_t TouchRun(uint32_t op)')
(OUT/'fixture.c').write_text((HERE/'tests/projection-input-arm.c').read_text().replace('/* @TOUCH_FIXTURE@ */',fixture))
sources=[p for p in sources if p!=touch_out/'fixture.c']+[HERE/'projection-input.c',HERE/'projection-input-owner.c',OUT/'fixture.c']
for p in [*sources,HERE/'projection-input.h',HERE/'projection-input-owner.h',HERE/'tests/projection-input-arm.c',HERE/'tests/validate_touch_input.py',Path(__file__)]:pins[str(p.relative_to(ROOT))]=base.sha(p)
objects=[]
for p in sources:
 obj=OUT/(p.stem+'.o');base.run([base.zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O2','-ffreestanding','-fno-builtin','-I',HERE,'-I',HERE/'tests','-c',p,'-o',obj]);objects.append(obj)
(OUT/'layout.ld').write_text((touch_out/'layout.ld').read_text());base.run([base.zig,'build-exe',*objects,base.srp_archive,base.archive,'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',OUT/'layout.ld','-fentry=Run','-femit-bin='+str(OUT/'harness.elf')])
base.u=base.Uc(base.UC_ARCH_ARM,base.UC_MODE_ARM);base.u.mem_map(0x10000,0x600000);base.u.mem_map(0x700000,0x100000)
with (OUT/'harness.elf').open('rb') as f:
 e=base.ELFFile(f);base.symbols={s.name:s['st_value'] for s in e.get_section_by_name('.symtab').iter_symbols()}
 for s in e.iter_sections():
  if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS':base.u.mem_write(s['sh_addr'],s.data())
def pm():call(130);return list(struct.unpack('<32I',read_symbol('pi_meta',128)))
def begin():call(132);start();assert call(120)==0 and call(121)==0 and call(133)==1 and call(122)==0
def submit(kind,x=100,y=40):put('pi_kind',kind);put('pi_x',x&0xffffffff);put('pi_y',y&0xffffffff);return call(123)
def work():
 r=call(125)
 if r:return r
 r=call(126);put('pi_result',r);assert call(127) in [0,1,3];return r
def drain():
 for _ in range(20000):
  assert work() in [0,1];assert call(128) in [0,1];assert call(61) in [0,1]
  m=pm()
  if m[10]==m[11] and not m[3] and not meta()[12] and not owner.meta()[21]:return
 raise AssertionError(('projection stalled',pm(),meta()))
def modify(word,value):base.u.mem_write(base.symbols['pi_shared']+4*word,struct.pack('<I',value))
checks=[]
begin();assert submit(1)==0 and submit(2,400,220)==0 and submit(3,699,399)==0;drain();assert pm()[7:12]==[3,3,0,3,3]
reports=[plistlib.loads(p.split(b'\r\n\r\n',1)[1]) for p in output()];assert [r['hidReport'] for r in reports]==[bytes([0,d])+struct.pack('<HH',x,y)+bytes([1,0,0,0,0,0]) for x,y,d in [(0,0,1),(401,241,1),(800,480,0)]]
assert all(r['type']=='hidSendReport' and r['uuid']=='2a2a2a2a' for r in reports);checks.append('claim, three mutex-detached work items and acknowledgments produce independently decrypted down/drag/up commands with exact pixel mapping')
begin()
for key in ['pi_session','pi_epoch','pi_revision']:
 old=base.word(key);put(key,old+1);assert call(122)==3 and submit(1)==3 and call(124)==3;put(key,old)
put('pi_client',88);assert call(122)==1 and submit(1)==3;put('pi_client',77);checks.append('publisher session, USB epoch, surface revision and UI client isolate stale or competing windows')
begin();assert submit(1)==0;drain();assert pm()[2]==1;assert submit(2,400,220)==0;put('pi_leave',1);assert call(124)==0 and pm()[6]==0 and pm()[10]==pm()[11];assert work()==0;assert pm()[2:5]==[0,1,1]
put('pi_client',88);assert call(122)==0;assert submit(1,699,399)==0;assert work()==1;assert call(128)==0;drain();assert len(output())==3 and [plistlib.loads(p.split(b'\r\n\r\n',1)[1])['hidReport'][1] for p in output()]==[1,0,1]
checks.append('leave discards queued moves, releases the old contact and defers a new client down until all-up enters the ordered service')
begin();assert submit(1)==0;drain()
for _ in range(16):assert submit(2,400,220)==0
assert submit(3)==4 and pm()[10]==pm()[11] and pm()[12]==1;assert read_symbol('pi_shared',480)[96:]==bytes(384);assert work()==0;drain();assert len(output())==2 and plistlib.loads(output()[-1].split(b'\r\n\r\n',1)[1])['hidReport'][1]==0
checks.append('a full sixteen-message IPC queue still accepts cancellation through reserved words, erases queued samples and sends all-up')
begin();assert submit(1)==0;drain();assert submit(3)==0;put('now',1601);assert call(121)==0 and work()==5 and pm()[9]==5;drain();assert len(output())==2 and pm()[2]==0
checks.append('input older than 500ms is acknowledged as timeout and cancels rather than replaying a delayed gesture')
begin();assert submit(1)==0 and call(125)==0;assert call(124)==0;assert call(126)==0;put('pi_result',0);assert call(127)==3;assert work()==0;drain();assert len(output())==1 and plistlib.loads(output()[0].split(b'\r\n\r\n',1)[1])['hidReport'][1]==0
checks.append('cancellation between snapshot and acknowledgment invalidates the old acknowledgment and removes the unsent old down on the next detached pass')
begin();assert submit(1)==0;drain();put('now',2001);assert call(121)==0 and work()==0 and pm()[6]==0;drain();assert len(output())==2 and pm()[2]==0
begin();assert submit(1)==0;drain()
for tick in [1250,1500,1750,2001]:put('now',tick);assert call(121)==0 and call(122)==0 and work()==1
assert pm()[2]==1;checks.append('a vanished UI lease expires after one second and queues all-up; periodic visible-window claim refresh retains an idle held contact')
for bad in ['shape','heartbeat','exhaustion']:
 begin();assert submit(1)==0;drain()
 if bad=='shape':modify(19,17)
 elif bad=='heartbeat':put('now',3000)
 else:modify(20,0xffffffff);assert call(124)==4 and pm()[13]==0
 assert call(125)==0 and call(126)==3 and pm()[1]==1;assert call(121)==3 and call(128)==0;assert call(125)==1
checks.append('invalid ring shape, stale publisher heartbeat and exhausted cancellation counters suspend readiness and queue a release outside the mutex')
for offset,value in [(96,0),(96,99),(100,88),(104,9)]:
 begin();assert submit(1)==0;drain();assert submit(3)==0;at=base.symbols['pi_shared'];base.u.mem_write(at+96+24+offset-96,struct.pack('<I',value));assert call(125)==0 and call(126)==3 and pm()[1]==1;assert call(128)==0
checks.append('malformed event sequence, client and kind fail closed, suspend the surface and queue release without acknowledging forged data')
begin();assert submit(1)==0;call(129);assert call(131)==1 and read_symbol('pi_shared',480)==bytes(480) and meta()[0]==1
begin();modify(3,901);before=read_symbol('pi_shared',480);assert call(121)==3 and read_symbol('pi_shared',480)==before;call(129);assert call(131)==1 and read_symbol('pi_shared',480)==before
checks.append('stop erases input and its own shared mapping, preserves a replacement publisher mapping and leaves event backend ownership untouched')
report=dict(passed=True,compiledARM=True,groups=len(checks),checks=checks,sharedBytes=pm()[14],ownerBytes=pm()[15],workBytes=pm()[16],sourceSHA256=pins,armSHA256=base.sha(OUT/'harness.elf'),actualPairingAndEventAEAD=True,mutexSplitAPITested=True,actualCrossProcessMappingTested=False,normalProjectionUIWired=False,physicalPhoneTested=False)
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
