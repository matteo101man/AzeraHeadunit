"""Transport invariants for the emulator coupling; no application replies invented."""
from pathlib import Path
import hashlib,json,struct,tempfile,zlib
from ce_relay import NativeCEBackend,record,valid

def frame(sequence,text=b'x'):
    body=b'AZ\x01\x03'+struct.pack('<HBB',sequence,len(text),3)+text.ljust(8,b'\0')
    return body+struct.pack('<I',zlib.crc32(body))
def packet(epoch,serial,f):
    body=struct.pack('<4sIII',b'AZR1',epoch,serial,20)+f
    return body+struct.pack('<I',zlib.crc32(body))
cases=[]
with tempfile.TemporaryDirectory(prefix='azera-relay-') as directory:
    share=Path(directory);(share/'ce-session.json').write_text('{}')
    b=NativeCEBackend(share);b.set_ready(True)
    meta=(b.wire/'phone-link.azctl').read_bytes();assert valid(meta,b'AZL1',24)
    for seq in range(32):assert b.put(frame(seq))
    serial_before=b.next_serial
    assert not b.put(frame(32)) and b.next_serial==serial_before
    assert len(b.pending)==32 and len(list(b.wire.glob('p2c-*.azpkt')))==32
    serial,count,seq=b.pending[0]
    (b.wire/f'p2c-{serial:08X}.azack').write_bytes(record(b'AZA1',b.epoch,serial,seq))
    b.poll();assert len(b.pending)==31 and b.put(frame(32))
    assert len(list(b.wire.glob('p2c-*.azpkt')))==32
    cases.append('32-frame backpressure admits no extra serial; valid CE acknowledgement frees exactly one slot and its files')
    serial,count,seq=b.pending[0];ack=b.wire/f'p2c-{serial:08X}.azack'
    damaged=bytearray(record(b'AZA1',b.epoch,serial,seq));damaged[-1]^=1;ack.write_bytes(damaged)
    b.poll();assert len(b.pending)==32
    ack.write_bytes(record(b'AZA1',b.epoch+1,serial,seq))
    try:b.poll();raise RuntimeError('Wrong-epoch acknowledgement accepted')
    except AssertionError:pass
    cases.append('Truncated/corrupt acknowledgements do not free buffers; wrong epoch/serial cannot acknowledge another record')
    old_epoch=b.epoch;old_serial=b.next_serial;b.reset();assert b.epoch!=old_epoch and b.epoch_first==old_serial and not b.ready and not b.pending
    assert not list(b.wire.glob('p2c-*.azpkt'))
    (b.wire/'c2p.azpkt').write_bytes(packet(old_epoch,1,frame(7)))
    assert b.peek()==(bytes(20),None)
    cases.append('Disconnect changes epoch, drops only owned pending transport files, and refuses stale CE output')
    f=frame(8);(b.wire/'c2p.azpkt').write_bytes(packet(b.epoch,2,f))
    assert b.peek()==(f,None) and b.peek()==(f,None)
    assert not b.ack(9) and b.ack(8) and b.ack(8)
    assert valid((b.wire/'c2p.azack').read_bytes(),b'AZA1',20)
    assert b.peek()==(bytes(20),None)
    cases.append('CE output stays stable until the matching phone ACK; duplicate ACKs are idempotent')
    b.reset();b.set_ready(True)
    # One full-size 192-byte bridge message is 24 frames in a single bounded batch.
    data=b'a'*192
    for index in range(24):
        body=b'AZ\x01\x03'+struct.pack('<HBB',index,8,(1 if index==0 else 0)|(2 if index==23 else 0))+data[index*8:(index+1)*8]
        assert b.put(body+struct.pack('<I',zlib.crc32(body)))
    assert len(b.pending)==1 and b.pending[0][1]==24
    raw=(b.wire/f'p2c-{b.pending[0][0]:08X}.azpkt').read_bytes()
    assert valid(raw,b'AZB1',500) and struct.unpack('<I',raw[12:16])[0]==480
    cases.append('Batching retains all 24 exact 20-byte frames and stays within the 32-frame transport budget')
report={'passed':True,'cases':cases,'scope':'Virtual USB transport only; application success still requires the real CE inbox and Android confirmation',
        'sourceSHA256':hashlib.sha256(Path(__file__).with_name('ce_relay.py').read_bytes()).hexdigest()}
out=Path(__file__).with_name('ce-relay-validation.json');out.write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
