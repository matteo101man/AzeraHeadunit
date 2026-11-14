"""Feed the executed original btNeo request through original CE dispatchers.

Process HWNDs, allocation and WriteFile are boundary fixtures. Controller
dispatch code executes unchanged. No audio-source/phone state is injected.
"""
from pathlib import Path
import hashlib
import json
import struct
import sys
from execute_bt_mode_start import execute, ROOT
sys.path.insert(0, str(ROOT / 'analysis/collector-tools'))
import pefile
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_ARM, UC_HOOK_CODE
from unicorn.arm_const import *


class Original:
    def __init__(self, name):
        self.path = next((ROOT / 'My Device').rglob(name))
        pe = pefile.PE(str(self.path)); image = pe.get_memory_mapped_image()
        self.u = Uc(UC_ARCH_ARM, UC_MODE_ARM)
        self.u.mem_map(pe.OPTIONAL_HEADER.ImageBase, (len(image)+4095)&~4095)
        self.u.mem_write(pe.OPTIONAL_HEADER.ImageBase, image)
        self.u.mem_map(0x700000, 0x100000)
        self.hooks = {}; self.done = False; self.visited = []
        self.u.hook_add(UC_HOOK_CODE, self.hook)
    def word(self, address, value): self.u.mem_write(address, struct.pack('<I', value))
    def hook(self, u, address, size, user):
        if address == 0x7ffff0: self.done = True; u.emu_stop(); return
        if address in (0x126ec,0x120f4,0x21c0c,0x1a214): self.visited.append(hex(address))
        if address not in self.hooks: return
        args = [u.reg_read(reg) for reg in (UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)]
        result = self.hooks[address](args)
        u.reg_write(UC_ARM_REG_R0, result or 0)
        u.reg_write(UC_ARM_REG_PC, u.reg_read(UC_ARM_REG_LR))
    def run(self, address, *args):
        self.u.reg_write(UC_ARM_REG_SP,0x7efff0); self.u.reg_write(UC_ARM_REG_LR,0x7ffff0)
        for reg,value in zip((UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3),args): self.u.reg_write(reg,value)
        self.u.emu_start(address,0,count=30000); assert self.done


def pcomh(packet):
    arm = Original('HGaPcomH.exe'); out = []
    arm.u.mem_write(0x710000,packet)
    arm.u.mem_write(0x710100,struct.pack('<III',0,len(packet),0x710000))
    arm.word(0x720008,0xabc)
    arm.hooks[0x17630] = lambda a: 0x730000
    arm.hooks[0x174ec] = lambda a: arm.u.mem_write(a[0],bytes(arm.u.mem_read(a[1],a[2])))
    for address in (0x17620,0x175c8): arm.hooks[address] = lambda a: None
    def send(a):
        assert a[:3] == [0xabc,0x4a,0]
        identifier,length,pointer = struct.unpack('<III',bytes(arm.u.mem_read(a[3],12)))
        assert identifier == 0
        out.append(bytes(arm.u.mem_read(pointer,length)))
        return 1
    arm.hooks[0x17298] = send
    arm.run(0x126ec,0x720000,0x710100)
    assert out == [packet]
    return out[0], arm.visited


def ucomh(packet, handle=0xdef, upgrading=False):
    arm = Original('UComH_New.exe'); out = []
    arm.u.mem_write(0x710000,packet)
    arm.word(0x720500,handle); arm.word(0x72028c,int(upgrading))
    arm.hooks[0x383cc] = lambda a: None
    def write(a):
        assert a[0] == handle
        assert struct.unpack('<I',bytes(arm.u.mem_read(arm.u.reg_read(UC_ARM_REG_SP),4)))[0] == 0
        out.append(bytes(arm.u.mem_read(a[1],a[2])).hex())
        arm.word(a[3],a[2]); return 1
    arm.hooks[0x380d0] = write
    arm.run(0x21c0c,0x720000,0x710000,len(packet))
    assert out == ([] if not handle or upgrading else [packet.hex()])
    return {'micomHandlePresent':bool(handle),'firmwareUpgradeActive':upgrading,
            'executedOriginalFunctions':arm.visited,'writeFilePackets':out}


if __name__ == '__main__':
    builder = execute(True)
    packet = bytes.fromhex(builder['queuedPackets'][0])
    forwarded, visited = pcomh(packet)
    report = {'builder':builder,'PComh':{'executedOriginalFunctions':visited,
               'forwardedCopyDataPacket':forwarded.hex()},
              'UComH':[ucomh(forwarded),ucomh(forwarded,handle=0),ucomh(forwarded,upgrading=True)],
              'originalHashes':{name:hashlib.sha256(next((ROOT/'My Device').rglob(name)).read_bytes()).hexdigest()
                               for name in ('btNeoP.exe','HGaPcomH.exe','UComH_New.exe')},
              'audioAuthorityInjected':False,'phoneConnectionInjected':False,
              'physicalAudioRoutingVerified':False,
              'proved':'Original btNeo mode-start builder creates C9 01 01; original PComH dispatch forwards unchanged to UComH; original UComH writes unchanged to its MICOM handle, and blocks when unavailable/upgrading.',
              'boundaryFixtures':['async queue submission','HWND SendMessage','allocation/free','memcpy/memset/strlen','stack-cookie check','MICOM WriteFile endpoint']}
    Path(__file__).with_name('original-request-route.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))
