#!/usr/bin/env python3
"""WSL side of the physical USB passthrough for the CE emulator.

Run as root inside WSL after `usbipd attach --wsl --busid <id> --auto-attach`.
Listens on TCP; the emulator's MUSB model connects and forwards endpoint-zero
requests and bulk/interrupt packets to the real Apple device via libusb.

Wire header (little endian): u8 op, u8 ep, u8 status, u8 flags, u32 id, u32 len
  op 1 control  : payload setup[8] + OUT data      -> reply op1, status 0 ok / 1 stall
  op 2 out      : payload packet (may be empty=ZLP) -> reply only on failure
  op 3 want in  : payload u16 max                   -> reply op3 data, flags bit0 = short/ZLP terminated
  op 0x10 attached / 0x11 detached (helper -> emulator)
"""
import argparse, importlib, json, queue, socket, struct, sys, threading, time
import usb.core, usb.util
LIBUSB0 = None  # Windows: path to libusb0.dll (iPhoneMirror's filter driver); None = Linux/libusb1

def find_apple(pid=None):
    kw = dict(idVendor=APPLE)
    if pid: kw['custom_match'] = lambda d: d.idProduct == pid
    if LIBUSB0:
        # One backend for the whole process: reloading the module would null the
        # library handle under devices other threads are still using. find()
        # rescans the bus each call; always use the fresh device object it returns.
        global _BACKEND
        if _BACKEND is None:
            import usb.backend.libusb0 as L0
            _BACKEND = L0.get_backend(find_library=lambda _: LIBUSB0)
        kw['backend'] = _BACKEND
    return usb.core.find(**kw)
_BACKEND = None

HDR = struct.Struct('<BBBBII')
APPLE = 0x05AC
log_lock = threading.Lock()
def log(*a):
    with log_lock:
        print(time.strftime('%H:%M:%S'), *a, flush=True)

class Device:
    def __init__(self, dev):
        self.dev = dev; self.claimed = set(); self.lock = threading.Lock()
        for cfg in dev:
            for intf in cfg:
                try:
                    if dev.is_kernel_driver_active(intf.bInterfaceNumber):
                        dev.detach_kernel_driver(intf.bInterfaceNumber); log('detached kernel driver from interface', intf.bInterfaceNumber)
                except (usb.core.USBError, NotImplementedError):
                    pass
    def release_all(self):
        for i in list(self.claimed):
            try: usb.util.release_interface(self.dev, i)
            except usb.core.USBError: pass
        self.claimed.clear()
    def claim_for_endpoint(self, ep):
        try: cfg = self.dev.get_active_configuration()
        except usb.core.USBError: return
        for intf in cfg:
            if any(e.bEndpointAddress == ep for e in intf):
                n = intf.bInterfaceNumber
                if n not in self.claimed:
                    try:
                        if self.dev.is_kernel_driver_active(n): self.dev.detach_kernel_driver(n)
                    except (usb.core.USBError, NotImplementedError): pass
                    usb.util.claim_interface(self.dev, n); self.claimed.add(n)
                return
    def control(self, setup, out):
        t, r, v, i, n = struct.unpack('<BBHHH', setup)
        with self.lock:
            if t == 0 and r == 9:      # SET_CONFIGURATION: let the kernel know
                self.release_all()
                if v: self.dev.set_configuration(v)
                else: self.dev.ctrl_transfer(0, 9, 0, 0)
                return b''
            if t == 1 and r == 11:     # SET_INTERFACE
                if i not in self.claimed:
                    usb.util.claim_interface(self.dev, i); self.claimed.add(i)
                self.dev.set_interface_altsetting(interface=i, alternate_setting=v); return b''
            if t == 2 and r == 1 and v == 0:  # CLEAR_FEATURE(ENDPOINT_HALT)
                self.claim_for_endpoint(i & 0xff); self.dev.clear_halt(i & 0xff); return b''
            if t & 0x80:
                return bytes(self.dev.ctrl_transfer(t, r, v, i, n, timeout=5000))
            self.dev.ctrl_transfer(t, r, v, i, bytes(out), timeout=5000); return b''

class Session:
    def __init__(self, conn, args):
        self.conn = conn; self.args = args; self.send_lock = threading.Lock(); self.dev = None
        self.gen = 0; self.alive = True; self.outq = {}; self.inbusy = set(); self.stats = dict(ctrl=0, out=0, outbytes=0, inreq=0, inbytes=0)
    def send(self, op, ep, status, flags, ident, data=b''):
        with self.send_lock:
            try: self.conn.sendall(HDR.pack(op, ep, status, flags, ident, len(data)) + data)
            except OSError: self.alive = False
    def find(self):
        return find_apple(self.args.pid)
    def watcher(self):
        present = False; addr = None
        if self.args.attach_delay: log(f'holding the phone back for {self.args.attach_delay:.0f} s (let the head-unit app start first)'); time.sleep(self.args.attach_delay)
        while self.alive:
            dev = None
            try: dev = self.find()
            except (usb.core.USBError, ValueError): pass
            if dev is not None and present and dev.address != addr:
                # Re-enumerated between polls (e.g. capture-mode switch): report a detach first.
                present = False; self.gen += 1; self.dev = None; self.outq.clear()
                log('DETACH (re-enumerated)'); self.send(0x11, 0, 0, 0, self.gen)
            if dev is not None and not present:
                try:
                    self.dev = Device(dev); self.gen += 1; present = True; addr = dev.address
                    info = f'{dev.idVendor:04x}:{dev.idProduct:04x} bus{dev.bus} addr{dev.address}'
                    log('ATTACH', info); self.send(0x10, 0, 0, 0, self.gen, info.encode())
                except usb.core.USBError as e:
                    log('attach failed', e)
            elif dev is None and present:
                present = False; self.gen += 1; self.dev = None; self.outq.clear()
                log('DETACH'); self.send(0x11, 0, 0, 0, self.gen)
            time.sleep(0.25)
    def out_worker(self, ep, q, gen):
        while self.alive and gen == self.gen:
            try: ident, data = q.get(timeout=0.5)
            except queue.Empty: continue
            dev = self.dev
            if dev is None: continue
            try:
                dev.claim_for_endpoint(ep)
                dev.dev.write(ep, data, timeout=5000); self.stats['out'] += 1; self.stats['outbytes'] += len(data)
            except usb.core.USBError as e:
                log(f'OUT ep{ep:02x} error', e); self.send(2, ep, 1 if e.errno == 32 else 2, 0, ident)
    def want_in(self, ep, maxp, ident, gen):
        size = max(maxp, 512) * 32 if maxp >= 64 else maxp
        while self.alive and gen == self.gen:
            dev = self.dev
            if dev is None: return
            try:
                dev.claim_for_endpoint(ep)
                data = bytes(dev.dev.read(ep, size, timeout=1000))
                self.stats['inreq'] += 1; self.stats['inbytes'] += len(data)
                if self.args.verbose: log(f'IN ep{ep:02x} {len(data)} bytes')
                self.send(3, ep, 0, 1 if len(data) < size else 0, ident, data); return
            except usb.core.USBTimeoutError:
                continue
            except usb.core.USBError as e:
                # libusb1 reports ETIMEDOUT (110); libusb0 on Windows only says "timeout" in the text.
                if e.errno == 110 or 'timeout' in str(e).lower(): continue
                log(f'IN ep{ep:02x} error', e); self.send(3, ep, 1 if e.errno == 32 else 3, 0, ident); return
        self.inbusy.discard(ep)
    def run(self):
        threading.Thread(target=self.watcher, daemon=True).start()
        threading.Thread(target=self.stat_loop, daemon=True).start()
        buf = b''
        while self.alive:
            try: chunk = self.conn.recv(65536)
            except OSError: break
            if not chunk: break
            buf += chunk
            while len(buf) >= HDR.size:
                op, ep, st, fl, ident, n = HDR.unpack_from(buf)
                if len(buf) < HDR.size + n: break
                data = buf[HDR.size:HDR.size + n]; buf = buf[HDR.size + n:]
                self.handle(op, ep, ident, data)
        self.alive = False; log('emulator disconnected')
    def handle(self, op, ep, ident, data):
        dev = self.dev
        if op == 1:
            setup, out = data[:8], data[8:]
            if dev is None: self.send(1, 0, 2, 0, ident); return
            try:
                reply = dev.control(setup, out); self.stats['ctrl'] += 1
                if self.args.verbose or setup[1] in (9, 11, 0x52, 0x45, 0x40): log('CTRL', setup.hex(), out.hex(), '->', reply.hex()[:80])
                self.send(1, 0, 0, 0, ident, reply)
            except usb.core.USBError as e:
                log('CTRL', setup.hex(), 'error', e); self.send(1, 0, 1, 0, ident)
        elif op == 2:
            ep &= 0x0f
            q = self.outq.get(ep)
            if q is None:
                q = self.outq[ep] = queue.Queue()
                threading.Thread(target=self.out_worker, args=(ep, q, self.gen), daemon=True).start()
            q.put((ident, data))
        elif op == 3:
            maxp = struct.unpack('<H', data[:2])[0]
            threading.Thread(target=self.want_in, args=(ep | 0x80, maxp, ident, self.gen), daemon=True).start()
    def stat_loop(self):
        last = None
        while self.alive:
            time.sleep(5)
            if self.stats != last: log('stats', json.dumps(self.stats)); last = dict(self.stats)

def main():
    ap = argparse.ArgumentParser(); ap.add_argument('--port', type=int, default=47123)
    ap.add_argument('--pid', type=lambda s: int(s, 16), default=None); ap.add_argument('--verbose', action='store_true')
    ap.add_argument('--libusb0', help='Windows: libusb0.dll path (native, no usbipd)')
    ap.add_argument('--attach-delay', type=float, default=0, help='seconds before announcing the phone to the emulator')
    args = ap.parse_args()
    global LIBUSB0; LIBUSB0 = args.libusb0
    srv = socket.socket(); srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1); srv.bind(('127.0.0.1' if args.libusb0 else '0.0.0.0', args.port)); srv.listen(1)
    log('listening on', args.port, '- waiting for the emulator')
    while True:
        conn, addr = srv.accept(); conn.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1); log('emulator connected from', addr)
        Session(conn, args).run(); conn.close()

if __name__ == '__main__':
    main()
