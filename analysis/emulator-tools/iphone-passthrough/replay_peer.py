"""Replay peer for the phys-host emulator: a recorded-descriptor iPhone model. No hardware.

Answers EP0 from recorded descriptor files. Bulk OUT is dropped; bulk IN never answers.
Phone behaviour modelled from measurements on the owner's iPhone 13 / iOS 18.7.8:
  * vendor 0x52 enable (wIndex 2, OUT 0x40 or IN 0xC0 form) -> phone disconnects and
    reconnects ~1.5 s later exposing the capture configuration (5 configs);
  * in capture mode, the first port reset after reconnecting is the normal enumeration
    reset; a further reset drops the phone back to normal mode (disconnect, 4 configs).
    (Measured: one reset after Windows had enumerated it reverted it. Whether a second
    reset *during* enumeration also reverts it is assumed here, not yet measured.)
  python replay_peer.py <normal.json> [--capture <capture.json>] [--port 47123]
"""
import argparse, json, socket, struct, threading, time
HDR = struct.Struct('<BBBBII')
ap = argparse.ArgumentParser(); ap.add_argument('desc'); ap.add_argument('--capture'); ap.add_argument('--port', type=int, default=47123)
a = ap.parse_args()

def load(path):
    D = json.load(open(path))
    return dict(D=D, dev=bytes.fromhex(D['device']), cfgs=[bytes.fromhex(c) for c in D['configs']],
                strings={int(k): bytes.fromhex(v) if v else b'\x1a\x03' + 'AZERAREPLAY0'.encode('utf-16-le') for k, v in D['strings'].items()})
NORMAL = load(a.desc); CAPTURE = load(a.capture) if a.capture else None
S = dict(mode='normal', config=0, resets=0, counting=False)
lock = threading.Lock(); conn = [None]
def log(*m): print(time.strftime('%X'), *m, flush=True)

def send(op, ident=0, st=0, data=b''):
    with lock:
        if conn[0]: conn[0].sendall(HDR.pack(op, 0, st, 0, ident, len(data)) + data)

def reconnect(mode, delay):
    def run():
        S['counting'] = False; send(0x11); log('DETACH (phone re-enumerating)')
        time.sleep(delay); S.update(mode=mode, config=0, resets=0, counting=True)
        send(0x10, 0, 0, f'replay {mode}'.encode()); log('ATTACH in', mode.upper(), 'mode')
    threading.Thread(target=run, daemon=True).start()

def control(setup, out):
    t, r, v, i, n = struct.unpack('<BBHHH', setup); P = CAPTURE if (S['mode'] == 'capture' and CAPTURE) else NORMAL
    if t == 0x80 and r == 6:
        kind, idx = v >> 8, v & 255
        if kind == 1: return P['dev'][:n]
        if kind == 2 and idx < len(P['cfgs']): return P['cfgs'][idx][:n]
        if kind == 3 and idx in P['strings']: return P['strings'][idx][:n]
        if kind == 6 and P['D'].get('qualifier'): return bytes.fromhex(P['D']['qualifier'])[:n]
        return None
    if t == 0 and r == 9: S['config'] = v; log('SET_CONFIGURATION', v, '(capture interface active!)' if S['mode'] == 'capture' and v == len(P['cfgs']) else ''); return b''
    if t == 0x80 and r == 8: return bytes([S['config']])
    if t == 0x80 and r == 0: return b'\x00\x00'
    if t == 0xc0 and r == 0x45 and P['D'].get('get_mode'): return bytes.fromhex(P['D']['get_mode'])[:n]
    if r == 0x52 and t in (0x40, 0xc0):
        if CAPTURE and i == 2 and S['mode'] == 'normal': log('ENABLE capture request'); reconnect('capture', 1.5)
        elif CAPTURE and i == 0 and S['mode'] == 'capture': log('DISABLE capture request'); reconnect('normal', 1.5)
        return b'' if t == 0x40 else b'\x00'
    if t == 1 and r == 11: return b''
    if t == 2 and r == 1: return b''
    return None

def on_reset():
    if not S['counting']: return
    S['resets'] += 1; log(f'port reset #{S["resets"]} since attach ({S["mode"]} mode)')
    if S['mode'] == 'capture' and S['resets'] >= 2:
        log('extra reset in capture mode -> phone drops back to NORMAL mode'); reconnect('normal', 1.0)

srv = socket.socket(); srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1); srv.bind(('127.0.0.1', a.port)); srv.listen(1)
log('replay peer listening', a.port, '(capture model on)' if CAPTURE else '')
while True:
    c, _ = srv.accept(); c.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1); conn[0] = c; log('emulator connected')
    S.update(mode='normal', config=0, resets=0, counting=True); send(0x10, 0, 0, b'replay normal')
    buf = b''
    try:
        while True:
            chunk = c.recv(65536)
            if not chunk: break
            buf += chunk
            while len(buf) >= HDR.size:
                op, ep, st, fl, ident, n = HDR.unpack_from(buf)
                if len(buf) < HDR.size + n: break
                data = buf[HDR.size:HDR.size + n]; buf = buf[HDR.size + n:]
                if op == 1:
                    rep = control(data[:8], data[8:]); log('CTRL', data[:8].hex(), '->', 'STALL' if rep is None else rep.hex()[:40])
                    send(1, ident, 1 if rep is None else 0, rep or b'')
                elif op == 4: on_reset()
    except OSError: pass
    conn[0] = None; log('emulator disconnected'); c.close()
