"""Execute the original Bluetooth mode-start builder and its queue wrapper.

Only C library helpers, stack-cookie check, and final async queue submission
are intercepted. No sound-authority or connected-phone cache is supplied.
"""
from pathlib import Path
import hashlib
import json
import struct
import sys

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / 'analysis/collector-tools'))
import pefile
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_ARM, UC_HOOK_CODE
from unicorn.arm_const import *


def execute(controller_present=True):
    path = next((ROOT / 'My Device').rglob('btNeoP.exe'))
    pe = pefile.PE(str(path))
    image = pe.get_memory_mapped_image()
    u = Uc(UC_ARCH_ARM, UC_MODE_ARM)
    u.mem_map(pe.OPTIONAL_HEADER.ImageBase, (len(image) + 4095) & ~4095)
    u.mem_write(pe.OPTIONAL_HEADER.ImageBase, image)
    u.mem_map(0x700000, 0x100000)
    def word(address, value): u.mem_write(address, struct.pack('<I', value))
    owner, state, ui, controller = 0x720000, 0x728000, 0x730000, 0x738000
    word(owner + 0x10, state)
    word(state + 0x2ccc, ui)
    word(state + 0x2cd0, controller if controller_present else 0)
    # Sentinel demonstrates the original builder's UI flag write; it is not an
    # injected Bluetooth connection state or amplifier/source authority.
    u.mem_write(ui + 0x240b, b'\x7e')
    outputs = []
    visited = []
    done = []
    regs = (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3)
    def hook(u, address, size, user):
        if address in (0x77eb8, 0x90d3c): visited.append(hex(address))
        if address == 0x7ffff0:
            done.append(True); u.emu_stop(); return
        if address not in (0x5c640, 0x5c810, 0x5c830, 0x5c72c, 0x90250): return
        args = [u.reg_read(reg) for reg in regs]
        result = 0
        if address == 0x5c640: u.mem_write(args[0], bytes([args[1] & 255]) * args[2])
        elif address == 0x5c810: u.mem_write(args[0], bytes(u.mem_read(args[1], args[2])))
        elif address == 0x5c830:
            while bytes(u.mem_read(args[0] + result, 1)) != b'\0': result += 1
        elif address == 0x90250:
            queued = args[2]
            length = struct.unpack('<I', bytes(u.mem_read(queued + 0x208, 4)))[0]
            outputs.append(bytes(u.mem_read(queued + 4, length)).hex())
        u.reg_write(UC_ARM_REG_R0, result)
        u.reg_write(UC_ARM_REG_PC, u.reg_read(UC_ARM_REG_LR))
    u.hook_add(UC_HOOK_CODE, hook)
    u.reg_write(UC_ARM_REG_SP, 0x7efff0)
    u.reg_write(UC_ARM_REG_LR, 0x7ffff0)
    u.reg_write(UC_ARM_REG_R0, owner)
    u.emu_start(0x77eb8, 0, count=30000)
    assert done
    assert outputs == (['c90101'] if controller_present else [])
    assert bytes(u.mem_read(ui + 0x240b, 1)) == b'\0'
    return {'controllerPresent': controller_present, 'executedOriginalFunctions': visited,
            'queuedPackets': outputs, 'audioAuthorityInjected': False,
            'phoneConnectionInjected': False, 'uiFlagAfter': 0}


if __name__ == '__main__':
    original = next((ROOT / 'My Device').rglob('btNeoP.exe'))
    report = {'original': str(original.relative_to(ROOT)),
              'sha256': hashlib.sha256(original.read_bytes()).hexdigest(),
              'cases': [execute(True), execute(False)],
              'interceptedBoundaries': ['memset', 'memcpy', 'strlen', 'stack-cookie check',
                                       'final async queue submission at 0x90250'],
              'physicalAudioRoutingVerified': False}
    output = Path(__file__).with_name('original-bt-mode-start.json')
    output.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report, indent=2))
