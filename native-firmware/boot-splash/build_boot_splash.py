#!/usr/bin/env python3
"""Build AzeraBootSplash.exe (Cortex-A8 ARMv7 WinCE PE32) using local Zig."""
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
OUT_EXE = HERE / "AzeraBootSplash.exe"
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
    src = HERE / "boot_splash.c"
    names = list(dict.fromkeys(re.findall(r"extern\s+[^;\n]*?\b(\w+)\s*\(", src.read_text(encoding="utf-8"))))
    json_exports = {e["name"] for e in json.loads(COREDLL_JSON.read_text(encoding="utf-8"))}
    missing = sorted(set(names) - json_exports)
    assert not missing, f"Imports missing from coredll-exports.json: {missing}"

    if COREDLL_ROM.is_file():
        rom_pe = pefile.PE(str(COREDLL_ROM))
        rom_exports = {e.name.decode() for e in rom_pe.DIRECTORY_ENTRY_EXPORT.symbols if e.name}
        rom_missing = sorted(set(names) - rom_exports)
        assert not rom_missing, f"Imports missing from ROM coredll.dll: {rom_missing}"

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
        """ENTRY(AzeraBootSplashEntry)
SECTIONS {
 . = 0x11000;
 .text : { *(.text*) *(.rodata*) }
 . = ALIGN(4096);
 .data : { *(.data*) LONG(0x415A5350); }
 .bss : { *(.bss*) *(COMMON) }
 . = ALIGN(4096);
 .idata : { *(.idata) }
 /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) *(.comment*) *(.note*) }
}
""",
        encoding="utf-8",
    )

    # Note: arm7tdmi+soft_float keeps 100% compatibility with BOTH real Cortex-A8 AND CERF ARMv5!
    cpu_cc = "arm7tdmi"
    run_cmd([
        str(ZIG), "cc", "-target", "arm-freestanding-eabi", f"-mcpu={cpu_cc}", "-marm",
        "-O2", "-ffreestanding", "-fshort-wchar", "-fno-builtin", "-fno-pic",
        "-fno-stack-protector", "-fno-unwind-tables", "-fno-asynchronous-unwind-tables",
        "-Wall", "-Wextra", "-Werror", "-Wno-unused-function", "-ffunction-sections", "-fdata-sections",
        "-c", str(src), "-o", "boot_splash.o",
    ])
    run_cmd([
        str(ZIG), "cc", "-target", "arm-freestanding-eabi", f"-mcpu={cpu_cc}", "-marm",
        "-Wno-unused-command-line-argument", "-c", "imports.s", "-o", "imports.o",
    ])
    # Link libcompiler_rt soft-float helpers via zig build-exe (no external libc!)
    run_cmd([
        str(ZIG), "build-exe", "boot_splash.o", "imports.o",
        "-target", "arm-freestanding-eabi", f"-mcpu={cpu_cc}",
        "-T", "layout.ld", "--emit-relocs", "--gc-sections",
        "-femit-bin=boot_splash.elf", "-fentry=AzeraBootSplashEntry",
    ])

    with (BUILD / "boot_splash.elf").open("rb") as f:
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
        entry = elf.header["e_entry"] - BASE

    relocdata = b""
    for page in sorted({x & ~4095 for x in relocs}):
        vals = [0x3000 | (x & 4095) for x in sorted(set(relocs)) if (x & ~4095) == page]
        if len(vals) & 1:
            vals.append(0)
        relocdata += struct.pack("<II", page, 8 + len(vals) * 2) + struct.pack("<" + "H" * len(vals), *vals)
    last = sections[-1]
    rrva = align(last["rva"] + last["vs"], 4096)
    sections.append(dict(name=".reloc", rva=rrva, data=relocdata, vs=len(relocdata), flags=0x42000040))

    headersize = align(0x80 + 24 + 224 + len(sections) * 40, 512)
    rawpos = headersize
    for sec in sections:
        sec["raw"] = rawpos
        sec["rawsize"] = align(len(sec["data"]), 512)
        rawpos += sec["rawsize"]

    hdr = bytearray(headersize)
    hdr[:2] = b"MZ"
    struct.pack_into("<I", hdr, 0x3C, 0x80)
    hdr[0x80:0x84] = b"PE\0\0"
    struct.pack_into("<HHIIIHH", hdr, 0x84, 0x1C2, len(sections), 0, 0, 0, 224, 0x102)
    o = 0x98
    struct.pack_into("<HBBIIIIII", hdr, o, 0x10B, 1, 0, sections[0]["rawsize"], sum(s["rawsize"] for s in sections[1:]), 0, entry, sections[0]["rva"], sections[1]["rva"])
    struct.pack_into("<III", hdr, o + 28, BASE, 4096, 512)
    struct.pack_into("<HHHHHH", hdr, o + 40, 4, 0, 1, 0, 4, 2)
    struct.pack_into("<IIII", hdr, o + 52, 0, align(rrva + len(relocdata), 4096), headersize, 0)
    struct.pack_into("<HH", hdr, o + 68, 9, 0)
    struct.pack_into("<IIIIII", hdr, o + 72, 0x100000, 0x10000, 0x100000, 0x1000, 0, 16)
    idata = sections[2]
    struct.pack_into("<II", hdr, o + 96 + 8, idata["rva"], 40)
    struct.pack_into("<II", hdr, o + 96 + 5 * 8, rrva, len(relocdata))
    for i, sec in enumerate(sections):
        pos = o + 224 + i * 40
        hdr[pos:pos + 8] = sec["name"].encode().ljust(8, b"\0")
        struct.pack_into("<IIIIIIHHI", hdr, pos + 8, sec["vs"], sec["rva"], sec["rawsize"], sec["raw"], 0, 0, 0, 0, sec["flags"])

    image = bytes(hdr) + b"".join(s["data"].ljust(s["rawsize"], b"\0") for s in sections)
    OUT_EXE.write_bytes(image)
    pe = pefile.PE(data=image)
    assert pe.FILE_HEADER.Machine == 0x1C2 and pe.OPTIONAL_HEADER.Subsystem == 9
    actual = [x.name.decode() for d in pe.DIRECTORY_ENTRY_IMPORT for x in d.imports]
    assert actual == names, (actual, names)
    print(json.dumps({
        "file": str(OUT_EXE),
        "bytes": len(image),
        "sha256": hashlib.sha256(image).hexdigest(),
        "imports": len(names),
        "coredllVerified": True,
    }, indent=2))


if __name__ == "__main__":
    build()
