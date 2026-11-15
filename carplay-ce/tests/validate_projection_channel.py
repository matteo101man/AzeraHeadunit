"""Real paired ARM control connection with explicit display/HID info policy."""
from pathlib import Path
HERE=Path(__file__).resolve().parents[1]
base=HERE/'tests/validate_control_channel.py'
code=base.read_text().replace("OUT=HERE/'build/control-channel-tests'","OUT=HERE/'build/projection-channel-tests'")
code=code.replace("'tests/control-channel-arm.c']", "'hid-touch.c','projection-info.c','projection-channel.c','tests/projection-channel-arm.c']")
exec(compile(code,str(base),'exec'))
import plistlib
(OUT/'validation.json').unlink()
u.mem_write(symbols['channel'],bytes(context_bytes))
before=wire_comparisons;cases=[]
for p in [base,HERE/'tests/control-channel-arm.c',HERE/'projection-info.h',HERE/'projection-channel.h',HERE/'hid-touch.h']:
 pins[str(p.relative_to(ROOT))]=sha(p)
profile_proof=HERE/'build/projection-info-tests/validation.json';j=json.loads(profile_proof.read_text());assert j['passed'] and j['groups']==6
for n,h in j['sourceSHA256'].items():assert sha(ROOT/n)==h,n
pins[str(profile_proof.relative_to(ROOT))]=sha(profile_proof)

def bind(op):
 u.reg_write(UC_ARM_REG_R0,op);u.reg_write(UC_ARM_REG_SP,0x7ff000);u.reg_write(UC_ARM_REG_LR,0x500000);u.emu_start(symbols['Bind'],0x500000,count=100000000);assert u.reg_read(UC_ARM_REG_PC)==0x500000;return u.reg_read(UC_ARM_REG_R0)

setup();assert bind(1)==2 and bind(4)==2 and bind(5)==2 and not bind(2)
assert bind(0)==0;u.mem_write(symbols['projection']+4,struct.pack('<I',7));assert bind(1)==2 and not bind(2) and not bind(3)
u.mem_write(symbols['projection']+4,struct.pack('<I',15));assert bind(1)==0 and bind(2) and bind(1)==2
request=req('GET','/info',1);assert feed(request)==(0,len(request));wire=drain();info=wire.split(b'\r\n\r\n',1)[1];d=plistlib.loads(info)
assert len(d['displays'])==len(d['hidDevices'])==1 and d['displays'][0]['uuid']==d['hidDevices'][0]['displayUUID']
assert d['displays'][0]['widthPixels']==800 and d['displays'][0]['heightPixels']==480 and d['displays'][0]['features']==8
assert d['features']==(1<<7)|(1<<32)|(1<<37)|(1<<38) and not any(k in d for k in ['audioFormats','audioLatencies','hevcInfo','modes'])
assert wire==expected(request,200,info,'application/x-apple-binary-plist') and not bind(3)
cases.append('explicit media binding required; invalid profile/null/duplicate provider refused; actual plaintext info links one display and touch device without unsupported audio features')
for seq in [2,3]:
 p=req('GET','/info',seq);assert feed(p)==(0,len(p));assert drain()==expected(p,200,info,'application/x-apple-binary-plist') and not bind(3)
cases.append('repeated info is rebuilt from owner policy; response builder is erased after every dispatch')
plain_setup=setup
def setup(clock=1000,missing_identity=False,missing_random=False):
 result=plain_setup(clock,missing_identity,missing_random);assert bind(0)==0 and bind(1)==0;return result
read,write=handshake();assert bind(1)==2
first=req('GET','/info',4);second=req('GET','/info',5);cipher=record(read,first+second,0);assert feed(cipher)==(0,len(cipher))
assert drain()==record(write,expected(first,200,info,'application/x-apple-binary-plist'),0)
assert drain()==record(write,expected(second,200,info,'application/x-apple-binary-plist'),1) and not bind(3)
cases.append('independent phone verifies real pair signatures/key exchange and decrypts two pipelined info replies with consecutive nonces')
# Deliberate owner-policy fault injection after binding, not a supported mutation.
u.mem_write(symbols['projection']+8,struct.pack('<I',801));p=req('GET','/info',6);assert feed(record(read,p,1))==(0,len(record(read,p,1)));assert drain()==record(write,expected(p,500),2) and not bind(3)
u.mem_write(symbols['projection']+8,struct.pack('<I',800));call(6);assert call(8)==1 and not bind(2)
cases.append('faulted owner policy returns encrypted 500 without stale capability bytes; stop erases callback/user pointers and connection state')
for partial in [False,True]:
 plain_setup();assert bind(0)==0;p=req('OPTIONS','*',1)
 if partial:assert feed(p[:7])==(1,7)
 else:assert feed(p)==(0,len(p));drain()
 assert bind(1)==2 and not bind(2)
cases.append('profile cannot be installed after partial input or a completed OPTIONS request')
u.mem_write(symbols['projection'],struct.pack('<I',7));read,write=handshake();p=req('GET','/info',1);wire=record(read,p,0);assert feed(wire)==(0,len(wire));actual=drain();startup_info=actual
plain=__import__('cryptography.hazmat.primitives.ciphers.aead',fromlist=['ChaCha20Poly1305']).ChaCha20Poly1305(write).decrypt(bytes(12),actual[2:],actual[:2])
startup_body=plain.split(b'\r\n\r\n',1)[1];d=plistlib.loads(startup_body);assert d['modes']==dict(resources=[dict(resourceID=1,transferType=1,transferPriority=100,takeConstraint=100,borrowConstraint=100,unborrowConstraint=100)])
assert actual==record(write,expected(p,200,startup_body,'application/x-apple-binary-plist'),0) and not bind(3)
cases.append('explicit startup screen policy travels through the actual authenticated info provider with exact Rust response bytes and no local ownership state')
report=dict(passed=True,compiledARM=True,groups=len(cases),baseControlGroups=14,contextBytes=call(7),referenceResponseComparisons=wire_comparisons-before,sourceSHA256=pins,armSHA256=sha(OUT/'harness.elf'),checks=cases,profileInfoSHA256=hashlib.sha256(info).hexdigest(),pairedEncryptedInfoTested=True,defaultControlOnlyPreserved=True,productionAdvertisingEnabled=False,nativeUSBProfileTested=False,physicalPhoneTested=False,scope='Explicit profile provider in actual production control-channel dispatcher on ARM. Independent phone crypto, real paired encrypted info pipeline and unchanged Rust wire oracle. Media callbacks are fixtures; native USB profile negotiation and physical acceptance remain open.')
(OUT/'info.bin').write_bytes(info);(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
