"""Paired PC operations. All CE commands use the encrypted channel."""
from pathlib import Path
import argparse, ipaddress, os, secrets, socket, struct
from channel import Channel, MAX

def path_bytes(path):
    return path.encode('utf-16le') + b'\0\0'

class RemoteError(OSError):
    pass

class Client:
    def __init__(self, channel):
        self.channel, self.sequence = channel, 0

    def call(self, op, body=b''):
        self.sequence += 1
        self.channel.send(struct.pack('<II', op, self.sequence) + body)
        data = self.channel.receive()
        if len(data) < 16:
            self.channel.close(); raise ValueError('Short maintenance response')
        command, seq, status, error = struct.unpack_from('<IIII', data)
        if command != op | 0x80000000 or seq != self.sequence:
            self.channel.close(); raise ValueError('Unexpected maintenance response')
        if status:
            raise RemoteError(f'CE operation refused: status {status}, OS error {error}')
        return data[16:]

    def list(self, path):
        entries, skip = [], 0
        while True:
            raw = self.call(1, struct.pack('<I', skip) + path_bytes(path))
            if len(raw) < 8:
                raise ValueError('Short directory page')
            count, more = struct.unpack_from('<II', raw)
            if count > 32 or more > 1 or len(raw) != 8 + count * 532 or (more and not count):
                raise ValueError('Invalid directory page')
            for i in range(count):
                pos = 8 + i * 532
                attr, high, low = struct.unpack_from('<III', raw, pos)
                name = raw[pos+12:pos+532].decode('utf-16le').split('\0', 1)[0]
                if not name or name in ('.', '..') or any(c in name for c in '\\/:\0'):
                    raise ValueError('Invalid remote filename')
                entries.append(dict(name=name, size=high * 2**32 + low, directory=bool(attr & 16)))
            skip += count
            if not more:
                return entries
            if skip > 1000000:
                raise ValueError('Directory limit reached')

    def upload(self, source, destination, progress=lambda *_:None, cancelled=lambda:False):
        source = Path(source)
        with source.open('rb') as f:
            expected, sent, token = os.fstat(f.fileno()).st_size, 0, secrets.randbelow(2**32-1)+1
            self.call(3, struct.pack('<QI', expected, token) + path_bytes(destination))
            try:
                while sent < expected:
                    if cancelled():
                        raise InterruptedError('Upload cancelled')
                    data = f.read(min(MAX-12, expected-sent))
                    if not data:
                        raise IOError('Local file changed during upload')
                    self.call(4, struct.pack('<I', token) + data)
                    sent += len(data); progress(sent, expected)
                if f.read(1) or os.fstat(f.fileno()).st_size != expected:
                    raise IOError('Local file changed during upload')
                if cancelled():raise InterruptedError('Upload cancelled')
                self.call(5, struct.pack('<I', token))
            except Exception:
                if self.channel.ready:
                    self.call(6)
                raise

    def download(self, source, destination, size, progress=lambda *_:None, cancelled=lambda:False):
        target = Path(destination)
        if target.exists():raise FileExistsError(target)
        temporary = target.with_name(target.name + '.azpc-' + secrets.token_hex(8) + '.tmp')
        try:
            with temporary.open('xb') as f:
                offset = 0
                while offset < size:
                    if cancelled():raise InterruptedError('Download cancelled')
                    data = self.call(2, struct.pack('<QI', offset, min(MAX-16, size-offset)) + path_bytes(source))
                    if not data or len(data) > size-offset:raise IOError('Remote file changed or short read')
                    f.write(data);offset += len(data);progress(offset,size)
                if self.call(2, struct.pack('<QI', offset, 1) + path_bytes(source)):
                    raise IOError('Remote file grew during download')
                f.flush();os.fsync(f.fileno())
            # Windows rename refuses an existing target; no overwrite is authorized.
            if os.name == 'nt':temporary.rename(target)
            else:os.link(temporary,target);temporary.unlink()
        finally:
            if temporary.exists():temporary.unlink()

    def capture(self):
        info = self.call(7)
        if len(info) != 12:raise ValueError('Invalid desktop metadata')
        width,height,size = struct.unpack('<III', info)
        if not 1 < width <= 800 or not 1 < height <= 480 or width%2 or size != width*height*2:
            raise ValueError('Invalid desktop dimensions')
        result = bytearray()
        while len(result) < size:
            data = self.call(8, struct.pack('<II',len(result),min(MAX-16,size-len(result))))
            if not data or len(data) > size-len(result):raise ValueError('Incomplete desktop frame')
            result.extend(data)
        return width,height,bytes(result)

    def pointer(self, flags, x, y):self.call(9,struct.pack('<IIII',1,flags,x,y))
    def key(self, down, vk):self.call(9,struct.pack('<IIII',2,int(down),vk,0))
    def release(self):self.call(10)
    def exec(self, app, args=''):
        app_b = path_bytes(app)
        arg_b = path_bytes(args) if args else b''
        raw = self.call(12, struct.pack('<I', len(app_b)) + app_b + arg_b)
        if len(raw) != 8:
            raise ValueError('Invalid exec response')
        pid, tid = struct.unpack('<II', raw)
        return dict(pid=pid, tid=tid)
    def close(self):
        try:self.call(11)
        finally:self.channel.close()

def make_pairing(directory, address, port):
    root=Path(directory);root.mkdir(parents=True,exist_ok=True)
    host=root/'pc-maintenance.key';ce=root/'AzeraPC.pair'
    if host.exists() or ce.exists():raise FileExistsError('Pairing files already exist; choose a new directory to rotate')
    ip=ipaddress.IPv4Address(address)
    if ip.is_unspecified or ip.is_multicast or not 1<=port<=65535:raise ValueError('Use a reachable PC IPv4 address and valid port')
    key=secrets.token_bytes(32)
    for p,data in [(host,key),(ce,b'AZPC0001'+ip.packed+struct.pack('>H',port)+key)]:
        fd=os.open(p,os.O_CREAT|os.O_EXCL|os.O_WRONLY,0o600)
        with os.fdopen(fd,'wb') as f:f.write(data)
    return host,ce

if __name__ == '__main__':
    p=argparse.ArgumentParser();p.add_argument('--make-pairing',required=True);p.add_argument('--pc-address',required=True);p.add_argument('--port',type=int,default=38941);a=p.parse_args()
    host,ce=make_pairing(a.make_pairing,a.pc_address,a.port)
    print(f'PC key: {host}\nCopy beside AzeraPC.exe on CE: {ce}\nNo key contents printed. Protect both files; they grant maintenance access.')
