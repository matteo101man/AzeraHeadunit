"""PC half of the manually paired CE maintenance channel. No listener by default."""
import hashlib, hmac, secrets, struct
from cryptography.hazmat.primitives import hashes
from cryptography.hazmat.primitives.kdf.hkdf import HKDF
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305

MAX = 32768

def exact(sock, n):
    result = bytearray()
    while len(result) < n:
        part = sock.recv(n - len(result))
        if not part:
            raise ConnectionError('Maintenance connection closed')
        result.extend(part)
    return bytes(result)

def proof(key, transcript, pc):
    return hmac.digest(key, transcript + (b'P' if pc else b'C'), 'sha512')

class Channel:
    def __init__(self, sock, key, pc=True):
        if len(key) != 32:
            raise ValueError('Pairing requires a random 32-byte key')
        self.sock, self.sent, self.received, self.ready = sock, 0, 0, False
        sock.settimeout(10)
        if pc:
            hello = exact(sock, 40)
            if hello[:8] != b'AZPC0001':
                raise ValueError('Wrong maintenance protocol')
            transcript = hello + secrets.token_bytes(32)
            sock.sendall(transcript[40:] + proof(key, transcript, True))
            remote = exact(sock, 64)
        else:
            hello = b'AZPC0001' + secrets.token_bytes(32)
            sock.sendall(hello)
            reply = exact(sock, 96)
            transcript, remote = hello + reply[:32], reply[32:]
        if not hmac.compare_digest(remote, proof(key, transcript, not pc)):
            raise ValueError('Pairing authentication failed')
        if not pc:
            sock.sendall(proof(key, transcript, False))
        def derive(info):
            return HKDF(algorithm=hashes.SHA512(), length=32, salt=transcript, info=info).derive(key)
        ce, host = derive(b'AZPC CE to PC v1'), derive(b'AZPC PC to CE v1')
        self.tx, self.rx = (host, ce) if pc else (ce, host)
        self.ready = True

    def send(self, data):
        if not self.ready or len(data) > MAX or self.sent >= 2**64 - 1:
            raise ValueError('Invalid or closed maintenance channel')
        header = struct.pack('<IQ', len(data), self.sent)
        sealed = ChaCha20Poly1305(self.tx).encrypt(bytes(4) + header[4:], data, header)
        try:
            self.sock.sendall(header + sealed)
            self.sent += 1
        except Exception:
            self.close()
            raise

    def receive(self):
        try:
            if not self.ready or self.received >= 2**64 - 1:
                raise ValueError('Closed maintenance channel')
            header = exact(self.sock, 12)
            size, sequence = struct.unpack('<IQ', header)
            if size > MAX or sequence != self.received:
                raise ValueError('Invalid frame size or sequence')
            data = ChaCha20Poly1305(self.rx).decrypt(bytes(4) + header[4:], exact(self.sock, size + 16), header)
            self.received += 1
            return data
        except Exception:
            self.close()
            raise

    def close(self):
        self.ready = False
        self.tx = self.rx = bytes(32)
        self.sock.close()
