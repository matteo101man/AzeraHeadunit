"""Offline iPhone-link evidence extraction. No device/network access or OEM edits.

Run from any directory: python analysis/capabilities/phone-link-audit.py
Requires the project's existing pefile and capstone packages.
"""
from pathlib import Path
import hashlib
import json
import re
import struct

import pefile
from capstone import Cs, CS_ARCH_ARM, CS_MODE_ARM

ROOT = Path(__file__).resolve().parents[2]
OUT = Path(__file__).with_name('phone-link-audit.json')
WIN = ROOT / 'analysis/firmware/os-extracted/fs/Windows'
EXPECTED_BT = '865589bf8d8014dbbde9c07253a125d4d368293c718197a70a4660971d31536b'
md = Cs(CS_ARCH_ARM, CS_MODE_ARM)


def inspect(path):
    data = path.read_bytes()
    pe = pefile.PE(data=data)
    info = {
        'path': str(path.relative_to(ROOT)),
        'sha256': hashlib.sha256(data).hexdigest(),
        'bytes': len(data),
        'image_base': hex(pe.OPTIONAL_HEADER.ImageBase),
        'imports': {
            d.dll.decode(): [i.name.decode() if i.name else f'#{i.ordinal}' for i in d.imports]
            for d in getattr(pe, 'DIRECTORY_ENTRY_IMPORT', [])
        },
    }
    return pe, info


def code(pe, va, length):
    return [dict(va=hex(i.address), hex=i.bytes.hex(' '), instruction=f'{i.mnemonic} {i.op_str}')
            for i in md.disasm(pe.get_data(va-pe.OPTIONAL_HEADER.ImageBase, length), va)]


images = {}
pes = {}
for name in ['btNeoP.exe', 'HGaPcomH.exe', 'LibIPOD.dll', 'LibUSB.dll']:
    pes[name], images[name] = inspect(next((ROOT / 'My Device').rglob(name)))
for name in ['usbhid.dll', 'usbdisk6.dll', 'obexsrvr.dll', 'rndisfn.dll', 'serialusbfn.dll']:
    pes[name], images[name] = inspect(WIN / name)
if images['btNeoP.exe']['sha256'] != EXPECTED_BT:
    raise ValueError('Bluetooth image differs from the image whose table layout was recovered')

# Recovered OEM module command records, not commands to send to a vehicle.
# Record stride=0x48, command id at +0x18, inline ASCII token at +0x1c.
pe = pes['btNeoP.exe']
base = pe.OPTIONAL_HEADER.ImageBase
commands = []
stop = None
for index in range(256):
    va = 0xA2F80 + index * 0x48
    raw = pe.get_data(va-base, 0x48)
    token_bytes = raw[0x1c:0x30].split(b'\0', 1)[0]
    if len(raw) != 0x48 or not re.fullmatch(rb'[+*A-Z][A-Z0-9+*=?]*', token_bytes):
        stop = hex(va)
        break
    commands.append({'record_va': hex(va), 'command_id': hex(struct.unpack_from('<I', raw, 0x18)[0]),
                     'token': token_bytes.decode('ascii'), 'record_hex': raw.hex(' ')})
anchors = {'*PLPD': '0x16', '*PKEV=': '0x33', '*PATR=': '0x21'}
for token, expected in anchors.items():
    if not any(c['token'] == token and c['command_id'] == expected for c in commands):
        raise ValueError(f'Command table anchor mismatch: {token}')

ipod = pes['LibIPOD.dll']
ws2 = images['LibIPOD.dll']['imports'].get('WS2.dll')
if set(ws2 or []) != {'htonl', 'ntohl'}:
    raise ValueError('Reassess iPod networking: WS2 import set changed')
ipod_iat = struct.unpack('<I', ipod.get_data(0x101df0-ipod.OPTIONAL_HEADER.ImageBase, 4))[0]
ipod_target = [(d.dll.decode(), i.name.decode() if i.name else i.ordinal)
              for d in ipod.DIRECTORY_ENTRY_IMPORT for i in d.imports if i.address == ipod_iat]

hid = pes['usbhid.dll']
# Verify exact stub bytes before assigning semantics to this firmware revision.
hid_body = hid.get_data(0xc0643420-hid.OPTIONAL_HEADER.ImageBase, 8)
if hid_body != bytes.fromhex('3200a0e31eff2fe1'):
    raise ValueError('HID IOControl implementation changed; inspect manually')
registry = (ROOT / 'analysis/platform-registry-readable.txt').read_text(encoding='utf-8-sig')
registry_lines = [{'line': n, 'text': line} for n, line in enumerate(registry.splitlines(), 1)
                  if any(s in line for s in ['Drivers\\USB\\LoadClients', 'Drivers\\HID\\LoadClients',
                                            'Drivers\\USB\\FunctionDrivers', 'Services\\OBEX'])]
report = {
    'date': '2026-10-07',
    'scope': 'Static local firmware only; no phone, headunit, Bluetooth, USB, or network operations.',
    'images': images,
    'module_command_table': commands,
    'module_command_table_first_unparsed_va': stop,
    'module_command_table_warning': 'Tokens and ids are recovered; unknown abbreviations are not capability claims. Internal ids are not C9 opcodes.',
    'ipod_ws2_imports': ws2,
    'ipod_mode_start': code(ipod, 0x1044cc, 8) + code(ipod, 0x101dc8, 40),
    'ipod_mode_start_indirect_target': ipod_target,
    'hid_ioctl_wrapper': code(hid, 0xc0641d64, 48),
    'hid_ioctl_body': code(hid, 0xc0643420, 8),
    'hid_ioctl_interpretation': 'Unconditionally returns 0x32 without report access. A nonzero return is not evidence of transferred data.',
    'registry_evidence': registry_lines,
    'rom_transport_named_modules': sorted(p.name for p in WIN.iterdir()
                                          if re.search(r'bth|bluetooth|obex|rndis|usb|hid|ipod|ndis|ftdi|cdc|serial|ether', p.name, re.I)),
    'limitations': ['String/import absence is not proof of hardware absence.',
                    'The ROM list may not contain every external module or dynamically loaded provider.',
                    'No iPhone External Accessory protocol or GATT service was enumerated.',
                    'No proposed link is physically verified.'],
}
OUT.write_text(json.dumps(report, indent=2), encoding='utf-8')
print(json.dumps({'report': str(OUT), 'module_commands': len(commands), 'first_unparsed_va': stop,
                  'ipod_ws2': ws2, 'ipod_request_target': ipod_target,
                  'hid_ioctl_stub_verified': True, 'command_anchors_verified': True}, indent=2))
