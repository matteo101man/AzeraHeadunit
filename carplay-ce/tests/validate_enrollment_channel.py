"""Real RTSP/TCP enrollment, durable trust, pairing and encrypted requests on ARM."""
from pathlib import Path
import contextlib,hashlib,importlib.util,io,json,struct,subprocess,time
from pair_setup_vectors import vectors,tlv,decode,public,hkdf
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;OUT=HERE/'build/enrollment-channel-tests';OUT.mkdir(parents=True,exist_ok=True)
spec=importlib.util.spec_from_file_location('channel_core',HERE/'tests/validate_control_channel.py');base=importlib.util.module_from_spec(spec)
with contextlib.redirect_stdout(io.StringIO()):spec.loader.exec_module(base)
pins=dict(base.pins);sources=[p for p in base.sources if p.name!='control-channel-arm.c']+[HERE/'control-channel-ip6.c',HERE/'pair-store.c',HERE/'tests/enrollment-channel-arm.c']
for p in [HERE/'control-channel-ip6.c',HERE/'control-channel-ip6.h',HERE/'pair-store.c',HERE/'pair-store.h',HERE/'tests/control-channel-ip6-arm.c',HERE/'tests/enrollment-channel-arm.c',HERE/'tests/pair_setup_vectors.py',Path(__file__),HERE/'build/control-channel-tests/validation.json']:pins[str(p.relative_to(ROOT))]=base.sha(p)
objects=[]
for p in sources:
 obj=OUT/(p.stem+'.o');base.run([base.zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O2','-ffreestanding','-fno-builtin','-I',HERE,'-c',p,'-o',obj]);objects.append(obj)
(OUT/'layout.ld').write_text((base.OUT/'layout.ld').read_text());base.run([base.zig,'build-exe',*objects,base.srp_archive,base.archive,'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',OUT/'layout.ld','-fentry=Run','-femit-bin='+str(OUT/'harness.elf')])
u=base.Uc(base.UC_ARCH_ARM,base.UC_MODE_ARM);u.mem_map(0x10000,0x500000);u.mem_map(0x700000,0x100000)
with (OUT/'harness.elf').open('rb') as f:
 e=base.ELFFile(f);sym={s.name:s['st_value'] for s in e.get_section_by_name('.symtab').iter_symbols()}
 for s in e.iter_sections():
  if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS':u.mem_write(s['sh_addr'],s.data())
def put(name,p,offset=0):u.mem_write(sym[name]+offset,struct.pack('<I',p&0xffffffff) if isinstance(p,int) else bytes(p))
def raw(name,n,offset=0):return bytes(u.mem_read(sym[name]+offset,n))
def word(name):return struct.unpack('<I',raw(name,4))[0]
def call(op):
 u.reg_write(base.UC_ARM_REG_R0,op);u.reg_write(base.UC_ARM_REG_SP,0x7ff000);u.reg_write(base.UC_ARM_REG_LR,0x500000);u.emu_start(sym['Run'],0x500000,count=2000000000);assert u.reg_read(base.UC_ARM_REG_PC)==0x500000,op;return u.reg_read(base.UC_ARM_REG_R0)
def meta():call(20);return list(struct.unpack('<16I',raw('meta',64)))
def em():call(33);return list(struct.unpack('<12I',raw('enroll_meta',48)))
def captured():return raw('output',word('out_bytes'))
def push(p):n=word('in_bytes');assert n+len(p)<=32768;put('input',p,n);put('in_bytes',n+len(p))
def pump(predicate,maximum=5000):
 for _ in range(maximum):
  if predicate():return
  r=call(1);assert r in [0,1,7],(r,meta(),em())
 raise AssertionError(('No progress',meta(),em()))
size=call(8);v=vectors();cases=[];comparisons_before=base.wire_comparisons;started=time.monotonic()
def setup(enable=True):
 call(2);put('lengths',b'\xff'*8);put('disk',b'\0'*2560)
 for n,value in [('epoch',71),('now',1000),('lease',1),('in_at',0),('in_bytes',0),('out_bytes',0),('read_limit',1024),('write_limit',1024),('write_budget',32768),('read_error',0),('write_error',0),('close_wait',0),('aborts',0),('closes',0),('save_fail',0),('write_fail',0),('save_calls',0),('setup_random_calls',0)]:put(n,value)
 call(5);assert call(30)==0 and call(0)==0 and call(32)==2
 if enable:assert call(31)==0
requests={i:base.req('POST','/pair-setup',i,v['M'+str(i)]) for i in [1,3,5]}
expected={i:base.expected(requests[i],200,v['M'+str(i+1)],'application/pairing+tlv8') for i in [1,3,5]}
setup(False);push(requests[1]);pump(lambda:meta()[8]==1);assert captured()==base.expected(requests[1],500) and word('setup_random_calls')==0 and word('save_calls')==0
cases.append('enrollment is disabled by default and produces explicit 500 without entropy or persistence')
setup(False);before=raw('connection',size);assert call(36)==2 and raw('connection',size)==before;assert call(31)==0;before=raw('connection',size);assert call(31)==2 and raw('connection',size)==before
cases.append('explicit enable is once per connection and refuses an accessory identity mismatch without changing protocol state')
for i,responses in [(1,1),(3,2)]:push(requests[i]);pump(lambda:meta()[8]==responses);assert captured().endswith(expected[i]) and call(32)==2
ready=raw('connection',size);store_ready=raw('store',3776);disk_ready=raw('disk',2560);lengths_ready=raw('lengths',8)
client=base.x25519.X25519PrivateKey.from_private_bytes(bytes(range(101,133)));own=base.x25519.X25519PrivateKey.from_private_bytes(bytes(range(71,103)));shared=client.exchange(own.public_key());encrypt=hkdf(shared,b'Pair-Verify-Encrypt-Salt',b'Pair-Verify-Encrypt-Info');read=hkdf(shared,b'Control-Salt',b'Control-Write-Encryption-Key');write=hkdf(shared,b'Control-Salt',b'Control-Read-Encryption-Key')
pv1=base.req('POST','/pair-verify',7,tlv([(6,b'\1'),(3,public(client))]));before=len(captured());put('write_budget',len(expected[5])-1);push(requests[5]+pv1);pump(lambda:len(captured())==before+len(expected[5])-1)
assert captured()[before:]==expected[5][:-1] and em()[0]==6 and em()[1] and em()[2:5]==[0,0,0] and em()[5]==1 and em()[9]==len(pv1) and call(32)==0
pending=raw('connection',size);before_save=word('save_calls');assert call(1)==1 and raw('connection',size)==pending and word('save_calls')==before_save
put('write_budget',1);pump(lambda:em()[3]==1);assert em()[0:3]==[0,0,0] and em()[4]==1 and em()[10]==0;put('write_budget',32768);pump(lambda:meta()[8]==4)
wire=captured();assert wire[before:before+len(expected[5])]==expected[5];pv2_wire=wire[before+len(expected[5]):];pv2=decode(pv2_wire.split(b'\r\n\r\n',1)[1]);accessory=base.ed25519.Ed25519PrivateKey.from_private_bytes(v['seed']);signed=tlv([(1,v['identifier']),(10,accessory.sign(public(own)+v['identifier']+public(client)))]);pv2_body=tlv([(6,b'\2'),(3,public(own)),(5,base.ChaCha20Poly1305(encrypt).encrypt(b'\0'*4+b'PV-Msg02',signed,b''))]);pv2_expected=base.expected(pv1,200,pv2_body,'application/pairing+tlv8');assert pv2_wire==pv2_expected
sub=decode(base.ChaCha20Poly1305(encrypt).decrypt(b'\0'*4+b'PV-Msg02',pv2[5],b''));assert sub[1]==v['identifier'];base.ed25519.Ed25519PrivateKey.from_private_bytes(v['seed']).public_key().verify(sub[10],public(own)+sub[1]+public(client))
cases.append('M6 persists trust but its final unsent RTSP byte blocks prefetched pair verification; complete header/body drain erases setup and opens pairing without encryption')
sig=v['phone'].sign(public(client)+b'phone'+public(own));pv3=base.req('POST','/pair-verify',8,tlv([(6,b'\3'),(5,base.ChaCha20Poly1305(encrypt).encrypt(b'\0'*4+b'PV-Msg03',tlv([(1,b'phone'),(10,sig)]),b''))]));pv4=base.expected(pv3,200,b'\6\1\4','application/pairing+tlv8');info=base.req('GET','/info',9);info_reply=base.expected(info,200,base.info_body,'application/x-apple-binary-plist')
before=len(captured());put('write_budget',len(pv4)-1);push(pv3+base.record(read,info,0));pump(lambda:len(captured())==before+len(pv4)-1);assert meta()[3]==0 and em()[9]>0
put('write_budget',32768);pump(lambda:meta()[8]==6);tail=captured()[before:];assert tail[:len(pv4)]==pv4;sealed=tail[len(pv4):];assert base.ChaCha20Poly1305(write).decrypt(b'\0'*4+struct.pack('<Q',0),sealed[2:],sealed[:2])==info_reply;assert meta()[9]==1 and em()[3]==1
call(4);pump(lambda:not meta()[0]);assert call(9)==1 and meta()[7:10]==[6,6,1] and em()[3]==1
full_wire=captured();full_expected=expected[1]+expected[3]+expected[5]+pv2_expected+pv4+base.record(write,info_reply,0);assert full_wire==full_expected and meta()[5]==len(full_wire)
(OUT/'wire.bin').write_bytes(full_wire);(OUT/'wire.expected').write_bytes(full_expected)
cases.append('newly enrolled phone completes pair verification, then independent encrypted info only after full plaintext M4; EOF closes and erases all four token owners')
print('ARM TCP enrollment -> pairing -> encryption passed in %.2fs'%(time.monotonic()-started),flush=True)
def restore():
 call(2);put('connection',ready);put('store',store_ready);put('disk',disk_ready);put('lengths',lengths_ready)
 for n,value in [('lease',1),('now',1000),('in_at',0),('in_bytes',0),('out_bytes',0),('write_budget',32768),('write_limit',1024),('read_limit',1024),('read_error',0),('write_error',0),('save_fail',0),('write_fail',0),('save_calls',0),('aborts',0),('closes',0)]:put(n,value)
 call(5)
def pending_m6():
 restore();put('write_budget',len(expected[5])-1);push(requests[5]+pv1);pump(lambda:len(captured())==len(expected[5])-1);assert call(32)==0 and em()[3]==0
for mode in [0,1,2,3]:
 restore();put('save_fail',mode==0);put('write_fail',mode);push(requests[5]);pump(lambda:not meta()[0]);assert captured()==base.expected(requests[5],200,b'\6\1\6\7\1\2','application/pairing+tlv8') and call(9)==1 and em()[3]==0
 result=call(35)
 if mode in [0,1]:assert result==0 and call(32)==2
 elif mode==2:assert result==4
 else:assert result==0 and call(32)==0
cases.append('failed/partial/uncertain durable saves send only a complete TLV error then close; reloading distinguishes no save, corruption and committed trust')
pending_m6();call(2);assert call(9)==1 and call(35)==0 and call(32)==0 and em()[3]==0
cases.append('disconnect during partial M6 erases protocol/raw input while preserving the durable phone record')
pending_m6();put('now',11000);assert call(1)==5 and call(9)==1 and em()[3]==0 and call(35)==0 and call(32)==0
cases.append('backpressured M6 expires at the RTSP output deadline without reporting completed enrollment or rolling back trust')
pending_m6();call(3);before=raw('connection',size);assert call(31)==3 and raw('connection',size)==before;assert call(1)==3 and word('aborts')==0 and call(9)==1 and call(32)==0
cases.append('stale lease rejects enrollment enable and retires pending M6 without aborting a replacement TCP slot')
pending_m6();put('write_error',1);assert call(1)==8 and call(9)==1 and word('aborts')==1 and em()[3]==0 and call(32)==0
cases.append('TCP write failure during M6 aborts its owned slot, erases setup secrets and leaves committed storage intact')
restore();bad=bytearray(v['M5']);bad[-1]^=1;request=base.req('POST','/pair-setup',11,bytes(bad));put('write_limit',1);push(request);pump(lambda:not meta()[0]);assert captured()==base.expected(request,200,b'\6\1\6\7\1\2','application/pairing+tlv8') and word('save_calls')==0 and call(32)==2 and call(9)==1
cases.append('tampered encrypted enrollment cannot reach storage; one-byte writes drain its complete error reply before shutdown')
restore();p=base.req('POST','/pair-verify',12,tlv([(6,b'\1'),(3,public(client))]));push(p);pump(lambda:meta()[8]==3);assert captured()==base.expected(p,400) and word('save_calls')==0 and em()[0]==5
cases.append('pair verification cannot interleave with an unfinished enrollment exchange')
report=dict(passed=True,compiledARM=True,groups=len(cases),checks=cases,contextBytes=size,referenceResponseComparisons=base.wire_comparisons-comparisons_before,sourceSHA256=pins,armSHA256=base.sha(OUT/'harness.elf'),elapsedSeconds=round(time.monotonic()-started,3),wireBytes=len(full_wire),wireSHA256=base.sha(OUT/'wire.bin'),expectedWireSHA256=base.sha(OUT/'wire.expected'),RTSPEnrollmentIntegrated=True,TCPAdapterEnrollmentIntegrated=True,durableEnrollmentBeforeM6=True,fullM6ResponseBoundaryVerified=True,enrollmentThenPairVerifyThenEncryptedInfo=True,defaultEnrollmentDisabled=True,nativeUSBEnrollmentTested=False,physicalPhoneTested=False,scope='Production RTSP/TCP owner, M1..M6 setup, durable store, pair verification and encrypted info on ARM. Independent Python phone and unchanged Rust RTSP/bplist wire oracle; TCP queues/disk/entropy mocked. Partial M6 and M4, prefetched input, failures/EOF/lease and erasure. No native USB enrollment or physical phone.')
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
