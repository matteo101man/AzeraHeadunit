#!/usr/bin/env python3
"""Build AzeraChainload.exe (ARMv7 WinCE PE32 Linux chainloader) using local Zig.

Pattern mirrors usb-sky-menu/source-replacement/build.py:
  - Compiles chainload.c with Cortex-A8 ARMv7-A literal-pool codegen
    (-mcpu=cortex_a8+no_movt+strict_align-neon-vfp3-vfp2+soft_float -marm -O2) for clean
    R_ARM_ABS32 -> PE HIGHLOW relocations (0 MOVW/MOVT relocs, 0 warnings).
  - Assembles boot_stub.S with -mcpu=cortex_a8 (ARMv7-A CP15/CPSID/DSB/ISB, 100% PIC).
  - Generates coredll.dll IAT thunks + .idata and verifies 100% of imports against
    analysis/firmware/coredll-exports.json and the original ROM coredll.dll.
  - Emits AzeraChainload.exe + build-manifest.json in this directory.
"""
from pathlib import Path
import hashlib
import json
import re
import struct
import subprocess
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(ROOT / "analysis" / "collector-tools"))

from elftools.elf.elffile import ELFFile
import pefile

ZIG = ROOT / "analysis" / "collector-tools" / "ziglang" / "zig.exe"
COREDLL_JSON = ROOT / "analysis" / "firmware" / "coredll-exports.json"
COREDLL_ROM = ROOT / "analysis" / "firmware" / "os-extracted" / "fs" / "Windows" / "coredll.dll"

BUILD = HERE / "build"
BUILD.mkdir(parents=True, exist_ok=True)
OUT_EXE = HERE / "AzeraChainload.exe"
OUT_DLL = HERE / "AzeraChainloadDrv.dll"
OUT_MANIFEST = HERE / "build-manifest.json"
BASE = 0x00010000
DLL_BASE = 0x10000000
DLL_EXPORTS = [
    "ACL_Close",
    "ACL_Deinit",
    "ACL_IOControl",
    "ACL_Init",
    "ACL_Open",
    "ACL_PowerDown",
    "ACL_PowerUp",
    "ACL_Read",
    "ACL_Seek",
    "ACL_Write",
]


def align(n: int, a: int) -> int:
    return (n + a - 1) & ~(a - 1)


def run_cmd(args, forbid_warnings: bool = False):
    r = subprocess.run(args, cwd=BUILD, capture_output=True, text=True)
    if r.returncode != 0:
        raise RuntimeError(f"Command failed ({r.returncode}): {args}\n{r.stdout}\n{r.stderr}")
    if r.stderr.strip():
        if forbid_warnings:
            raise RuntimeError(f"Unexpected compiler warnings/stderr: {args}\n{r.stderr.strip()}")
        print(r.stderr.strip())


def build():
    c_src = HERE / "chainload.c"
    s_src = HERE / "boot_stub.S"
    assert ZIG.is_file(), f"Missing Zig compiler: {ZIG}"
    assert COREDLL_JSON.is_file(), f"Missing coredll-exports.json: {COREDLL_JSON}"

    src_text = c_src.read_text(encoding="utf-8")
    # Extract extern WinCE API imports (functions with '(' in declaration)
    names = re.findall(r"extern\s+[^;\n]*?\b(\w+)\s*\(", src_text)
    names = list(dict.fromkeys(names))
    assert names, "No coredll.dll imports found in chainload.c"

    # Verify against coredll-exports.json before even compiling
    json_exports = {entry["name"] for entry in json.loads(COREDLL_JSON.read_text(encoding="utf-8"))}
    missing_json = sorted(set(names) - json_exports)
    assert not missing_json, f"Imports missing from coredll-exports.json: {missing_json}"

    # Generate ARM import thunks + .idata section
    asm = [".syntax unified", ".arm", '.section .text.api,"ax",%progbits']
    for i, name in enumerate(names):
        asm += [
            f".global {name}",
            f".type {name},%function",
            f"{name}:",
            f"ldr ip, =iat_{i}",
            "ldr ip, [ip]",
            "bx ip",
            ".ltorg",
        ]
    asm += [
        '.section .idata,"aw",%progbits',
        ".balign 8",
        "imports:",
        ".long ilt-0x10000,0,0,dllname-0x10000,iat-0x10000",
        ".long 0,0,0,0,0",
        "ilt:",
    ]
    asm += [f".long hint_{i}-0x10000" for i in range(len(names))] + [".long 0", "iat:"]
    for i in range(len(names)):
        asm += [f"iat_{i}:", f".long hint_{i}-0x10000"]
    asm += [".long 0", "dllname:", '.asciz "coredll.dll"']
    for i, name in enumerate(names):
        asm += [".balign 2", f"hint_{i}:", ".short 0", f'.asciz "{name}"']
    (BUILD / "imports.s").write_text("\n".join(asm) + "\n", encoding="utf-8")

    (BUILD / "layout.ld").write_text(
        """ENTRY(ChainloadEntry)
SECTIONS {
 . = 0x11000;
 .text : { *(.text*) *(.rodata*) }
 . = ALIGN(4096);
 .data : { *(.data*) LONG(0x415A4552); }
 .bss : { *(.bss*) *(COMMON) }
 . = ALIGN(4096);
 .idata : { *(.idata) }
 /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) *(.comment*) *(.note*) }
}
""",
        encoding="utf-8",
    )

    # Compile chainload.c (Cortex-A8 ARMv7-A literal-pool codegen -> clean R_ARM_ABS32 HIGHLOW relocs)
    cpu_cc = "cortex_a8+no_movt+strict_align-neon-vfp3-vfp2+soft_float"
    run_cmd([
        str(ZIG), "cc",
        "-target", "arm-freestanding-eabi", f"-mcpu={cpu_cc}", "-marm",
        "-O2", "-ffreestanding", "-fshort-wchar", "-fno-builtin", "-fno-pic",
        "-fno-stack-protector", "-fno-unwind-tables", "-fno-asynchronous-unwind-tables",
        "-Wall", "-Wextra", "-Werror",
        "-c", str(c_src), "-o", "chainload.o",
    ], forbid_warnings=True)

    # Assemble boot_stub.S (100% PIC CP15 barriers/TLB/SCTLR compatible with ARMv6/Cortex-A8/CERF)
    run_cmd([
        str(ZIG), "cc",
        "-target", "arm-freestanding-eabi", "-mcpu=arm1176jz_s", "-marm",
        "-Wno-unused-command-line-argument",
        "-c", str(s_src), "-o", "boot_stub.o",
    ], forbid_warnings=True)

    # Assemble imports.s
    run_cmd([
        str(ZIG), "cc",
        "-target", "arm-freestanding-eabi", f"-mcpu={cpu_cc}", "-marm",
        "-Wno-unused-command-line-argument",
        "-c", "imports.s", "-o", "imports.o",
    ], forbid_warnings=True)

    # Link into ARM ELF with --emit-relocs
    run_cmd([
        str(ZIG), "build-exe",
        "chainload.o", "boot_stub.o", "imports.o",
        "-target", "arm-freestanding-eabi", "-mcpu=cortex_a8",
        "-T", "layout.ld", "--emit-relocs",
        "-femit-bin=chainload.elf", "-fentry=ChainloadEntry",
    ], forbid_warnings=True)

    # Convert ELF -> WinCE ARM PE32
    sym_rvas = {}
    with (BUILD / "chainload.elf").open("rb") as f:
        elf = ELFFile(f)
        syms = elf.get_section_by_name(".symtab")
        unresolved = [s.name for s in syms.iter_symbols() if s["st_shndx"] == "SHN_UNDEF" and s.name]
        assert not unresolved, f"Unresolved ELF symbols: {unresolved}"
        for s in syms.iter_symbols():
            if s.name in (
                "ChainloadEntry",
                "azera_boot_stub_start",
                "azera_boot_stub_end",
                "azera_validate_zimage",
                "azera_validate_dtb",
                "azera_validate_boot_layout",
            ):
                sym_rvas[s.name] = s["st_value"] - BASE

        sections = []
        for name, flags in [(".text", 0x60000020), (".data", 0xC0000040), (".idata", 0xC0000040)]:
            sec = elf.get_section_by_name(name)
            data = sec.data() if sec else b""
            vs = sec["sh_size"] if sec else 0
            rva = (sec["sh_addr"] - BASE) if sec else align(sections[-1]["rva"] + sections[-1]["vs"], 4096)
            if name == ".data" and sec:
                bss = elf.get_section_by_name(".bss")
                if bss:
                    vs = max(vs, bss["sh_addr"] + bss["sh_size"] - sec["sh_addr"])
            # Ensure non-empty raw section for clean PE layout
            if vs == 0:
                vs = 4
                data = b"\x00\x00\x00\x00"
            sections.append(dict(name=name, rva=rva, data=data, vs=vs, flags=flags))

        relocs = []
        reloc_types = {}
        stub_lo = BASE + sym_rvas["azera_boot_stub_start"]
        stub_hi = BASE + sym_rvas["azera_boot_stub_end"]
        for sec in elf.iter_sections():
            if sec["sh_type"] != "SHT_REL":
                continue
            target = elf.get_section(sec["sh_info"])
            if not (target["sh_flags"] & 2):
                continue
            if target.name == ".idata":
                continue
            assert target.name in (".text", ".data"), f"Unexpected reloc section {target.name}"
            for r in sec.iter_relocations():
                t = r["r_info_type"]
                reloc_types[t] = reloc_types.get(t, 0) + 1
                if t == 2:  # R_ARM_ABS32 -> PE HIGHLOW
                    assert not (stub_lo <= r["r_offset"] < stub_hi), (
                        f"boot_stub.S must be 100% PIC, found ABS32 reloc at {r['r_offset']:#x}"
                    )
                    relocs.append(r["r_offset"] - BASE)
                elif t not in (0, 3, 28, 29, 40, 57, 58, 59):  # NONE, REL32, CALL, JUMP24, V4BX, ALU_PC_G0/G1 (all PC-relative)
                    raise ValueError(f"Unsupported ELF relocation type {t} at {r['r_offset']:#x}")
        entry = elf.header["e_entry"] - BASE

    relocdata = b""
    for page in sorted({x & ~4095 for x in relocs}):
        values = [0x3000 | (x & 4095) for x in sorted(set(relocs)) if (x & ~4095) == page]
        if len(values) & 1:
            values.append(0)
        relocdata += struct.pack("<II", page, 8 + len(values) * 2) + struct.pack("<" + "H" * len(values), *values)
    if not relocdata:
        relocdata = struct.pack("<IIHH", 0x1000, 12, 0, 0)

    last = sections[-1]
    rrva = align(last["rva"] + last["vs"], 4096)
    sections.append(dict(name=".reloc", rva=rrva, data=relocdata, vs=len(relocdata), flags=0x42000040))

    headersize = align(0x80 + 24 + 224 + len(sections) * 40, 512)
    rawpos = headersize
    for sec in sections:
        sec["raw"] = rawpos
        sec["rawsize"] = align(len(sec["data"]), 512)
        rawpos += sec["rawsize"]

    header = bytearray(headersize)
    header[:2] = b"MZ"
    struct.pack_into("<I", header, 0x3C, 0x80)
    header[0x80:0x84] = b"PE\0\0"
    struct.pack_into("<HHIIIHH", header, 0x84, 0x1C2, len(sections), 0, 0, 0, 224, 0x102)
    o = 0x98
    struct.pack_into(
        "<HBBIIIIII", header, o,
        0x10B, 1, 0,
        sections[0]["rawsize"],
        sum(s["rawsize"] for s in sections[1:]),
        0, entry, sections[0]["rva"], sections[1]["rva"],
    )
    struct.pack_into("<III", header, o + 28, BASE, 4096, 512)
    struct.pack_into("<HHHHHH", header, o + 40, 4, 0, 1, 0, 5, 0)
    struct.pack_into("<IIII", header, o + 52, 0, align(rrva + len(relocdata), 4096), headersize, 0)
    struct.pack_into("<HH", header, o + 68, 9, 0)  # IMAGE_SUBSYSTEM_WINDOWS_CE_GUI
    struct.pack_into("<IIIIII", header, o + 72, 0x100000, 0x10000, 0x100000, 0x1000, 0, 16)
    idata = sections[2]
    struct.pack_into("<II", header, o + 96 + 8, idata["rva"], 40)
    struct.pack_into("<II", header, o + 96 + 5 * 8, rrva, len(relocdata))

    for i, sec in enumerate(sections):
        pos = o + 224 + i * 40
        header[pos:pos + 8] = sec["name"].encode().ljust(8, b"\0")
        struct.pack_into(
            "<IIIIIIHHI", header, pos + 8,
            sec["vs"], sec["rva"], sec["rawsize"], sec["raw"],
            0, 0, 0, 0, sec["flags"],
        )

    image = bytes(header) + b"".join(s["data"].ljust(s["rawsize"], b"\0") for s in sections)
    OUT_EXE.write_bytes(image)

    # Post-build PE verification
    pe = pefile.PE(data=image)
    assert pe.FILE_HEADER.Machine == 0x1C2
    assert pe.OPTIONAL_HEADER.Subsystem == 9
    actual_imports = [x.name.decode() for d in pe.DIRECTORY_ENTRY_IMPORT for x in d.imports]
    assert actual_imports == names, (actual_imports, names)
    assert len(pe.DIRECTORY_ENTRY_IMPORT) == 1
    assert pe.DIRECTORY_ENTRY_IMPORT[0].dll.lower() == b"coredll.dll"

    # Cross-check original ROM coredll.dll as well
    rom = pefile.PE(str(COREDLL_ROM))
    rom_exports = {e.name.decode() for e in rom.DIRECTORY_ENTRY_EXPORT.symbols if e.name}
    missing_rom = sorted(set(names) - rom_exports)
    assert not missing_rom, f"Imports missing from ROM coredll.dll: {missing_rom}"

    manifest = {
        "file": str(OUT_EXE),
        "bytes": len(image),
        "sha256": hashlib.sha256(image).hexdigest(),
        "cpu_target": cpu_cc,
        "optimization": "-O2",
        "compiler_warnings": 0,
        "image_base": hex(BASE),
        "entry_rva": hex(entry),
        "symbols_rva": {k: hex(v) for k, v in sorted(sym_rvas.items())},
        "boot_stub_bytes": sym_rvas["azera_boot_stub_end"] - sym_rvas["azera_boot_stub_start"],
        "imports": names,
        "coredll_json_verified": True,
        "original_rom_coredll_verified": True,
        "highlow_relocations": len(set(relocs)),
        "elf_relocation_types": {str(k): v for k, v in sorted(reloc_types.items())},
    }
    return manifest


def build_kernel_driver():
    """Build WinCE 6.0 kernel-mode stream driver DLL (AzeraChainloadDrv.dll, ACL1:)."""
    drv_src = HERE / "chainload_drv.c"
    c_src = HERE / "chainload.c"
    s_src = HERE / "boot_stub.S"
    assert drv_src.is_file(), f"Missing {drv_src}"

    # Extract imports from chainload.c excluding user-mode-only RegisterDevice/DeregisterDevice/DeviceIoControl
    src_text = c_src.read_text(encoding="utf-8")
    all_names = list(dict.fromkeys(re.findall(r"extern\s+[^;\n]*?\b(\w+)\s*\(", src_text)))
    names = [n for n in all_names if n not in ("RegisterDevice", "DeregisterDevice", "DeviceIoControl")]

    json_exports = {entry["name"] for entry in json.loads(COREDLL_JSON.read_text(encoding="utf-8"))}
    missing_json = sorted(set(names) - json_exports)
    assert not missing_json, f"Driver imports missing from coredll-exports.json: {missing_json}"

    asm = [".syntax unified", ".arm", '.section .text.api,"ax",%progbits']
    for i, name in enumerate(names):
        asm += [
            f".global {name}",
            f".type {name},%function",
            f"{name}:",
            f"ldr ip, =iat_{i}",
            "ldr ip, [ip]",
            "bx ip",
            ".ltorg",
        ]
    asm += [
        '.section .idata,"aw",%progbits',
        ".balign 8",
        "imports:",
        f".long ilt-{DLL_BASE:#x},0,0,dllname-{DLL_BASE:#x},iat-{DLL_BASE:#x}",
        ".long 0,0,0,0,0",
        "ilt:",
    ]
    asm += [f".long hint_{i}-{DLL_BASE:#x}" for i in range(len(names))] + [".long 0", "iat:"]
    for i in range(len(names)):
        asm += [f"iat_{i}:", f".long hint_{i}-{DLL_BASE:#x}"]
    asm += [".long 0", "dllname:", '.asciz "coredll.dll"']
    for i, name in enumerate(names):
        asm += [".balign 2", f"hint_{i}:", ".short 0", f'.asciz "{name}"']
    (BUILD / "drv_imports.s").write_text("\n".join(asm) + "\n", encoding="utf-8")

    (BUILD / "drv_layout.ld").write_text(
        f"""ENTRY(DllMain)
SECTIONS {{
 . = {DLL_BASE + 0x1000:#x};
 .text : {{ *(.text*) *(.rodata*) }}
 . = ALIGN(4096);
 .data : {{ *(.data*) LONG(0x41434C31); }}
 .bss : {{ *(.bss*) *(COMMON) }}
 . = ALIGN(4096);
 .idata : {{ *(.idata) }}
 /DISCARD/ : {{ *(.ARM.exidx*) *(.ARM.extab*) *(.comment*) *(.note*) }}
}}
""",
        encoding="utf-8",
    )

    cpu_cc = "cortex_a8+no_movt+strict_align-neon-vfp3-vfp2+soft_float"
    run_cmd([
        str(ZIG), "cc",
        "-target", "arm-freestanding-eabi", f"-mcpu={cpu_cc}", "-marm",
        "-O2", "-ffreestanding", "-fshort-wchar", "-fno-builtin", "-fno-pic",
        "-fno-stack-protector", "-fno-unwind-tables", "-fno-asynchronous-unwind-tables",
        "-Wall", "-Wextra", "-Werror",
        "-I", str(HERE),
        "-c", str(drv_src), "-o", "chainload_drv.o",
    ], forbid_warnings=True)
    run_cmd([
        str(ZIG), "cc",
        "-target", "arm-freestanding-eabi", f"-mcpu={cpu_cc}", "-marm",
        "-Wno-unused-command-line-argument",
        "-c", "drv_imports.s", "-o", "drv_imports.o",
    ], forbid_warnings=True)
    run_cmd([
        str(ZIG), "build-exe",
        "chainload_drv.o", "boot_stub.o", "drv_imports.o",
        "-target", "arm-freestanding-eabi", "-mcpu=cortex_a8",
        "-T", "drv_layout.ld", "--emit-relocs",
        "-femit-bin=chainload_drv.elf", "-fentry=DllMain",
    ], forbid_warnings=True)

    exp_rvas = {}
    with (BUILD / "chainload_drv.elf").open("rb") as f:
        elf = ELFFile(f)
        syms = elf.get_section_by_name(".symtab")
        unresolved = [s.name for s in syms.iter_symbols() if s["st_shndx"] == "SHN_UNDEF" and s.name]
        assert not unresolved, f"Unresolved driver ELF symbols: {unresolved}"
        for s in syms.iter_symbols():
            if s.name in set(DLL_EXPORTS) | {"DllMain", "azera_boot_stub_start", "azera_boot_stub_end"}:
                exp_rvas[s.name] = s["st_value"] - DLL_BASE

        for exp in DLL_EXPORTS:
            assert exp in exp_rvas, f"Missing driver export symbol: {exp}"

        sections = []
        for name, flags in [(".text", 0x60000020), (".data", 0xC0000040), (".idata", 0xC0000040)]:
            sec = elf.get_section_by_name(name)
            data = sec.data() if sec else b""
            vs = sec["sh_size"] if sec else 0
            rva = (sec["sh_addr"] - DLL_BASE) if sec else align(sections[-1]["rva"] + sections[-1]["vs"], 4096)
            if name == ".data" and sec:
                bss = elf.get_section_by_name(".bss")
                if bss:
                    vs = max(vs, bss["sh_addr"] + bss["sh_size"] - sec["sh_addr"])
            if vs == 0:
                vs = 4
                data = b"\x00\x00\x00\x00"
            sections.append(dict(name=name, rva=rva, data=data, vs=vs, flags=flags))

        relocs = []
        stub_lo = DLL_BASE + exp_rvas["azera_boot_stub_start"]
        stub_hi = DLL_BASE + exp_rvas["azera_boot_stub_end"]
        for sec in elf.iter_sections():
            if sec["sh_type"] != "SHT_REL":
                continue
            target = elf.get_section(sec["sh_info"])
            if not (target["sh_flags"] & 2) or target.name == ".idata":
                continue
            for r in sec.iter_relocations():
                t = r["r_info_type"]
                if t == 2:
                    assert not (stub_lo <= r["r_offset"] < stub_hi), f"boot_stub.S ABS32 reloc at {r['r_offset']:#x}"
                    relocs.append(r["r_offset"] - DLL_BASE)
                elif t not in (0, 3, 28, 29, 40, 57, 58, 59):
                    raise ValueError(f"Unsupported driver ELF reloc {t}")
        entry = elf.header["e_entry"] - DLL_BASE

    # Build PE32 .edata section (sorted ASCII export names)
    sorted_exps = sorted(DLL_EXPORTS)
    erva = align(sections[-1]["rva"] + sections[-1]["vs"], 4096)
    n_exp = len(sorted_exps)
    dir_size = 40
    eat_off = dir_size
    enpt_off = eat_off + n_exp * 4
    eot_off = enpt_off + n_exp * 4
    str_off = eot_off + n_exp * 2
    dll_ascii = b"AzeraChainloadDrv.dll\x00"
    name_offs = []
    str_blob = bytearray(dll_ascii)
    for nm in sorted_exps:
        name_offs.append(str_off + len(str_blob))
        str_blob += nm.encode("ascii") + b"\x00"
    edata = bytearray()
    edata += struct.pack(
        "<IIHHIIIIIII",
        0, 0, 0, 0,
        erva + str_off,          # Name RVA
        1,                       # OrdinalBase
        n_exp,                   # NumberOfFunctions
        n_exp,                   # NumberOfNames
        erva + eat_off,          # AddressOfFunctions
        erva + enpt_off,         # AddressOfNames
        erva + eot_off,          # AddressOfNameOrdinals
    )
    for nm in sorted_exps:
        edata += struct.pack("<I", exp_rvas[nm])
    for noff in name_offs:
        edata += struct.pack("<I", erva + noff)
    for idx in range(n_exp):
        edata += struct.pack("<H", idx)
    edata += str_blob
    sections.append(dict(name=".edata", rva=erva, data=bytes(edata), vs=len(edata), flags=0x40000040))

    relocdata = b""
    for page in sorted({x & ~4095 for x in relocs}):
        values = [0x3000 | (x & 4095) for x in sorted(set(relocs)) if (x & ~4095) == page]
        if len(values) & 1:
            values.append(0)
        relocdata += struct.pack("<II", page, 8 + len(values) * 2) + struct.pack("<" + "H" * len(values), *values)
    if not relocdata:
        relocdata = struct.pack("<IIHH", 0x1000, 12, 0, 0)
    rrva = align(sections[-1]["rva"] + sections[-1]["vs"], 4096)
    sections.append(dict(name=".reloc", rva=rrva, data=relocdata, vs=len(relocdata), flags=0x42000040))

    headersize = align(0x80 + 24 + 224 + len(sections) * 40, 512)
    rawpos = headersize
    for sec in sections:
        sec["raw"] = rawpos
        sec["rawsize"] = align(len(sec["data"]), 512)
        rawpos += sec["rawsize"]

    header = bytearray(headersize)
    header[:2] = b"MZ"
    struct.pack_into("<I", header, 0x3C, 0x80)
    header[0x80:0x84] = b"PE\0\0"
    struct.pack_into("<HHIIIHH", header, 0x84, 0x1C2, len(sections), 0, 0, 0, 224, 0x2102)  # IMAGE_FILE_DLL
    o = 0x98
    struct.pack_into(
        "<HBBIIIIII", header, o,
        0x10B, 1, 0,
        sections[0]["rawsize"],
        sum(s["rawsize"] for s in sections[1:]),
        0, entry, sections[0]["rva"], sections[1]["rva"],
    )
    struct.pack_into("<III", header, o + 28, DLL_BASE, 4096, 512)
    struct.pack_into("<HHHHHH", header, o + 40, 4, 0, 1, 0, 5, 0)
    struct.pack_into("<IIII", header, o + 52, 0, align(rrva + len(relocdata), 4096), headersize, 0)
    struct.pack_into("<HH", header, o + 68, 9, 0)
    struct.pack_into("<IIIIII", header, o + 72, 0x100000, 0x10000, 0x100000, 0x1000, 0, 16)
    struct.pack_into("<II", header, o + 96 + 0, erva, len(edata))        # Export Table
    struct.pack_into("<II", header, o + 96 + 8, sections[2]["rva"], 40)  # Import Table
    struct.pack_into("<II", header, o + 96 + 5 * 8, rrva, len(relocdata))

    for i, sec in enumerate(sections):
        pos = o + 224 + i * 40
        header[pos:pos + 8] = sec["name"].encode().ljust(8, b"\0")
        struct.pack_into(
            "<IIIIIIHHI", header, pos + 8,
            sec["vs"], sec["rva"], sec["rawsize"], sec["raw"],
            0, 0, 0, 0, sec["flags"],
        )

    image = bytes(header) + b"".join(s["data"].ljust(s["rawsize"], b"\0") for s in sections)
    OUT_DLL.write_bytes(image)

    pe = pefile.PE(data=image)
    assert pe.FILE_HEADER.Machine == 0x1C2
    assert pe.is_dll()
    actual_exports = sorted(e.name.decode() for e in pe.DIRECTORY_ENTRY_EXPORT.symbols if e.name)
    assert actual_exports == sorted_exps, (actual_exports, sorted_exps)
    actual_imports = [x.name.decode() for d in pe.DIRECTORY_ENTRY_IMPORT for x in d.imports]
    assert actual_imports == names, (actual_imports, names)
    return {
        "file": str(OUT_DLL),
        "bytes": len(image),
        "sha256": hashlib.sha256(image).hexdigest(),
        "exports": actual_exports,
        "imports": actual_imports,
        "highlow_relocations": len(set(relocs)),
    }


if __name__ == "__main__":
    m = build()
    drv = build_kernel_driver()
    m["kernel_driver"] = drv
    OUT_MANIFEST.write_text(json.dumps(m, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(m, indent=2))
