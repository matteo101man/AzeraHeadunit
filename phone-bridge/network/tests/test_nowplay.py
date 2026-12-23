"""Decode real AZNP blocks (cloud/API.md "Now playing (USB)") with nowplay.h on the host."""
import struct, subprocess, sys, zlib, tempfile, os
from pathlib import Path
HERE = Path(__file__).resolve().parent; ZIG = HERE.parents[2] / 'analysis/collector-tools/ziglang/zig.exe'
def block(title, artist, flags=1|2|4, state=1, dur=239000, elapsed=60000, rate=1000, age=500, ver=1, corrupt=False):
    t = title.encode('utf-8')[:80]; a = artist.encode('utf-8')[:76]
    b = bytearray(192); b[0:4] = b'AZNP'; b[4] = ver; b[5] = flags; b[6] = state
    struct.pack_into('<IIIiI', b, 8, 7, dur, elapsed, rate, age); b[28] = len(t); b[29] = len(a)
    b[32:32+len(t)] = t; b[112:112+len(a)] = a
    struct.pack_into('<I', b, 188, zlib.crc32(bytes(b[:188])) & 0xffffffff)
    if corrupt: b[40] ^= 1
    return bytes(b)
exe = Path(tempfile.gettempdir()) / 'nowplay_host.exe'
subprocess.run([str(ZIG), 'cc', '-w', '-o', str(exe), str(HERE / 'nowplay_host.c')], check=True)
def run(b):
    p = Path(tempfile.gettempdir()) / 'np.bin'; p.write_bytes(b)
    return dict(kv.split('=', 1) for kv in subprocess.run([str(exe), str(p)], capture_output=True, text=True).stdout.split())
def u16(s): return ''.join(f'{ord(c):04x},' for c in s)
ok = True
def check(name, cond):
    global ok; ok &= bool(cond); print('PASS' if cond else 'FAIL', name)
r = run(block('Carícia E Sedução', 'Desconhecido'))
check('valid block decodes', r['ok'] == '1')
check('UTF-8 title to UTF-16 (accents)', r['title'] == u16('Carícia E Sedução'))
check('artist', r['artist'] == u16('Desconhecido'))
check('position = elapsed + age*rate', r['elapsed'] == '60500' and r['duration'] == '239000' and r['playing'] == '1')
check('paused: no advance', run(block('Creep', 'Radiohead', state=0, rate=0))['elapsed'] == '60000')
check('bad CRC rejected', run(block('Creep', 'Radiohead', corrupt=True))['ok'] == '0')
check('wrong version rejected', run(block('Creep', 'Radiohead', ver=2))['ok'] == '0')
r = run(block('', '', flags=0)); check('no phone (flags 0): valid but empty', r['ok'] == '1' and r['title'] == '' and r['playing'] == '0')
print('ALL PASS' if ok else 'SOME FAILED'); sys.exit(0 if ok else 1)
