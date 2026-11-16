"""Record the iPhone's live USB descriptors (native Windows, libusb0) for the replay peer.
  python record_descriptors.py <libusb0.dll> <out.json>
"""
import json, sys, usb.core, usb.backend.libusb0 as L0
be = L0.get_backend(find_library=lambda _: sys.argv[1])
d = usb.core.find(idVendor=0x05ac, backend=be)
dev = bytes(d.ctrl_transfer(0x80, 6, 0x100, 0, 18))
out = {'device': dev.hex(), 'configs': [], 'strings': {}}
for k in range(dev[17]):
    h = bytes(d.ctrl_transfer(0x80, 6, 0x200 | k, 0, 9))
    out['configs'].append(bytes(d.ctrl_transfer(0x80, 6, 0x200 | k, 0, int.from_bytes(h[2:4], 'little'))).hex())
for i in range(0, 8):
    try: out['strings'][str(i)] = bytes(d.ctrl_transfer(0x80, 6, 0x300 | i, 0x409 if i else 0, 255)).hex()
    except usb.core.USBError: pass
try: out['qualifier'] = bytes(d.ctrl_transfer(0x80, 6, 0x600, 0, 10)).hex()
except usb.core.USBError: out['qualifier'] = None
try: out['get_mode'] = bytes(d.ctrl_transfer(0xc0, 0x45, 0, 0, 4)).hex()
except usb.core.USBError: out['get_mode'] = None
# Do not store the serial-number string: it identifies the phone.
if dev[16] and str(dev[16]) in out['strings']: out['strings'][str(dev[16])] = None
json.dump(out, open(sys.argv[2], 'w'), indent=1); print('configs', len(out['configs']), 'strings', [k for k, v in out['strings'].items() if v])
