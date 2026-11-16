"""Build an emulator-only ROM whose HCD resets a newly attached device once.

The original musbhcd.dll root-port status check (FUN_C08C44D8) calls the port
reset routine (vtable+0x30 -> C08C46D4: POWER.RESET for 50 ms) every time the
hub asks whether the port changed, so CHub::AttachDevice's own reset becomes a
second reset. An iPhone that has just re-enumerated into its QuickTime capture
configuration drops back to normal mode on an extra reset (measured on Windows).

The original sequence resets three times: (1) that status check, (2) the hub
thread's ResetAndEnablePort before reading port speed, (3) AttachDevice state 2.
Patch: (1) replace `mov lr,pc; bx r3` at C08C44F8 with two NOPs (the function
still returns the connect-change bit); (3) replace the state-2 reset call at
C08CF02C with `mov r0,#1; nop` (keeps its 50 ms settle). Only (2) remains, so
high-speed detection after reset is unchanged.
Requires the owner's exact HCD/ROM bytes; never installs; original files untouched.
  python carplay-ce/build-hcd-single-reset.py [--with-short-fix]
"""
from pathlib import Path
import hashlib, json, sys
ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / 'analysis/collector-tools'))
import pefile
OUT = ROOT / 'carplay-ce/build/hcd-single-reset'; OUT.mkdir(parents=True, exist_ok=True)
INPUT = ROOT / 'analysis/firmware/os-extracted/fs/Windows/musbhcd.dll'
ROM = ROOT / 'analysis/firmware/original-os.nb0'
EXPECTED = '0e496a0cae94b90eacbc0eed20f945917db2af962226f5562569d21d54fd5449'
ROM_SHA = '3e71b7a72255a7688926314886c76b232c0c39ebaf514cd7c09866d6f996497c'
sha = lambda b: hashlib.sha256(b).hexdigest()
with_short = '--with-short-fix' in sys.argv
original = INPUT.read_bytes(); rom = ROM.read_bytes()
assert sha(original) == EXPECTED and sha(rom) == ROM_SHA, 'Unknown HCD/ROM: refuse patch'
base_rom = rom
if with_short:
    short = ROOT / 'carplay-ce/build/hcd-short-fix'
    meta = json.loads((short / 'build.json').read_text())
    base_rom = (short / 'emulator-only-short-fix.nb0').read_bytes(); assert sha(base_rom) == meta['privateROM_SHA256']
p = pefile.PE(data=original); assert p.OPTIONAL_HEADER.ImageBase == 0xc08c0000
NOP = bytes.fromhex('0000a0e1')                       # mov r0,r0
spans = [(0x44f8, bytes.fromhex('0fe0a0e113ff2fe1'), NOP + NOP),   # status check: drop vendor reset
         # CHub::AttachDevice state 2: the hub thread already reset the port (and
         # read high-speed status after it), so report success without a 2nd reset.
         (0xf02c, bytes.fromhex('0fe0a0e113ff2fe1'), bytes.fromhex('0100a0e3') + NOP)]  # mov r0,#1 ; nop
image = bytearray(original); private = bytearray(base_rom); patches = []
for rva, before, after in spans:
    assert len(before) == len(after) and p.get_data(rva, len(before)) == before, p.get_data(rva, len(before)).hex()
    off = p.get_offset_from_rva(rva); image[off:off + len(after)] = after
    context = p.get_data(rva - 8, len(before) + 16)
    assert base_rom.count(context) == 1, 'Ambiguous or compressed ROM span: refuse'
    romoff = base_rom.find(context) + 8; assert base_rom[romoff:romoff + len(before)] == before
    private[romoff:romoff + len(after)] = after
    patches.append(dict(moduleRVA=hex(rva), romOffset=romoff, beforeHex=before.hex(), afterHex=after.hex()))
allowed = {i for q in patches for i in range(q['romOffset'], q['romOffset'] + 8)}
assert all(a == b or i in allowed for i, (a, b) in enumerate(zip(base_rom, private)))
name = 'emulator-only-single-reset' + ('-short-fix' if with_short else '') + '.nb0'
(OUT / 'musbhcd-single-reset.dll').write_bytes(image); (OUT / name).write_bytes(private)
assert INPUT.read_bytes() == original and ROM.read_bytes() == rom
report = dict(built=True, originalSHA256=EXPECTED, candidateSHA256=sha(image), baseROM='short-fix' if with_short else 'original',
              privateROM=name, privateROM_SHA256=sha(private), patches=patches, installed=False, nativeBootTested=False,
              scope='Emulator-only: removes the extra port reset in the root-port status check. Car acceptance unproven.')
(OUT / (name + '.json')).write_text(json.dumps(report, indent=2) + '\n'); print(json.dumps(report, indent=2))
