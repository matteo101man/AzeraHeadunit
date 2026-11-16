"""Smoke test: start the native bridge, read device descriptor and active config through it."""
import socket, struct, subprocess, sys, time
HDR = struct.Struct('<BBBBII')
py, dll = sys.argv[1], sys.argv[2]
b = subprocess.Popen([py, '-u', 'phys_usb_bridge.py', '--libusb0', dll, '--port', '47124'])
try:
    time.sleep(2); s = socket.create_connection(('127.0.0.1', 47124)); s.settimeout(10)
    def recv():
        h = b''
        while len(h) < 12: h += s.recv(12 - len(h))
        op, ep, st, fl, i, n = HDR.unpack(h); d = b''
        while len(d) < n: d += s.recv(n - len(d))
        return op, st, d
    op, st, d = recv(); print('first event op', hex(op), d.decode())
    for k, setup in enumerate((struct.pack('<BBHHH', 0x80, 6, 0x100, 0, 18), struct.pack('<BBHHH', 0x80, 8, 0, 0, 1)), 1):
        s.sendall(HDR.pack(1, 0, 0, 0, k, 8) + setup)
        while True:
            op, st, d = recv()
            if op == 1: break
        print('control', setup.hex(), 'status', st, 'reply', d.hex())
finally:
    b.terminate()
