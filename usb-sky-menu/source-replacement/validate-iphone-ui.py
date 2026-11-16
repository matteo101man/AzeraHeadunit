"""Check G Market's copy of the iPhone driver's shared layouts against the driver headers.

G Market reads the driver's public status/mirror mappings through
runtime/iphone/iphone-shared.h. A field added, removed or reordered in
iphone-usb/ce/status.h or mirror.h must be mirrored there, or the page would
read the wrong offsets. Compares field declarations after normalising types.
"""
from pathlib import Path
import re, sys
HERE = Path(__file__).resolve().parent; ROOT = HERE.parents[1]
def body(text, name):
    m = re.search(r'typedef struct \{([^{}]*)\}\s*' + name + ';', text); assert m, name
    b = re.sub(r'/\*.*?\*/', '', m.group(1), flags=re.S)
    for a, c in (('uint32_t', 'U32'), ('uint8_t', 'unsigned char'), ('IP_TEXT_MAX', 'GM_IP_TEXT_MAX'), ('IP_CONFIGS', 'GM_IP_CONFIGS'),
                 ('IP_CONFIG_MAX', 'GM_IP_CONFIG_MAX'), ('IP_MIRROR_LOG', 'GM_IP_MIRROR_LOG'), ('IP_MIRROR_CAPTURE', 'GM_IP_MIRROR_CAPTURE'), ('IP_FRAME_W', 'GM_IP_FRAME_W'), ('IP_FRAME_H', 'GM_IP_FRAME_H'), ('uint16_t', 'unsigned short')):
        b = re.sub(r'(?<![A-Z_])' + a + r'\b', c, b)
    return re.sub(r'\s+', ' ', b).strip()
gm = (HERE / 'runtime/iphone/iphone-shared.h').read_text(encoding='utf-8')
status = (ROOT / 'iphone-usb/ce/status.h').read_text(encoding='utf-8'); mirror = (ROOT / 'iphone-usb/ce/mirror.h').read_text(encoding='utf-8'); frame = (ROOT / 'iphone-usb/ce/frame.h').read_text(encoding='utf-8')
checks = [('IPStatus', body(status, 'IPStatus'), body(gm, 'GM_IP_STATUS')), ('IPMirror', body(mirror, 'IPMirror'), body(gm, 'GM_IP_MIRROR')), ('IPFrame', body(frame, 'IPFrame'), body(gm, 'GM_IP_FRAME'))]
for name, a in (('IP_MAGIC', '0x31504941u'), ('IP_MIRROR_MAGIC', '0x314d4941u'), ('IP_FRAME_MAGIC', '0x31464941u')):
    checks.append((name, a in (status + mirror + frame), a in gm))
names = [('AzeraIPhoneLab.Status.v1', 'IP_NAME'), ('AzeraIPhoneLab.Lock.v1', 'IP_LOCK'), ('AzeraIPhoneLab.Mirror.v1', 'IP_MIRROR_NAME'), ('AzeraIPhoneLab.MirrorLock.v1', 'IP_MIRROR_LOCK'), ('AzeraIPhone.Frame.v1', 'IP_FRAME_NAME')]
for text, macro in names: checks.append((macro, text in (status + mirror + frame), text in gm))
ok = all(a == b for _, a, b in checks)
for name, a, b in checks:
    if a != b: print('MISMATCH', name, '\n driver:', a, '\n gmarket:', b)
# Driver command contract used by the page.
drv = (ROOT / 'iphone-usb/ce/driver.c').read_text(encoding='utf-8')
contract = ['command==7', 'status->command==8']
missing = [c for c in contract if c not in drv]
if missing: ok = False; print('driver missing command contract:', missing)
print('PASS' if ok else 'FAIL'); sys.exit(0 if ok else 1)
