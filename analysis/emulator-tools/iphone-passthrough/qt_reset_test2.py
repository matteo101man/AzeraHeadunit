"""Control + single clean reset. python qt_reset_test2.py <libusb0.dll>"""
import sys, time, importlib, usb.core, usb.util, usb.backend.libusb0 as L0
DLL = sys.argv[1]

def fresh():
    importlib.reload(L0)  # new backend -> fresh libusb0 bus/device scan
    be = L0.get_backend(find_library=lambda _: DLL)
    for _ in range(40):
        try:
            d = usb.core.find(idVendor=0x05ac, backend=be)
            if d is not None:
                bytes(d.ctrl_transfer(0x80, 6, 0x100, 0, 18)); return d
        except usb.core.USBError: pass
        time.sleep(0.5)
    return None

def live(tag):
    d = fresh()
    if d is None: print(tag, 'no device'); return None, False
    n = bytes(d.ctrl_transfer(0x80, 6, 0x100, 0, 18))[17]; act = bytes(d.ctrl_transfer(0x80, 8, 0, 0, 1))[0]
    print(f'{time.strftime("%X")} {tag}: configs={n} active={act}', flush=True); return d, n == 5

d, on = live('start')
if not on:
    d.ctrl_transfer(0x40, 0x52, 0, 2, None, timeout=1000); time.sleep(4); d, on = live('after enable')
for k in range(6):
    time.sleep(5); d, on = live(f'idle {5 * (k + 1)}s')
    if not on: sys.exit('RESULT: capture config dropped by itself while idle')
try: d.reset(); print('reset sent OK', flush=True)
except usb.core.USBError as e: print('reset error', e, flush=True)
time.sleep(4); d, on = live('after 1 reset')
print('RESULT: capture config', 'SURVIVES one reset' if on else 'LOST after one reset')
