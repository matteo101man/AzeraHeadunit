"""Dump imports/exports/strings and full ARM disassembly of a small CE PE.
usage: python -I pe_dump.py <pe> <out.txt>"""
import sys, re
sys.path.insert(0, r'D:\AzeraHeadunit\analysis\collector-tools')
import pefile, capstone
pe = pefile.PE(sys.argv[1])
out = open(sys.argv[2], 'w', encoding='utf-8')
base = pe.OPTIONAL_HEADER.ImageBase
out.write('ImageBase %08X\n' % base)
names = {}
if hasattr(pe, 'DIRECTORY_ENTRY_IMPORT'):
    for d in pe.DIRECTORY_ENTRY_IMPORT:
        for i in d.imports:
            n = i.name.decode() if i.name else 'ord%d' % i.ordinal
            names[i.address] = d.dll.decode() + '!' + n
            out.write('IMP %08X %s!%s\n' % (i.address, d.dll.decode(), n))
if hasattr(pe, 'DIRECTORY_ENTRY_EXPORT'):
    for e in pe.DIRECTORY_ENTRY_EXPORT.symbols:
        out.write('EXP %08X %s\n' % (base + e.address, e.name))
data = pe.get_memory_mapped_image()
for m in re.finditer(rb'[\x20-\x7e]{4,}', data):
    out.write('STR %08X %r\n' % (base + m.start(), m.group()))
for m in re.finditer(rb'(?:[\x20-\x7e]\x00){4,}', data):
    out.write('WSTR %08X %r\n' % (base + m.start(), m.group().decode('utf-16le')))
md = capstone.Cs(capstone.CS_ARCH_ARM, capstone.CS_MODE_ARM)
for s in pe.sections:
    if s.Characteristics & 0x20000000:
        va = base + s.VirtualAddress
        code = data[s.VirtualAddress:s.VirtualAddress + s.Misc_VirtualSize]
        out.write('SECTION %s %08X\n' % (s.Name, va))
        for off in range(0, len(code) - 3, 4):
            ins = list(md.disasm(code[off:off+4], va + off))
            w = int.from_bytes(code[off:off+4], 'little')
            if ins:
                i = ins[0]
                extra = ''
                if i.mnemonic.startswith('ldr') and '[pc' in i.op_str:
                    mm = re.search(r'#(-?0x[0-9a-f]+|-?\d+)', i.op_str)
                    d = int(mm.group(1), 0) if mm else 0
                    a = i.address + 8 + d
                    ro = a - base
                    if 0 <= ro < len(data) - 3:
                        v = int.from_bytes(data[ro:ro+4], 'little')
                        extra = ' ; =%08X %s' % (v, names.get(v, ''))
                out.write('%08X %08X %s %s%s\n' % (i.address, w, i.mnemonic, i.op_str, extra))
            else:
                out.write('%08X %08X .word\n' % (va + off, w))
