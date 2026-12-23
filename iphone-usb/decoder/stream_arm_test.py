"""ARM test of AzeraMusic.exe network streams (and file playback), under Unicorn.

Runs the real build/AzeraMusic.exe (Cortex-A8, VFP) with coredll, ws2.dll and
waveOut simulated in Python. The ESP32 gateway is a real local TCP server
(127.0.0.1, any port): the player's connect() to 10.77.0.1:8080 is routed to
it, and everything after that (request, ICY headers, body, drops) goes over
that socket. Fixtures are made with ffmpeg.exe (libmp3lame / aac) into
build/stream-test/, together with the per-scenario AzeraMusic logs.

Scenarios
  radio    ICY MP3, metaint 8192 then 16000, StreamTitle changes and a metadata
           block holding MP3 sync bytes; drop -> 503 -> refused -> OK -> drop:
           exactly 3 reconnects with backoff, then ERROR. NEXT is ignored. The
           decoded PCM must match a reference decode of the same bytes (so
           metadata was stripped), and wave output must start only after
           about 2 s of audio was received.
  refused  401 from the gateway: ERROR at once, never retried.
  podcast  ADTS-AAC with Content-Length, served as application/octet-stream:
           found by probing, plays to the end, ENDED, duration reported.
  file     \\DiskA3\\Music\\tone.mp3 from "disk": same PCM as the build before
           this change (--before exe), ENDED.

  python iphone-usb/decoder/stream_arm_test.py [--before old.exe] [scenario...]
"""
from pathlib import Path
import sys, struct, math, socket, select, threading, time, json, subprocess, argparse, re
HERE = Path(__file__).resolve().parent; ROOT = HERE.parents[1]
sys.path.insert(0, str(ROOT / 'analysis' / 'collector-tools'))
import pefile
import numpy as np
from unicorn import Uc, UcError, UC_ARCH_ARM, UC_MODE_ARM, UC_HOOK_CODE
from unicorn.arm_const import *

OUT = HERE / 'build' / 'stream-test'
EXE = HERE / 'build' / 'AzeraMusic.exe'
CAR_KEY = '5f' * 32
URL = 'http://radio.example:8000/live?a=1&b=2'
THUNK, RET, STACK, HEAP, HEAP_SIZE = 0x0F000000, 0x0F0FFFF0, 0x0E000000, 0x20000000, 0x08000000
RATE = 44100

# ---------------------------------------------------------------- fixtures
def ffmpeg(*args):
    subprocess.run(['ffmpeg', '-hide_banner', '-loglevel', 'error', '-y', *args], check=True)
def fixtures():
    OUT.mkdir(parents=True, exist_ok=True)
    src = 'aevalsrc=0.4*sin(2*PI*(440+110*floor(t))*t)|0.4*sin(2*PI*(330+55*floor(t))*t):s=44100:d={}'
    f = {'mp3': OUT / 'tone.mp3', 'aac': OUT / 'tone.aac'}
    if not f['mp3'].exists(): ffmpeg('-f', 'lavfi', '-i', src.format(10), '-c:a', 'libmp3lame', '-b:a', '128k', '-ac', '2', str(f['mp3']))
    if not f['aac'].exists(): ffmpeg('-f', 'lavfi', '-i', src.format(4), '-c:a', 'aac', '-b:a', '96k', '-ac', '2', '-f', 'adts', str(f['aac']))
    for k, codec in (('mp3', ['-c:a', 'mp3']), ('aac', [])):   # reference decodes; 'mp3' = FFmpeg's fixed-point decoder, as in the player
        ref = OUT / f'{k}-ref.pcm'
        if not ref.exists(): ffmpeg(*codec, '-i', str(f[k]), '-f', 's16le', '-ac', '2', '-ar', '44100', str(ref))
    return {k: v.read_bytes() for k, v in f.items()}, {k: np.frombuffer((OUT / f'{k}-ref.pcm').read_bytes(), '<i2').reshape(-1, 2) for k in f}

# ---------------------------------------------------------------- gateway
class Gateway:
    """Local stand-in for the ESP32 /stream passthrough. Each accepted connection takes the next step."""
    def __init__(self):
        self.srv = socket.socket(); self.srv.bind(('127.0.0.1', 0)); self.srv.listen(4); self.port = self.srv.getsockname()[1]
        self.steps = []; self.requests = []; self.sent = []; self.lock = threading.Lock()
        threading.Thread(target=self.run, daemon=True).start()
    def run(self):
        while True:
            try: c, _ = self.srv.accept()
            except OSError: return
            threading.Thread(target=self.serve, args=(c,), daemon=True).start()
    def serve(self, c):
        req = b''
        while b'\r\n\r\n' not in req:
            d = c.recv(4096)
            if not d: c.close(); return
            req += d
        with self.lock: step = self.steps.pop(0); self.requests.append(req.decode('latin-1'))
        kind = step[0]
        try:
            if kind == 'status': c.sendall(f'HTTP/1.0 {step[1]} No\r\nContent-Type: text/plain\r\n\r\nerror=x\n'.encode())
            elif kind == 'icy':
                _, body, metaint, titles = step; out = bytearray(b'ICY 200 OK\r\nicy-name:Test FM\r\nicy-br:128\r\ncontent-type:audio/mpeg\r\n'
                                                                 + f'icy-metaint:{metaint}\r\n\r\n'.encode()); n = 0
                for i in range(0, len(body), metaint):
                    out += body[i:i + metaint]
                    if i + metaint > len(body): break
                    m = titles.get(n, b''); n += 1
                    m += b'\0' * (-len(m) % 16); out += bytes([len(m) // 16]) + m
                self.sent.append(len(out)); c.sendall(bytes(out))
            elif kind == 'http':
                _, body, ctype = step
                c.sendall(f'HTTP/1.0 200 OK\r\nContent-Type: {ctype}\r\nContent-Length: {len(body)}\r\n\r\n'.encode() + body)
            c.shutdown(socket.SHUT_WR); time.sleep(0.2)
        except OSError: pass
        c.close()

# ---------------------------------------------------------------- CE process
class Heap:
    def __init__(s): s.next = HEAP; s.sizes = {}; s.free = {}
    def alloc(s, n):
        n = max(16, (n + 15) & ~15); lst = s.free.get(n)
        a = lst.pop() if lst else s.next
        if not lst: s.next += n
        if s.next > HEAP + HEAP_SIZE: raise MemoryError('emulated heap full')
        s.sizes[a] = n; return a
    def release(s, a):
        if a: s.free.setdefault(s.sizes.pop(a), []).append(a)

def d2(lo, hi): return struct.unpack('<d', struct.pack('<II', lo, hi))[0]
def split(x): lo, hi = struct.unpack('<II', struct.pack('<d', x)); return lo, hi

class CE:
    def __init__(self, exe, sc, gw):
        self.sc = sc; self.gw = gw; self.t0 = time.perf_counter(); self.skew = 0; self.handles = {}; self.next_h = 0x100
        self.maps = {}; self.ctl = 0; self.err = 0; self.wsaerr = 0; self.socks = {}; self.pcm = bytearray(); self.wave_fmt = None
        self.first_write = None; self.rx = 0; self.connects = []; self.titles = []; self.states = []; self.exited = False; self.final = None; self.stale = 0
        self.log = OUT / f'{sc.name}.log'; self.log.write_bytes(b''); self.calls = {}; self.events_done = set()
        pe = pefile.PE(str(exe)); img = pe.get_memory_mapped_image(); size = (pe.OPTIONAL_HEADER.SizeOfImage + 0xfff) & ~0xfff
        u = self.u = Uc(UC_ARCH_ARM, UC_MODE_ARM); u.ctl_set_cpu_model(UC_CPU_ARM_CORTEX_A8)
        u.mem_map(0x10000, size); u.mem_write(0x10000, img[:size])
        u.mem_map(THUNK, 0x100000); u.mem_write(THUNK, struct.pack('<I', 0xe12fff1e) * (0x100000 // 4))   # every thunk is "bx lr"
        u.mem_map(STACK, 0x100000); u.mem_map(HEAP, HEAP_SIZE); self.heap = Heap()
        self.thunks = {}
        for d in pe.DIRECTORY_ENTRY_IMPORT:
            for i in d.imports: self.put(i.address, self.thunk(i.name.decode()))
        u.hook_add(UC_HOOK_CODE, self.hook, begin=THUNK, end=THUNK + 0xfffff)
        u.reg_write(UC_ARM_REG_C1_C0_2, u.reg_read(UC_ARM_REG_C1_C0_2) | (0xf << 20)); u.reg_write(UC_ARM_REG_FPEXC, 0x40000000)
        u.reg_write(UC_ARM_REG_SP, STACK + 0xfff04); u.reg_write(UC_ARM_REG_LR, RET)
        self.entry = 0x10000 + pe.OPTIONAL_HEADER.AddressOfEntryPoint
    def thunk(self, name):
        for a, n in self.thunks.items():
            if n == name: return a
        a = THUNK + 4 * len(self.thunks); self.thunks[a] = name; return a
    # memory helpers
    def put(self, a, v): self.u.mem_write(a, struct.pack('<I', v & 0xffffffff))
    def get(self, a): return struct.unpack('<I', self.u.mem_read(a, 4))[0]
    def cstr(self, a):
        out = bytearray()
        while True:
            c = bytes(self.u.mem_read(a, 64)); k = c.find(0)
            if k >= 0: return bytes(out + c[:k])
            out += c; a += 64
    def wstr(self, a):
        out = []
        while True:
            c = struct.unpack('<H', self.u.mem_read(a, 2))[0]
            if not c: return ''.join(out)
            out.append(chr(c)); a += 2
    def now(self): return int((time.perf_counter() - self.t0) * 1000) + self.skew
    # control block (music-shared.h)
    def cget(self, off): return self.get(self.ctl + off)
    def command(self, c): self.put(self.ctl + 12, c); self.put(self.ctl + 8, self.cget(8) + 1)
    def title(self): return bytes(self.u.mem_read(self.ctl + 584, 192)).decode('utf-16-le').split('\0')[0]
    def tick(self):   # G Market side: viewer heartbeat and scripted commands
        if not self.ctl: return
        self.put(self.ctl + 540, self.now() | 1)
        st = self.cget(544)
        if self.cget(552) and not self.exited: self.stale = max(self.stale, self.now() - self.cget(552))   # player heartbeat age
        if not self.states or self.states[-1] != st: self.states.append(st)
        t = self.title()
        if t and (not self.titles or self.titles[-1] != t): self.titles.append(t)
        for i, (cond, cmd) in enumerate(self.sc.events):
            if i not in self.events_done and cond(self):
                self.events_done.add(i); self.command(cmd)
                if cmd == 7: self.final = st   # state when G Market quit the player
    def run(self, limit_s=600):
        try: self.u.emu_start(self.entry, RET, timeout=limit_s * 1000000)
        except UcError as e:
            pc = self.u.reg_read(UC_ARM_REG_PC); raise SystemExit(f'{self.sc.name}: emulation fault {e} at pc={pc:#x} lr={self.u.reg_read(UC_ARM_REG_LR):#x}')
        if not self.exited: raise SystemExit(f'{self.sc.name}: player did not exit (time limit)')
    def hook(self, u, a, size, _):
        name = self.thunks[a]; self.calls[name] = self.calls.get(name, 0) + 1
        sp = u.reg_read(UC_ARM_REG_SP); r = [u.reg_read(x) for x in (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3)]
        args = r + list(struct.unpack('<8I', u.mem_read(sp, 32)))
        f = getattr(self, 'f_' + name, None)
        if f is None: raise SystemExit(f'{self.sc.name}: unimplemented import {name}')
        v = f(*args)
        if isinstance(v, float): lo, hi = split(v); u.reg_write(UC_ARM_REG_R0, lo); u.reg_write(UC_ARM_REG_R1, hi)
        elif isinstance(v, tuple): u.reg_write(UC_ARM_REG_R0, v[0] & 0xffffffff); u.reg_write(UC_ARM_REG_R1, v[1] & 0xffffffff)
        elif v is not None: u.reg_write(UC_ARM_REG_R0, v & 0xffffffff)
    # ---- C runtime
    def f_malloc(self, n, *_): return self.heap.alloc(n)
    def f_free(self, p, *_): self.heap.release(p)
    def f_realloc(self, p, n, *_):
        if not p: return self.heap.alloc(n)
        old = self.heap.sizes[p]
        if n <= old: return p
        q = self.heap.alloc(n); self.u.mem_write(q, bytes(self.u.mem_read(p, old))); self.heap.release(p); return q
    def f_memcpy(self, d, s, n, *_):
        if n: self.u.mem_write(d, bytes(self.u.mem_read(s, n)))
        return d
    f_memmove = f_memcpy
    def f_memset(self, d, c, n, *_):
        if n: self.u.mem_write(d, bytes([c & 255]) * n)
        return d
    def f_memchr(self, s, c, n, *_): k = bytes(self.u.mem_read(s, n)).find(bytes([c & 255])); return s + k if k >= 0 else 0
    def f_strlen(self, s, *_): return len(self.cstr(s))
    def f_strcmp(self, a, b, *_): x, y = self.cstr(a), self.cstr(b); return (x > y) - (x < y)
    def f_strncmp(self, a, b, n, *_): x, y = self.cstr(a)[:n], self.cstr(b)[:n]; return (x > y) - (x < y)
    def f_strchr(self, s, c, *_):
        b = self.cstr(s) + b'\0'; k = b.find(bytes([c & 255])); return s + k if k >= 0 else 0
    def f_strrchr(self, s, c, *_):
        b = self.cstr(s) + b'\0'; k = b.rfind(bytes([c & 255])); return s + k if k >= 0 else 0
    def f_strstr(self, s, n, *_): k = self.cstr(s).find(self.cstr(n)); return s + k if k >= 0 else 0
    def f_strcpy(self, d, s, *_): self.u.mem_write(d, self.cstr(s) + b'\0'); return d
    def f_strspn(self, s, set_, *_):
        b, c = self.cstr(s), set(self.cstr(set_)); n = 0
        while n < len(b) and b[n] in c: n += 1
        return n
    def f_strcspn(self, s, set_, *_):
        b, c = self.cstr(s), set(self.cstr(set_)); n = 0
        while n < len(b) and b[n] not in c: n += 1
        return n
    def _num(self, s, endp, base, rx):
        b = self.cstr(s); m = re.match(rx, b)
        if endp: self.put(endp, s + (m.end() if m else 0))
        return m
    def f_strtol(self, s, endp, base, *_):
        m = self._num(s, endp, base, rb'\s*[+-]?(0[xX][0-9a-fA-F]+|[0-9]+)' if base in (0, 16) else rb'\s*[+-]?[0-9]+')
        return int(m.group(0).strip(), 0 if base == 0 and not re.match(rb'\s*[+-]?0[0-7]', m.group(0)) else base or 10) if m else 0
    f_strtoul = f_strtol
    def f_atoi(self, s, *_): return self.f_strtol(s, 0, 10)
    def f_strtod(self, s, endp, *_):
        m = self._num(s, endp, 0, rb'\s*[+-]?(inf|nan|[0-9]*\.?[0-9]+([eE][+-]?[0-9]+)?)')
        return float(m.group(0)) if m else 0.0
    def f__vsnprintf(self, buf, n, fmt, ap, *_):
        f = self.cstr(fmt); out = bytearray(); i = 0
        def a32():
            nonlocal ap; v = self.get(ap); ap += 4; return v
        def a64():
            nonlocal ap; ap = (ap + 7) & ~7; v = self.get(ap) | self.get(ap + 4) << 32; ap += 8; return v
        for m in re.finditer(rb'%([-+ #0]*)(\*|\d+)?(?:\.(\*|\d+))?(hh|h|ll|l|z|j|t|I64)?([diuxXoscpfFeEgG%])|[^%]+', f):
            if not m.group(0).startswith(b'%'): out += m.group(0); continue
            flags, width, prec, ln, conv = m.groups()
            if conv == b'%': out += b'%'; continue
            if width == b'*': width = str(a32()).encode()
            if prec == b'*': prec = str(a32()).encode()
            spec = b'%' + flags + (width or b'') + (b'.' + prec if prec is not None else b'')
            if conv in b'fFeEgG': v = d2(*struct.unpack('<II', struct.pack('<Q', a64()))); out += (spec + conv) % v
            elif conv == b's': p = a32(); out += (spec + b's') % (self.cstr(p) if p else b'(null)')
            elif conv == b'c': out += (spec + b'c') % (a32() & 255)
            elif conv == b'p': out += b'0x%08x' % a32()
            else:
                v = a64() if ln in (b'll', b'I64', b'j') else a32()
                bits = 64 if ln in (b'll', b'I64', b'j') else 32
                if conv in b'di' and v >> (bits - 1): v -= 1 << bits
                out += (spec + (b'd' if conv in b'diu' else conv)) % v
        if len(out) >= n:
            self.u.mem_write(buf, bytes(out[:n])); return -1
        self.u.mem_write(buf, bytes(out) + b'\0'); return len(out)
    def f_qsort(self, *a): raise SystemExit('qsort called (needs an ARM comparator)')
    def f_sscanf(self, s, fmt, *a):   # %d / %u / %x only (FFmpeg: encoder-version strings)
        txt, f = self.cstr(s), self.cstr(fmt); rx = b''; kinds = []
        for m in re.finditer(rb'%([dux])|([^%]+)', f):
            if m.group(1): rx += rb'\s*([+-]?[0-9]+)' if m.group(1) != b'x' else rb'\s*([0-9a-fA-F]+)'; kinds.append(m.group(1))
            else: rx += re.escape(m.group(2))
        n = 0; mm = re.match(rx, txt)   # all-or-nothing (C would count partial matches; FFmpeg only tests == 2)
        if not mm: return 0
        for i, k in enumerate(kinds): self.put(a[i], int(mm.group(i + 1), 16 if k == b'x' else 10)); n += 1
        return n
    def f_fopen(self, *a): return 0
    def f_fclose(self, *a): return 0
    def f_fgets(self, *a): return 0
    def f_fread(self, *a): return 0
    def f_setvbuf(self, *a): return 0
    # math (softfp: doubles in register pairs)
    def _m1(fn): return lambda self, lo, hi, *_: float(fn(d2(lo, hi)))
    def _m2(fn): return lambda self, a, b, c, d, *_: float(fn(d2(a, b), d2(c, d)))
    f_floor = _m1(math.floor); f_ceil = _m1(math.ceil); f_sqrt = _m1(math.sqrt); f_fabs = _m1(math.fabs); f_atan = _m1(math.atan)
    f_sin = _m1(math.sin); f_cos = _m1(math.cos); f_tan = _m1(math.tan); f_acos = _m1(math.acos); f_asin = _m1(math.asin)
    f_sinh = _m1(math.sinh); f_cosh = _m1(math.cosh); f_tanh = _m1(math.tanh); f_exp = _m1(math.exp)
    f_log = _m1(lambda x: math.log(x) if x > 0 else -math.inf); f_log10 = _m1(lambda x: math.log10(x) if x > 0 else -math.inf)
    f_pow = _m2(lambda x, y: math.pow(x, y)); f_fmod = _m2(math.fmod); f_atan2 = _m2(math.atan2)
    def f_ldexp(self, lo, hi, e, *_): return math.ldexp(d2(lo, hi), e - (1 << 32) if e >> 31 else e)
    def f_frexp(self, lo, hi, p, *_): m, e = math.frexp(d2(lo, hi)); self.put(p, e); return m
    def f___i64tod(self, lo, hi, *_): v = lo | hi << 32; return float(v - (1 << 64) if hi >> 31 else v)
    def f___u64tod(self, lo, hi, *_): return float(lo | hi << 32)
    # ---- kernel
    def f_GetTickCount(self, *_): self.tick(); return self.now()
    def f_Sleep(self, ms, *_): self.skew += ms; self.tick()
    def f_ExitThread(self, *_): self.exited = True; self.u.emu_stop()
    def f_GetLastError(self, *_): return self.err
    def f_CreateMutexW(self, *_): self.err = 0; return 0x55
    def f_SetThreadPriority(self, *_): return 1
    def f_OutputDebugStringW(self, *_): return 0
    def f_RaiseException(self, code, *_): raise SystemExit(f'{self.sc.name}: RaiseException {code:#x}')
    def f_CreateFileMappingW(self, h, sa, prot, hi, lo, name, *_):
        n = self.wstr(name); self.maps.setdefault(n, [lo, 0]); self.next_h += 1; self.handles[self.next_h] = ('map', n); return self.next_h
    def f_MapViewOfFile(self, h, *_):
        n = self.handles[h][1]; m = self.maps[n]
        if not m[1]:
            m[1] = self.heap.alloc(m[0]); self.u.mem_write(m[1], b'\0' * m[0])
            if n == 'AzeraMusic.Control.v1':
                self.ctl = m[1]; p = self.sc.path.encode('utf-16-le') + b'\0\0'
                self.u.mem_write(self.ctl + 16, p); self.put(self.ctl + 12, 1); self.put(self.ctl + 8, 1); self.put(self.ctl + 540, self.now() | 1)
        return m[1]
    def f_GetModuleFileNameW(self, h, buf, n, *_):
        s = '\\DiskA3\\GMarket\\AzeraMusic.exe'; self.u.mem_write(buf, s.encode('utf-16-le') + b'\0\0'); return len(s)
    def f_CreateDirectoryW(self, *_): return 1
    def f_CreateFileW(self, path, access, share, sa, disp, flags, tmpl, *_):
        p = self.wstr(path)
        if p == '\\DiskA3\\GMarket\\car-key.txt': obj = {'data': (CAR_KEY + '\r\n').encode(), 'pos': 0}
        elif p == '\\DiskB\\GMarketLogs\\AzeraMusic.log': obj = {'log': True, 'pos': 0}
        elif p in self.sc.files: obj = {'data': self.sc.files[p], 'pos': 0}
        else: self.err = 2; return 0xffffffff
        if obj.get('log') and disp == 2: self.log.write_bytes(b'')
        self.next_h += 1; self.handles[self.next_h] = obj; self.err = 0; return self.next_h
    def f_ReadFile(self, h, buf, n, got, ov, *_):
        o = self.handles[h]; d = o['data'][o['pos']:o['pos'] + n]; o['pos'] += len(d)
        if d: self.u.mem_write(buf, d)
        if got: self.put(got, len(d))
        return 1
    def f_WriteFile(self, h, buf, n, got, ov, *_):
        o = self.handles[h]
        with self.log.open('ab') as f: f.write(bytes(self.u.mem_read(buf, n)))
        if got: self.put(got, n)
        return 1
    def f_SetFilePointer(self, h, off, hi, method, *_):
        o = self.handles[h]
        if 'log' in o: return self.log.stat().st_size
        off = off - (1 << 32) if off >> 31 else off
        o['pos'] = max(0, off + (0 if method == 0 else o['pos'] if method == 1 else len(o['data']))); return o['pos']
    def f_GetFileSize(self, h, hi, *_):
        o = self.handles[h]; return self.log.stat().st_size if 'log' in o else len(o['data'])
    def f_CloseHandle(self, h, *_): self.handles.pop(h, None); return 1
    def f_FindFirstFileW(self, pattern, fd, *_):
        names = [p.rsplit('\\', 1)[1] for p in self.sc.files]
        if not names: self.err = 2; return 0xffffffff
        self.u.mem_write(fd, b'\0' * 40 + names[0].encode('utf-16-le') + b'\0\0'); self.put(fd, 0x20); return 0x77
    def f_FindNextFileW(self, *_): return 0
    def f_FindClose(self, *_): return 1
    # ---- waveOut
    def f_waveOutGetNumDevs(self, *_): return 2
    def f_waveOutOpen(self, ph, dev, fmt, *_):
        tag, ch, rate = struct.unpack('<HHI', self.u.mem_read(fmt, 8)); self.wave_fmt = (dev, rate, ch); self.put(ph, 0x5a5a); return 0
    def f_waveOutPrepareHeader(self, h, hdr, *_): self.put(hdr + 16, self.get(hdr + 16) | 2); return 0
    def f_waveOutUnprepareHeader(self, h, hdr, *_): self.put(hdr + 16, self.get(hdr + 16) & ~2); return 0
    def f_waveOutWrite(self, h, hdr, *_):   # played at once: the "speaker" never holds buffers
        if self.first_write is None: self.first_write = {'rx': self.rx, 'connects': len(self.connects), 't': self.now()}
        self.pcm += bytes(self.u.mem_read(self.get(hdr), self.get(hdr + 4))); self.put(hdr + 16, self.get(hdr + 16) | 1); self.tick(); return 0
    def f_waveOutReset(self, *_): return 0
    def f_waveOutClose(self, *_): return 0
    def f_waveOutPause(self, *_): return 0
    def f_waveOutRestart(self, *_): return 0
    def f_waveOutGetPosition(self, *_): return 1
    # ---- ws2.dll (loaded with LoadLibraryW / GetProcAddressW)
    def f_LoadLibraryW(self, name, *_): return 0x7700 if self.wstr(name).lower() == 'ws2.dll' else 0
    def f_GetProcAddressW(self, h, name, *_): return self.thunk('ws_' + self.wstr(name)) if h == 0x7700 else 0
    def f_ws_WSAStartup(self, *_): return 0
    def f_ws_WSAGetLastError(self, *_): return self.wsaerr
    def f_ws_socket(self, af, ty, proto, *_):
        assert (af, ty, proto) == (2, 1, 6); s = 0x400 + len(self.socks) * 4; self.socks[s] = None; return s
    def f_ws_ioctlsocket(self, s, cmd, p, *_): return 0
    def f_ws_connect(self, s, sa, n, *_):
        fam, port, addr = struct.unpack('<H2s4s', self.u.mem_read(sa, 8)); port = struct.unpack('>H', port)[0]
        assert (fam, port, socket.inet_ntoa(addr)) == (2, 8080, '10.77.0.1'), (fam, port, addr)
        self.connects.append(self.now())
        if self.sc.refuse.pop(0) if self.sc.refuse else False: self.wsaerr = 10061; return 0xffffffff
        if len(self.connects) > self.sc.max_connects: raise SystemExit(f'{self.sc.name}: unexpected connection {len(self.connects)}')
        self.socks[s] = socket.create_connection(('127.0.0.1', self.gw.port), timeout=5); self.socks[s].settimeout(None); return 0
    def _set(self, p):
        if not p: return []
        n = self.get(p); return [self.get(p + 4 + 4 * i) for i in range(n)]
    def _wset(self, p, fds):
        if p: self.put(p, len(fds)); [self.put(p + 4 + 4 * i, f) for i, f in enumerate(fds)]
    def f_ws_select(self, n, rp, wp, ep, tv, *_):
        r, w, e = self._set(rp), self._set(wp), self._set(ep)
        t = None if not tv else self.get(tv) + self.get(tv + 4) / 1e6
        live = lambda fds: [self.socks[f] for f in fds if self.socks.get(f)]
        rr, ww, ee = select.select(live(r), live(w), live(e), t) if live(r) or live(w) or live(e) else ([], [], [])
        back = {v: k for k, v in self.socks.items() if v}
        rr, ww, ee = [back[x] for x in rr], [back[x] for x in ww], [back[x] for x in ee]
        self._wset(rp, rr); self._wset(wp, ww); self._wset(ep, ee); self.tick(); return len(rr) + len(ww) + len(ee)
    def f_ws_send(self, s, buf, n, fl, *_):
        data = bytes(self.u.mem_read(buf, n)); self.socks[s].sendall(data); return n
    def f_ws_recv(self, s, buf, n, fl, *_):
        try: d = self.socks[s].recv(n)
        except OSError: self.wsaerr = 10054; return 0xffffffff
        if d: self.u.mem_write(buf, d)
        self.rx += len(d); return len(d)
    def f_ws_closesocket(self, s, *_):
        if self.socks.get(s): self.socks[s].close()
        self.socks[s] = None; return 0

# ---------------------------------------------------------------- scenarios
class Scenario:
    def __init__(self, name, path, steps=(), refuse=(), files=None, events=(), max_connects=0):
        self.name, self.path, self.steps, self.refuse, self.files, self.events, self.max_connects = name, path, list(steps), list(refuse), files or {}, list(events), max_connects

def pcm_of(ce): return np.frombuffer(bytes(ce.pcm), '<i2').reshape(-1, 2)
def snr_db(got, ref):
    """Best alignment of got against ref (+-3000 frames); SNR of the overlap."""
    best = None; g = got[:RATE * 3].astype(np.float64); r0 = ref.astype(np.float64)
    for off in range(-3000, 3001, 1):
        a, b = (g[off:], r0) if off >= 0 else (g, r0[-off:])
        m = min(len(a), len(b), RATE * 3)
        if m < RATE: continue
        err = np.sum((a[:m] - b[:m]) ** 2)
        if best is None or err < best[0]: best = (err, off, m)
        if err == 0: break
    err, off, m = best; a = (g[off:] if off >= 0 else g)[:m]; sig = np.sum(a ** 2)
    return (99.0 if err == 0 else 10 * math.log10(sig / err)), off

def check(name, ok, detail=''):
    print(f'  [{"PASS" if ok else "FAIL"}] {name}' + (f' ({detail})' if detail else '')); return ok

def main():
    sys.stdout.reconfigure(encoding='utf-8', errors='replace')
    ap = argparse.ArgumentParser(); ap.add_argument('--exe', default=str(EXE)); ap.add_argument('--before', default=None, help='AzeraMusic.exe built before the stream change (file playback must match)')
    ap.add_argument('scenarios', nargs='*', default=['radio', 'refused', 'podcast', 'file']); a = ap.parse_args()
    media, ref = fixtures(); mp3 = media['mp3']; results = {}; ok = True
    br = 128000 // 8; cut = br * 6   # 6 s of the 128 kbps file
    for name in a.scenarios:
        gw = Gateway(); print(f'{name}:')
        if name == 'radio':
            evil = b"StreamTitle='Artist One - Song A';StreamUrl='\xff\xfb\x90\x64\xff\xfb';"
            gw.steps = [('icy', mp3[:cut], 8192, {0: b"StreamTitle='Artist One - Song A';", 3: evil}),
                        ('status', 503),
                        ('icy', mp3[cut:cut + br * 3], 16000, {1: "StreamTitle='Café Two - Song B';".encode()})]
            sc = Scenario(name, URL, refuse=[False, False, True, False], max_connects=4,
                          events=[(lambda ce: len(ce.pcm) > RATE * 4, 5),                     # NEXT after 1 s of audio: ignored
                                  (lambda ce: ce.ctl and ce.cget(544) == 5, 7)])             # ERROR -> QUIT
        elif name == 'refused':
            gw.steps = [('status', 401)]
            sc = Scenario(name, URL, max_connects=1, events=[(lambda ce: ce.ctl and ce.cget(544) == 5 and ce.now() - ce.connects[0] > 30000, 7)])
        elif name == 'podcast':
            gw.steps = [('http', media['aac'], 'application/octet-stream')]
            sc = Scenario(name, 'http://pod.example/ep1.aac', max_connects=1, events=[(lambda ce: ce.ctl and ce.cget(544) == 4, 7)])
        elif name == 'file':
            sc = Scenario(name, '\\DiskA3\\Music\\tone.mp3', files={'\\DiskA3\\Music\\tone.mp3': mp3}, events=[(lambda ce: ce.ctl and ce.cget(544) == 4, 7)])
        else: raise SystemExit('unknown scenario ' + name)
        t = time.time(); ce = CE(a.exe, sc, gw); ce.run(); took = time.time() - t
        got = pcm_of(ce); log = ce.log.read_text('latin-1')
        print(f'  ran {took:.1f} s, {len(got) / RATE:.2f} s of audio, wave {ce.wave_fmt}, states {ce.states}, connects at {ce.connects}')
        r = {'seconds': round(took, 1), 'audio_s': round(len(got) / RATE, 2), 'states': ce.states, 'titles': ce.titles, 'connects_ms': ce.connects, 'first_write': ce.first_write, 'final_state': ce.final, 'max_heartbeat_age_ms': ce.stale, 'error': ce.cget(548), 'requests': gw.requests}
        ok &= check('player heartbeat never older than 4 s', ce.stale < 4000, f'max {ce.stale} ms')
        if name == 'radio':
            req = gw.requests[0].split('\r\n')
            ok &= check('request line', req[0] == 'GET /stream?url=http%3A%2F%2Fradio.example%3A8000%2Flive%3Fa%3D1%26b%3D2 HTTP/1.0', req[0])
            ok &= check('car key and ICY headers', f'X-Car-Key: {CAR_KEY}' in req and 'Icy-MetaData: 1' in req)
            ok &= check('same request on every connection', all(x == gw.requests[0] for x in gw.requests), f'{len(gw.requests)} requests')
            ok &= check('exactly 1 + 3 connection attempts', len(ce.connects) == 4, str(len(ce.connects)))
            g = [b - a_ for a_, b in zip(ce.connects, ce.connects[1:])]
            ok &= check('backoff 1 s / 4 s / 10 s', len(g) == 3 and g[1] >= 4000 and g[2] >= 10000 and g[1] < 9000 and g[2] < 16000, f'gaps {g} ms')
            fw = ce.first_write or {}
            ok &= check('~2 s buffered before wave output', fw.get('rx', 0) >= 2 * br and fw.get('connects') == 1, f"{fw.get('rx')} bytes received at first waveOutWrite (2 s = {2 * br})")
            s, off = snr_db(got, ref['mp3'])
            ok &= check('decoded PCM matches reference (metadata stripped)', s > 60, f'SNR {s:.1f} dB at offset {off}')
            ok &= check('audio from both good connections', 8.0 < len(got) / RATE < 9.6, f'{len(got) / RATE:.2f} s')
            ok &= check('StreamTitle published, UTF-8 decoded', ce.titles[:1] == ['Artist One - Song A'] and ce.titles[-1] == 'Café Two - Song B', str(ce.titles))
            ok &= check('station name as artist', bytes(ce.u.mem_read(ce.ctl + 776, 192)).decode('utf-16-le').split('\0')[0] == 'Test FM')
            ok &= check('NEXT ignored', 'command 5 ignored' in log and len(gw.requests) == 3)
            ok &= check('ERROR after the 3rd reconnect', ce.final == 5 and ce.cget(548) == 10054 and 'out of reconnects' in log, f'error {ce.cget(548)}')
        elif name == 'refused':
            ok &= check('401 -> ERROR, never retried', ce.final == 5 and ce.cget(548) == 401 and len(ce.connects) == 1, f'error {ce.cget(548)}, {len(ce.connects)} connections over {ce.now() - ce.connects[0]} ms')
        elif name == 'podcast':
            ok &= check('ADTS-AAC found by probing', 'stream format aac' in log)
            s, off = snr_db(got, ref['aac'])
            ok &= check('decoded PCM matches reference', s > 40, f'SNR {s:.1f} dB at offset {off}')
            ok &= check('played to the end, ENDED', ce.final == 4 and abs(len(got) - len(ref['aac'])) < 4096, f'{len(got)} vs {len(ref["aac"])} frames')
            ok &= check('no reconnect after a complete body', len(ce.connects) == 1)
            r['duration_ms'] = ce.cget(560)
            ok &= check('duration from Content-Length', 3000 < ce.cget(560) < 5000, f'{ce.cget(560)} ms')
        elif name == 'file':
            s, off = snr_db(got, ref['mp3'])
            ok &= check('file decodes as before (reference)', s > 60 and ce.final == 4 and abs(len(got) - len(ref['mp3'])) < 4096, f'SNR {s:.1f} dB, {len(got)} vs {len(ref["mp3"])} frames')
            ok &= check('no network for files', not ce.connects and 'LoadLibraryW' not in ce.calls)
            if a.before:
                old = CE(a.before, Scenario(name, sc.path, files=sc.files, events=sc.events), gw); old.run()
                ok &= check('identical PCM to the build before the change', bytes(old.pcm) == bytes(ce.pcm), f'{len(old.pcm)} vs {len(ce.pcm)} bytes')
        results[name] = r
    (OUT / 'results.json').write_text(json.dumps(results, indent=1, ensure_ascii=False), encoding='utf-8')
    print('ALL PASS' if ok else 'FAILURES'); sys.exit(0 if ok else 1)

if __name__ == '__main__': main()
