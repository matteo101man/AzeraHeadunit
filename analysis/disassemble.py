"""Static ARM disassembly with literal annotations; never executes device code."""
from pathlib import Path
import json, struct, sys
import pefile
from capstone import Cs, CS_ARCH_ARM, CS_MODE_ARM
from capstone.arm import ARM_OP_MEM, ARM_REG_PC

ROOT=Path(__file__).resolve().parents[1]
for name in sys.argv[1:] or ['Gen20_update_ver7.exe','UComH_New.exe']:
    path=ROOT/'analysis'/'samples'/name
    if not path.exists():
        path=next((ROOT/'My Device').rglob(name))
    pe=pefile.PE(str(path)); base=pe.OPTIONAL_HEADER.ImageBase
    strings=json.loads((ROOT/'analysis'/(name+'.strings.json')).read_text())
    labels={base+pe.get_rva_from_offset(int(s['offset'],16)):s['text'] for s in strings}
    labels.update({i.address:d.dll.decode()+':'+(i.name.decode() if i.name else '#'+str(i.ordinal)) for d in pe.DIRECTORY_ENTRY_IMPORT for i in d.imports})
    md=Cs(CS_ARCH_ARM,CS_MODE_ARM); md.detail=True; md.skipdata=True
    lines=[]; refs=[]
    for sec in pe.sections:
        if not sec.Characteristics & 0x20000000: continue
        for ins in md.disasm(sec.get_data(),base+sec.VirtualAddress):
            comment=''
            if ins.id:
                for op in ins.operands:
                    if op.type==ARM_OP_MEM and op.mem.base==ARM_REG_PC:
                        addr=ins.address+8+op.mem.disp
                        try:
                            value=struct.unpack('<I',pe.get_data(addr-base,4))[0]
                            comment=f' ; literal {addr:#x} = {value:#x}'
                            if value in labels:
                                comment+=' '+labels[value]
                                refs.append(dict(address=hex(ins.address),target=hex(value),label=labels[value]))
                        except Exception: pass
            lines.append(f'{ins.address:08x}: {ins.mnemonic:8} {ins.op_str}{comment}')
    (ROOT/'analysis'/(name+'.arm.txt')).write_text('\n'.join(lines),encoding='utf-8')
    (ROOT/'analysis'/(name+'.refs.json')).write_text(json.dumps(refs,indent=2),encoding='utf-8')
    print(name, 'entry',hex(base+pe.OPTIONAL_HEADER.AddressOfEntryPoint),'instructions',len(lines),'annotated references',len(refs))
    if name=='Gen20_update_ver7.exe':
        print('\n'.join(f"{r['address']} {r['label']}" for r in refs if any(t in r['label'] for t in ['OS_Update','Dump','Writing','Checksum','Checksum','protection','DSK1','B000FF'])))
