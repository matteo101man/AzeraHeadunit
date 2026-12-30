#!/usr/bin/env python3
"""Build AzeraClearMapDrive.exe (Cortex-A8 ARMv7 WinCE PE32) using local Zig."""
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
BUILD = HERE / "build"
BUILD.mkdir(parents=True, exist_ok=True)
OUT_EXE = HERE / "AzeraClearMapDrive.exe"
BASE = 0x00010000


def align(n: int, a: int) -> int:
    return (n + a - 1) & ~(a - 1)


def run_cmd(args):
    r = subprocess.run(args, cwd=BUILD, capture_output=True, text=True)
    if r.returncode != 0:
        raise RuntimeError(f"Command failed ({r.returncode}): {args}\n{r.stdout}\n{r.stderr}")
    if r.stderr.strip():
        raise RuntimeError(f"Unexpected compiler warnings:\n{r.stderr.strip()}")


def build():
    src = HERE / "clear_map_drive.c"
    names = list(dict.fromkeys(re.findall(r"extern\s+[^;\n]*?\b(\w+)\s*\(", src.read_text(encoding="utf-8"))))
    json_exports = {e["name"] for e in json.loads(COREDLL_JSON.read_text(encoding="utf-8"))}
    missing = sorted(set(names) - json_exports)
    assert not missing, f"Imports missing from coredll-exports.json: {missing}"

    asm = [".syntax unified", ".arm", '.section .text.api,"ax",%progbits']
    for i, name in enumerate(names):
        asm += [f".global {name}", f".type {name},%function", f"{name}:", f"ldr ip, =iat_{i}", "ldr ip, [ip]", "bx ip", ".ltorg"]
    asm += ['.section .idata,"aw",%progbits', ".balign 8", "imports:", ".long ilt-0x10000,0,0,dllname-0x10000,iat-0x10000", ".long 0,0,0,0,0", "ilt:"]
    asm += [f".long hint_{i}-0x10000" for i in range(len(names))] + [".long 0", "iat:"]
    for i in range(len(names)):
        asm += [f"iat_{i}:", f".long hint_{i}-0x10000"]
    asm += [".long 0", "dllname:", '.asciz "coredll.dll"']
    for i, name in enumerate(names):
        asm += [".balign 2", f"hint_{i}:", ".short 0", f'.asciz "{name}"']
    (BUILD / "imports.s").write_text("\n".join(asm) + "\n", encoding="utf-8")

    (BUILD / "layout.ld").write_text(
        """ENTRY(AzeraClearMapEntry)
SECTIONS {
 . = 0x11000;
 .text : { *(.text*) *(.rodata*) }
 . = ALIGN(4096);
 .data : { *(.data*) LONG(0x415A4D43); }
 .bss : { *(.bss*) *(COMMON) }
 . = ALIGN(4096);
 .idata : { *(.idata) }
 /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) *(.comment*) *(.note*) }
}
""",
        encoding="utf-8",
    )

    cpu_cc = "cortex_a8+no_movt+strict_align-neon-vfp3-vfp2+soft_float"
    run_cmd([
        str(ZIG), "cc", "-target", "arm-freestanding-eabi", f"-mcpu={cpu_cc}", "-marm",
        "-O2", "-ffreestanding", "-fshort-wchar", "-fno-builtin", "-fno-pic",
        "-fno-stack-protector", "-fno-unwind-tables", "-fno-asynchronous-unwind-tables",
        "-Wall", "-Wextra", "-Werror", "-Wno-unused-function", "-ffunction-sections", "-fdata-sections",
        "-c", str(src), "-o", "clear_map_drive.o",
    ])
    run_cmd([
        str(ZIG), "cc", "-target", "arm-freestanding-eabi", f"-mcpu={cpu_cc}", "-marm",
        "-Wno-unused-command-line-argument", "-c", "imports.s", "-o", "imports.o",
    ])
    run_cmd([
        str(ZIG), "ld.lld", "--gc-sections", "--emit-relocs",
        "-T", "layout.ld", "-e", "AzeraClearMapEntry",
        "clear_map_drive.o", "imports.o", "-o", "clear_map_drive.elf",
    ])

    with (BUILD / "clear_map_drive.elf").open("rb") as f:
        elf = ELFFile(f)
        syms = elf.get_section_by_name(".symtab")
        undef = [s.name for s in syms.iter_symbols() if s["st_shndx"] == "SHN_UNDEF" and s.name]
        assert not undef, f"Unresolved symbols: {undef}"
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
            if vs == 0:
                vs, data = 4, b"\x00\x00\x00\x00"
            sections.append(dict(name=name, rva=rva, data=data, vs=vs, flags=flags))

        relocs = []
        for sec in elf.iter_sections():
            if sec["sh_type"] != "SHT_REL":
                continue
            target = elf.get_section(sec["sh_info"])
            if not (target["sh_flags"] & 2) or target.name == ".idata":
                continue
            for r in sec.iter_relocations():
                if r["r_info_type"] == 2:
                    relocs.append(r["r_offset"] - BASE)

        entry_rva = elf.header["e_entry"] - BASE
        idata_rva = sections[2]["rva"]
        idata_sz = len(sections[2]["data"])

    reloc_bytes = bytearray()
    for page in sorted({r & ~0xFFF for r in relocs}):
        items = [0x3000 | (r & 0xFFF) for r in sorted(relocs) if (r & ~0xFFF) == page]
        if len(items) & 1:
            items.append(0)
        reloc_bytes += struct.pack("<II", page, 8 + 2 * len(items))
        for it in items:
            reloc_bytes += struct.pack("<H", it)
    if not reloc_bytes:
        reloc_bytes = bytearray(struct.pack("<II", 0, 8))

    reloc_rva = align(sections[-1]["rva"] + sections[-1]["vs"], 4096)
    sections.append(dict(name=".reloc", rva=reloc_rva, data=bytes(reloc_bytes), vs=len(reloc_bytes), flags=0x42000040))

    raw_off = 0x400
    for s in sections:
        s["raw_off"] = raw_off
        s["raw_sz"] = align(len(s["data"]), 512)
        raw_off += s["raw_sz"]

    image_size = align(sections[-1]["rva"] + sections[-1]["vs"], 4096)
    dos = bytearray(0x80)
    dos[0:2] = b"MZ"
    struct.pack_into("<I", dos, 0x3C, 0x80)

    coff = struct.pack("<HHIIIHH", 0x01C0, len(sections), 0, 0, 0, 224, 0x0102)
    dd = [(0, 0)] * 16
    dd[1] = (idata_rva, idata_sz)
    dd[5] = (reloc_rva, len(reloc_bytes))
    opt = struct.pack(
        "<HBBIIIIIIIIIHHHHHHIIIIHHIIIIII",
        0x10B, 9, 0,
        sections[0]["raw_sz"], sections[1]["raw_sz"], 0,
        entry_rva, sections[0]["rva"], sections[1]["rva"],
        BASE, 4096, 512,
        6, 0, 0, 0, 6, 0, 0,
        image_size, 0x400, 0,
        9, 0,
        0x10000, 0x1000, 0x100000, 0x1000, 0, 16,
    ) + b"".join(struct.pack("<II", r, sz) for r, sz in dd)

    shdrs = b"".join(
        struct.pack("<8sIIIIIIHHI", s["name"].encode("ascii").ljust(8, b"\x00"),
                    s["vs"], s["rva"], s["raw_sz"], s["raw_off"], 0, 0, 0, 0, s["flags"])
        for s in sections
    )

    pe_bytes = bytearray(bytes(dos) + b"PE\x00\x00" + coff + opt + shdrs)
    pe_bytes += b"\x00" * (0x400 - len(pe_bytes))
    for s in sections:
        pe_bytes += s["data"] + b"\x00" * (s["raw_sz"] - len(s["data"]))

    OUT_EXE.write_bytes(pe_bytes)
    p = pefile.PE(data=bytes(pe_bytes))
    assert p.FILE_HEADER.Machine == 0x01C0
    assert p.OPTIONAL_HEADER.Subsystem == 9
    sha = hashlib.sha256(pe_bytes).hexdigest()
    print(f"[OK] Built {OUT_EXE} ({len(pe_bytes)} bytes, WinCE ARM PE32, {len(names)} coredll imports, sha256={sha[:16]}...)")


if __name__ == "__main__":
    build()
