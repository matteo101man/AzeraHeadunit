"""Enable the iPhone's hidden QuickTime-capture USB configuration from WSL.

Follows the procedure documented by RayrenSX/iPhoneMirror (tools/iostouch/qt/usb.py):
send 0x40/0x52/0/2, poll every 0.5 s, resend every 10 s, allow over a minute.
Activated = some configuration has an interface with class 0xFF subclass 0x2A.
"""
import sys, time, usb.core, usb.util

def find():
    try: return usb.core.find(idVendor=0x05ac)
    except Exception: return None

def describe(d):
    out = []
    for c in d:
        out.append((c.bConfigurationValue, sorted({(i.bInterfaceClass, i.bInterfaceSubClass) for i in c})))
    return out

def activated(d):
    try: return any(i.bInterfaceClass == 0xff and i.bInterfaceSubClass == 0x2a for c in d for i in c)
    except Exception: return False

def send(d, on=True):
    try: print(time.strftime('%X'), 'enable' if on else 'disable', '->', d.ctrl_transfer(0x40, 0x52, 0, 2 if on else 0, b'', timeout=1000), flush=True)
    except usb.core.USBError as e: print(time.strftime('%X'), 'request error (often harmless):', e, flush=True)
    usb.util.dispose_resources(d)

limit = float(sys.argv[1]) if len(sys.argv) > 1 else 90
d = find(); print('before', d.bNumConfigurations, describe(d), flush=True)
if activated(d):
    print('already activated (stale): disabling first'); send(d, False); time.sleep(5); d = find()
if len(sys.argv) > 2 and sys.argv[2].isdigit():
    cfg = int(sys.argv[2])
    for c in d:
        for i in c:
            try:
                if d.is_kernel_driver_active(i.bInterfaceNumber): d.detach_kernel_driver(i.bInterfaceNumber)
            except Exception: pass
    d.set_configuration(cfg); print('selected configuration', d.get_active_configuration().bConfigurationValue, flush=True)
if '--charge' in sys.argv:
    for v, i in ((500, 1600), (0x6400, 0x6400)):
        try: print('charge request', v, i, '->', d.ctrl_transfer(0x40, 0x40, v, i, b'', timeout=1000), flush=True)
        except usb.core.USBError as e: print('charge request', v, i, 'error', e, flush=True)
    time.sleep(1)
send(d, True); start = time.time(); last = start; addr = None
while time.time() - start < limit:
    time.sleep(0.5); d = find()
    if d is None: continue
    if d.address != addr: addr = d.address; print(time.strftime('%X'), f'device at address {addr}, configs {d.bNumConfigurations}', flush=True)
    if activated(d):
        print('ACTIVATED after %.1fs' % (time.time() - start), describe(d), flush=True); sys.exit(0)
    if time.time() - last >= 10: last = time.time(); send(d, True)
print('not activated after %.0fs' % limit, describe(d) if d else None); sys.exit(1)
