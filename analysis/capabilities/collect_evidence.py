"""Reproducible read-only capability anchors from existing Azera inventories.

Only writes derived reports beneath analysis/capabilities; never executes ARM code.
"""
from pathlib import Path
import hashlib
import json
import re
import struct
import pefile
from capstone import Cs, CS_ARCH_ARM, CS_MODE_ARM

ROOT = Path(__file__).resolve().parents[2]
OUT = Path(__file__).resolve().parent
names = {
    'LibRadio.dll', 'LibSound.dll', 'LibSystem.dll', 'LibComm.dll',
    'LibDATC.dll', 'LibAVM.dll', 'LibPGS.dll', 'LibHev.dll', 'LibTMU.dll',
    'LibVideo.dll', 'LibAUX.dll', 'LibXM.dll', 'LibUSB.dll', 'LibCDP.dll',
    'LibIPOD.dll', 'LibMMCodec.dll', 'LibClock.dll', 'btNeoP.exe',
    'HGaPcomH.exe', 'DrFish.exe', 'HGAVoiceHandler.exe',
    'HMA2Navi.exe', 'XMDataHandler.exe', 'XMDataViewer.exe',
}
inventory = json.loads((ROOT / 'analysis/pe-inventory.json').read_text())
selected = [x for x in inventory if Path(x['path']).name in names]
# Windows paths also parse correctly when invoked on the Windows host.
needle = re.compile(r'\[|COM\d:|MIM\d:|GPS\d:|AVRCP|A2DP|HFP|PBAP|pair|dial|answer|UART|CAN|gyro|steer|camera|rearview', re.I)
evidence = []
for binary in selected:
    name = Path(binary['path']).name
    strings = json.loads((ROOT / 'analysis' / (name + '.strings.json')).read_text())
    evidence.append({**binary, 'selected_strings': [s for s in strings if needle.search(s['text'])]})
(OUT / 'api-evidence.json').write_text(json.dumps(evidence, indent=2), encoding='utf-8')
md = Cs(CS_ARCH_ARM, CS_MODE_ARM)
md.detail = True
md.skipdata = True
for name in ['LibRadio.dll', 'LibSound.dll', 'LibComm.dll', 'LibDATC.dll', 'LibAVM.dll', 'LibPGS.dll']:
    b = next(x for x in selected if Path(x['path']).name == name)
    path = ROOT / 'My Device' / b['path']
    data = path.read_bytes()
    assert hashlib.sha256(data).hexdigest() == b['sha256'], name
    pe = pefile.PE(data=data)
    base = pe.OPTIONAL_HEADER.ImageBase
    imports = {i.address: d.dll.decode() + ':' + (i.name.decode() if i.name else '#' + str(i.ordinal)) for d in pe.DIRECTORY_ENTRY_IMPORT for i in d.imports}
    exports = {base + int(e['rva'], 16): e['name'] for e in b['exports']}
    labels = {**imports, **exports}
    lines = [f'# {name} SHA256 {b["sha256"]}; preferred image base {base:#x}; ARM mode', '# Export entrypoints are often branch wrappers; follow their targets. Literal pools may decode as instructions.']
    for sec in pe.sections:
        if not sec.Characteristics & 0x20000000:
            continue
        for ins in md.disasm(sec.get_data(), base + sec.VirtualAddress):
            if ins.address in exports:
                lines.append('\n# export ' + exports[ins.address])
            comment = ''
            if ins.id:
                from capstone.arm import ARM_OP_MEM, ARM_REG_PC
                for operand in ins.operands:
                    if operand.type == ARM_OP_MEM and operand.mem.base == ARM_REG_PC:
                        literal = ins.address + 8 + operand.mem.disp
                        try:
                            value = struct.unpack('<I', pe.get_data(literal-base, 4))[0]
                            comment += f' ; literal {literal:#x}={value:#x} ' + labels.get(value, '')
                        except Exception:
                            pass
            lines.append(f'{ins.address:08x}: {ins.mnemonic:8} {ins.op_str}{comment}')
    (OUT / (name + '.arm.txt')).write_text('\n'.join(lines), encoding='utf-8')
print(f'Inventoried {len(evidence)} application binaries; disassembled 6 capability libraries; original hashes match.')
