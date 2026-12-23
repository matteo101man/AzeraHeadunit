"""Opt-in Bluetooth module trace: compiled bridge -> unchanged original btNeoP
driver-log code (0x8EA10 open, 0x89A3C enable, 0x89A98 write) -> captured file.

The module, the USB stick and the CE C runtime are fixtures; fopen/fwrite/
sprintf/vsprintf and friends are Python stubs at btNeoP's own import slots."""
from pathlib import Path
import sys, json, struct, re
HERE = Path(__file__).resolve().parent; ROOT = HERE.parents[2]
sys.path.insert(0, str(HERE))
import pefile
from unicorn.arm_const import UC_ARM_REG_SP
import importlib.util
spec = importlib.util.spec_from_file_location('bridge_validate', HERE / 'validate.py')
# validate.py runs its own cases at import; we only need its Bridge harness.
source = (HERE / 'validate.py').read_text(encoding='utf-8')
cut = source.index('\ncases=') if '\ncases=' in source else None
namespace = {'__file__': str(HERE / 'validate.py'), '__name__': 'bridge_validate'}
exec(compile(source[:cut] if cut else source, str(HERE / 'validate.py'), 'exec'), namespace)
Bridge = namespace['Bridge']; symbols = namespace['symbols']

coredll = pefile.PE(str(ROOT / 'analysis/firmware/os-extracted/fs/Windows/coredll.dll'))
by_ordinal = {e.ordinal: e.name.decode() for e in coredll.DIRECTORY_ENTRY_EXPORT.symbols if e.name}
btneo = pefile.PE(str(ROOT / 'My Device/DiskA/application/BT/btNeoP.exe'))

LOGGER = 0x7d0000   # logger object (inside the harness's 0x700000 mapping)

def install(b):
    a = b.arm; state = {'closed': [], 'opens': [], 'files': {}, 'debug': [], 'cs': 0, 'next': 0x7a1000}
    def stack(n):
        sp = a.u.reg_read(UC_ARM_REG_SP); return list(struct.unpack('<%dI' % n, bytes(a.u.mem_read(sp, 4 * n))))
    def cstr(p, limit=2048):
        return bytes(a.u.mem_read(p, limit)).split(b'\0', 1)[0]
    def fmt(f, args):
        out = b''; i = 0; parts = re.split(rb'(%[-0-9]*[sdxXc%])', f)
        for part in parts:
            m = re.fullmatch(rb'%([-0-9]*)([sdxXc%])', part)
            if not m: out += part; continue
            flags, kind = m.group(1).decode(), m.group(2)
            if kind == b'%': out += b'%'; continue
            v = args[i]; i += 1
            if kind == b's': out += cstr(v)
            elif kind == b'c': out += bytes([v & 255])
            else:
                if kind == b'd' and v & 0x80000000: v -= 1 << 32
                out += (('%' + flags + {b'd': 'd', b'x': 'x', b'X': 'X'}[kind]) % v).encode()
        return out
    def sprintf(r):
        text = fmt(cstr(r[1]), [r[2], r[3]] + stack(8)); a.u.mem_write(r[0], text + b'\0'); return len(text)
    def vsprintf(r):
        va = r[2]; args = list(struct.unpack('<8I', bytes(a.u.mem_read(va, 32))))
        text = fmt(cstr(r[1]), args); a.u.mem_write(r[0], text + b'\0'); return len(text)
    def fopen(r):
        path, mode = cstr(r[0]).decode(), cstr(r[1]).decode(); state['opens'].append((path, mode))
        handle = state['next']; state['next'] += 0x100; state['files'][handle] = [path, b'']; return handle
    def fwrite(r):
        handle = r[3]; data = bytes(a.u.mem_read(r[0], r[1] * r[2])); state['files'][handle][1] += data; return r[2]
    def strncpy(r):
        src = cstr(r[1], r[2]); a.u.mem_write(r[0], (src + b'\0' * r[2])[:r[2]] if len(src) < r[2] else src[:r[2]]); return r[0]
    def localtime(r): a.u.mem_write(r[0], struct.pack('<8H', 2026, 11, 3, 18, 21, 30, 5, 7)); return 0
    def mb2wc(r):
        out, cap = stack(2); raw = cstr(r[2]); a.u.mem_write(out, raw.decode('latin1').encode('utf-16le')[:2 * cap]); return len(raw)
    def ods(r):
        raw = bytearray()
        p = r[0]
        while True:
            w = bytes(a.u.mem_read(p, 2)); p += 2
            if w == b'\0\0': break
            raw += w
        state['debug'].append(raw.decode('utf-16le')); return 0
    def enter(r): state['cs'] += 1; return 0
    def leave(r): state['cs'] -= 1; return 0
    stubs = {'sprintf': sprintf, 'vsprintf': vsprintf, 'fopen': fopen, 'fwrite': fwrite, 'fflush': lambda r: 0,
             'strlen': lambda r: len(cstr(r[0])), 'strncpy': strncpy, 'memset': lambda r: a.u.mem_write(r[0], bytes([r[1] & 255]) * r[2]) or r[0],
             'GetLocalTime': localtime, 'MultiByteToWideChar': mb2wc, 'OutputDebugStringW': ods,
             'EnterCriticalSection': enter, 'LeaveCriticalSection': leave, 'fclose': lambda r: state['closed'].append(r[0]) or 0}
    slot = 0x7a2000
    for dep in btneo.DIRECTORY_ENTRY_IMPORT:
        if dep.dll.lower() != b'coredll.dll': continue
        for imp in dep.imports:
            name = imp.name.decode() if imp.name else by_ordinal.get(imp.ordinal)
            if name in stubs:
                a.word(imp.address, slot); a.hooks[slot] = stubs[name]; slot += 16
    missing = set(stubs) - {(i.name.decode() if i.name else by_ordinal.get(i.ordinal)) for d in btneo.DIRECTORY_ENTRY_IMPORT for i in d.imports}
    assert not missing - {'OutputDebugStringW'}, missing
    a.hooks[0x5c72c] = lambda r: 0   # stack-cookie check
    # logger object: CS at +0, +0x14, +0x28; file object +0x3c (FILE* +0x40, open flag +0x4c); enable +0x54
    a.u.mem_write(LOGGER, b'\0' * 0x60); a.word(b.ctrl + 0x2cb8, LOGGER)
    return state

def loop(b, times=1):
    for _ in range(times): b.arm.run(symbols['ab_hmi_18'], 0x710400)

def byte(b, address): return bytes(b.arm.u.mem_read(address, 1))[0]

cases = []
MARK = '\\DiskB\\BT-TRACE.txt'

b = Bridge(); s = install(b); loop(b, 20)
assert not s['opens'] and byte(b, LOGGER + 0x54) == 0
cases.append('No marker on the stick: driver log untouched, nothing opened')

b.files.add(MARK); loop(b, 20); assert not s['opens']
cases.append('Marker checks are rate-limited (no retry inside 5 s)')

b.tick += 5000; loop(b)
assert s['opens'] == [('\\DiskB\\GMarketLogs\\bt-module-trace-1.txt', 'wbc')], s['opens']
assert byte(b, LOGGER + 0x54) == 1 and byte(b, LOGGER + 0x4c) == 1 and s['cs'] == 0
handle = struct.unpack('<I', bytes(b.arm.u.mem_read(LOGGER + 0x40, 4)))[0]
assert b'G Market: Bluetooth module trace started' in s['files'][handle][1], s['files'][handle][1]
cases.append('Marker present: original 0x8EA10 opens bt-module-trace-1.txt (wbc) under the logger lock, original 0x89A3C enables it')

# What 0x88588 does with every received line: FUN_00089a98(logger, 3, "%s", line)
line = 0x7d1000; b.arm.u.mem_write(line, b'*PXYZ:1,"Song Title","Artist"\0')
b.arm.run(0x89a98, LOGGER, 3, 0x9eed0, line)
fmt = bytes(b.arm.u.mem_read(0x9eed0, 4)).split(b'\0')[0]
data = s['files'][handle][1]
assert b'*PXYZ:1,"Song Title","Artist"' in data and data.endswith(b'\r\n'), data
cases.append('Received module line (via the original writer 0x89A98, format at 0x9EED0 = %r) lands in the trace file, timestamped' % fmt.decode())

loop(b, 5); assert len(s['opens']) == 1
b.tick += 899000; loop(b); assert byte(b, LOGGER + 0x54) == 1 and not s['closed'], (b.tick, byte(b, LOGGER + 0x54), s['closed'], s['files'][handle][1][-200:])
b.tick += 2000; loop(b)
assert byte(b, LOGGER + 0x54) == 0 and b'trace stopped; file closed' in s['files'][handle][1]
assert s['closed'] == [handle] and byte(b, LOGGER + 0x4c) == 0 and struct.unpack('<I', bytes(b.arm.u.mem_read(LOGGER + 0x40, 4)))[0] == 0 and s['cs'] == 0
b.arm.run(0x89a98, LOGGER, 3, 0x9eed0, line); after = s['files'][handle][1]
assert after.count(b'*PXYZ') == 1
b.tick += 1800001; loop(b, 3); assert len(s['opens']) == 1 and byte(b, LOGGER + 0x54) == 0 and len(s['closed']) == 1
cases.append('Stops itself after 15 minutes, closes the file with the original 0x8EB98 (fclose) under the logger lock, never restarts in the same run')

b = Bridge(); s = install(b); b.files.add('\\DiskB\\BT-TRACE-1MIN.txt'); b.tick += 5000; loop(b)
assert len(s['opens']) == 1; h = struct.unpack('<I', bytes(b.arm.u.mem_read(LOGGER + 0x40, 4)))[0]
assert b'(1 min)' in s['files'][h][1]
b.tick += 59000; loop(b); assert not s['closed']; b.tick += 2000; loop(b); assert s['closed'] == [h]
cases.append('Test marker BT-TRACE-1MIN.txt: same trace, closed after 1 minute')

b = Bridge(); s = install(b); b.files |= {MARK, '\\DiskB\\GMarketLogs\\bt-module-trace-1.txt', '\\DiskB\\GMarketLogs\\bt-module-trace-2.txt'}
b.tick += 5000; loop(b); assert s['opens'][0][0].endswith('bt-module-trace-3.txt'), s['opens']
cases.append('Earlier traces kept: next free name is used')

b = Bridge(); s = install(b); b.files.add(MARK); b.arm.u.mem_write(LOGGER + 0x54, b'\x01'); b.tick += 5000; q=[]; old=b.file_attributes; b.file_attributes=lambda p:(q.append(p),old(p))[1]; loop(b)
assert not s['opens'] and q==[MARK], q
cases.append('Factory driver log already on: left alone')

report = {'passed': True, 'cases': cases, 'executed_original': ['0x8ea10', '0x89a3c', '0x89a98', '0x8eb98'],
          'note': '0x88588 calls 0x89a98(logger,3,0x9eed0,line) for every received line before parsing (decompiled); module, stick and CRT are fixtures',
          'device_tested': False}
(HERE / 'trace-validation.json').write_text(json.dumps(report, indent=2) + '\n')
for c in cases: print('ok -', c)
print(len(cases), 'trace cases passed')
