"""Execute original ARM file loader/getter; never infer live connection from backup."""
from pathlib import Path
import hashlib, json, struct, sys
ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT/'analysis/prototypes/bt-route-proof'))
from execute_request_route import Original
from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_R0, UC_ARM_REG_PC

def parse(data):
    if len(data) != 760: raise ValueError('file size')
    count = data[0x2f4]
    if count > 5: raise ValueError('slot count')
    out = []
    for slot in range(count):
        field = data[slot*92+23:slot*92+56]
        if b'\0' not in field: raise ValueError('unterminated name')
        name = field.split(b'\0',1)[0].decode('utf-8',errors='strict')
        out.append(''.join(c for c in name if c.isprintable()).strip() or f'Saved phone {slot+1}')
    return out

def execute(data):
    arm = Original('btNeoP.exe'); position = [0]; read_calls = []
    for va in (0x8edf0,0x8e838,0x8e850): arm.hooks[va] = lambda a: 0
    def fopen(a):
        raw = bytes(arm.u.mem_read(a[1],64)).split(b'\0',1)[0]
        assert raw == b'./DiskA3/Bluetooth/bt_backup.dat'
        arm.word(a[0]+4,1); arm.word(a[0]+0x10,1); return 1
    arm.hooks[0x8e8fc] = fopen
    def seek(a): position[0] = len(data) if a[2] == 2 else a[1]; return 0
    arm.hooks[0x91d68] = seek
    arm.hooks[0x91d58] = lambda a: position[0]
    def fread(a):
        assert a[1:] == [1,760,1]
        arm.u.mem_write(a[0],data); read_calls.append(a[2]); return len(data)
    arm.hooks[0x91d88] = fread
    def stop(u,va,size,user):
        if va == 0x6ef68: arm.done = True; u.emu_stop()
    arm.u.hook_add(UC_HOOK_CODE,stop)
    arm.run(0x6eed0,0x720000)
    if len(data) != 760:
        assert read_calls == []
        return {'size':len(data),'originalReadCalls':read_calls,'rejectedByOriginalSizeGate':True}
    copied = bytes(arm.u.mem_read(0x7209c0,760)); assert copied == data
    def memcpy(a): arm.u.mem_write(a[0],bytes(arm.u.mem_read(a[1],a[2]))); return a[0]
    arm.hooks[0x5c810] = memcpy
    count = data[0x2f4]
    for slot in range(min(count,5)):
        arm.run(0x65480,0x720000,slot,0x730000,0)
        assert arm.u.reg_read(UC_ARM_REG_R0) == 0
        assert bytes(arm.u.mem_read(0x730000,92)) == data[slot*92:(slot+1)*92]
    return {'size':len(data),'originalReadCalls':read_calls,'originalGetterRecordsVerified':min(count,5),
            'count':count,'nameByteLengths':[len(n.encode('utf-8')) for n in parse(data)]}

def fixture(count=1,name=b'Test phone\0'):
    data = bytearray(760); data[0x2f4] = count; data[23:23+len(name)] = name; return bytes(data)

if __name__ == '__main__':
    actual = (ROOT/'My Device/DiskA3/Bluetooth/bt_backup.dat').read_bytes()
    cases = {'actualBackup':execute(actual),'empty':execute(fixture(0)),
             'utf8':execute(fixture(name='Téléphone 🎵\0'.encode())),
             'short':execute(bytes(759)),'long':execute(bytes(761))}
    invalid = [('count6',fixture(6)),('unterminated',fixture(name=b'A'*33)),
               ('badUtf8',fixture(name=b'\xff\0'))]
    for label,data in invalid:
        try: parse(data)
        except (ValueError,UnicodeDecodeError): cases[label] = {'boundedParserRejected':True}
        else: raise AssertionError(label)
    assert parse(fixture(name=b'\x01\0')) == ['Saved phone 1']
    report = {'cases':cases,'binarySHA256':hashlib.sha256(next((ROOT/'My Device').rglob('btNeoP.exe')).read_bytes()).hexdigest(),
              'boundaryFixtures':['file-object initialization/close','fopen','fseek','ftell','fread using actual file bytes','memcpy'],
              'executedOriginal':['loader 0x6EED0 through 0x6EF68','size query 0x8E898','read wrapper 0x8EC2C','profile getter 0x65480'],
              'liveConnectionProved':False,'deviceNamesRedacted':True}
    Path(__file__).with_name('original-saved-phones.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))
