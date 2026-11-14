"""Read-only disassembly of the recovered external UART driver."""
from pathlib import Path
import struct, pefile
from capstone import Cs, CS_ARCH_ARM, CS_MODE_ARM
from capstone.arm import ARM_OP_MEM, ARM_REG_PC
root=Path(__file__).resolve().parents[2]
path=root/'analysis/firmware/os-extracted/fs/Windows/quart.dll'
pe=pefile.PE(str(path)); base=pe.OPTIONAL_HEADER.ImageBase
md=Cs(CS_ARCH_ARM,CS_MODE_ARM); md.detail=True; md.skipdata=True
lines=[]
for section in pe.sections:
    if not section.Characteristics & 0x20000000: continue
    for ins in md.disasm(section.get_data(),base+section.VirtualAddress):
        comment=''
        if ins.id:
            for op in ins.operands:
                if op.type==ARM_OP_MEM and op.mem.base==ARM_REG_PC:
                    addr=ins.address+8+op.mem.disp
                    try:
                        value=struct.unpack('<I',pe.get_data(addr-base,4))[0]
                        comment=f' ; {value:#x}'
                        text=pe.get_data(value-base,200).decode('utf-16le',errors='ignore').split('\0')[0]
                        if text and all(c.isascii() and (c.isprintable() or c in '\r\n\t') for c in text):
                            comment+=' '+repr(text)
                    except Exception: pass
        lines.append(f'{ins.address:08x}: {ins.mnemonic:8} {ins.op_str}{comment}')
(root/'analysis/quart.dll.arm.txt').write_text('\n'.join(lines),encoding='utf-8')
print('quart disassembled',len(lines),'instructions, base',hex(base))
pe.close()
