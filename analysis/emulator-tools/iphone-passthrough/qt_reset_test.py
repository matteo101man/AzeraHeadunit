"""Native-Windows test: does the iPhone's QuickTime capture configuration survive USB port resets?

Uses iPhoneMirror's libusb0.dll (its filter driver is installed on the phone).
  python qt_reset_test.py <path-to-libusb0.dll> [resets]
"""
import sys, time, usb.core, usb.util, usb.backend.libusb0 as L0

be = L0.get_backend(find_library=lambda _: sys.argv[1])
RESETS = int(sys.argv[2]) if len(sys.argv) > 2 else 3

def find():
    try: return usb.core.find(idVendor=0x05ac, backend=be)
    except Exception: return None

def state(tag):
    for _ in range(40):
        d = find()
        if d is not None:
            try:
                # Read live from the phone; pyusb/libusb0 descriptor objects can be stale.
                n = bytes(d.ctrl_transfer(0x80, 6, 0x100, 0, 18))[17]; qt = False
                for k in range(n):
                    h = bytes(d.ctrl_transfer(0x80, 6, 0x200 | k, 0, 9)); c = bytes(d.ctrl_transfer(0x80, 6, 0x200 | k, 0, int.from_bytes(h[2:4], 'little')))
                    p = 9
                    while p + 6 < len(c):
                        if c[p + 1] == 4 and c[p + 5] == 0xff and c[p + 6] == 0x2a: qt = True
                        p += c[p]
                print(f'{time.strftime("%X")} {tag}: configs={n} capture_iface={qt}', flush=True); return d, qt
            except usb.core.USBError: pass
        time.sleep(0.5)
    print(tag, 'device not found'); return None, False

def wait_reenum(old_addr, timeout=15):
    t = time.time()
    while time.time() - t < timeout:
        time.sleep(0.3); d = find()
        if d is None: continue
        try:
            if d.address != old_addr: return
        except Exception: pass

def request(d, on):
    try: d.ctrl_transfer(0x40, 0x52, 0, 2 if on else 0, None, timeout=1000)
    except usb.core.USBError as e: print('request error (often harmless):', e)
    a = d.address; usb.util.dispose_resources(d); wait_reenum(a); time.sleep(1.5)

d, qt = state('start')
if qt: request(d, False); d, qt = state('after disable')
request(d, True); d, qt = state('after enable')
if not qt: sys.exit('capture config did not appear on enable; cannot test resets')
for i in range(1, RESETS + 1):
    a = d.address
    try: d.reset(); print(f'reset {i} sent')
    except usb.core.USBError as e: print(f'reset {i} error', e)
    usb.util.dispose_resources(d); wait_reenum(a, 6); time.sleep(1.5)
    d, qt = state(f'after reset {i}')
    if d is None: break
print('RESULT: capture config', 'SURVIVES' if qt else 'LOST', f'after {i} reset(s)')
if qt: request(d, False); state('restored')
