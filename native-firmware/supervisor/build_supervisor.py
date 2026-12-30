#!/usr/bin/env python3
"""Build AzeraBootSupervisor.exe (ARM WinCE PE32 0x1c2, subsystem 9, HIGHLOW relocs).

Uses the local Zig ARM compiler (`analysis/collector-tools/ziglang/zig.exe`) and
verifies 100% of imports against `analysis/firmware/coredll-exports.json`.
"""
from pathlib import Path
import hashlib
import json
import re
import struct
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "analysis" / "collector-tools"))

from elftools.elf.elffile import ELFFile
import pefile

SRC_DIR = Path(__file__).resolve().parent
BUILD_DIR = SRC_DIR / "build"
ZIG = ROOT / "analysis" / "collector-tools" / "ziglang" / "zig.exe"
COREDLL_EXPORTS_JSON = ROOT / "analysis" / "firmware" / "coredll-exports.json"

BASE = 0x10000
ENTRY_SYMBOL = "SupervisorEntry"
OUT_EXE = SRC_DIR / "AzeraBootSupervisor.exe"
OUT_REPORT = SRC_DIR / "supervisor-build-report.json"


def align(n: int, a: int) -> int:
    return (n + a - 1) & ~(a - 1)


def collect_sources(path: Path, seen=None) -> str:
    if seen is None:
        seen = set()
    path = path.resolve()
    if path in seen:
        return ""
    seen.add(path)
    text = path.read_text(encoding="utf-8")
    for inc in re.findall(r'^#include\s+"([^"]+)"', text, re.M):
        text += "\n" + collect_sources(path.parent / inc, seen)
    return text


def run_cmd(args, cwd: Path) -> None:
    res = subprocess.run(args, cwd=cwd, capture_output=True, text=True)
    if res.returncode != 0:
        raise RuntimeError(f"Command failed ({res.returncode}): {args}\n{res.stdout}\n{res.stderr}")
    if res.stderr.strip():
        print(res.stderr.strip())


def build_supervisor() -> dict:
    BUILD_DIR.mkdir(parents=True, exist_ok=True)
    source = SRC_DIR / "supervisor.c"
    included = set()
    combined = collect_sources(source, included)
    source_hashes = {
        str(p.relative_to(SRC_DIR)).replace("\\", "/"): hashlib.sha256(p.read_bytes()).hexdigest()
        for p in sorted(included)
    }

    # Extract extern WinCE coredll.dll API declarations in deterministic declaration order
    names = list(dict.fromkeys(re.findall(r"extern\s+[^;\n]*?\b(\w+)\s*\(", combined)))
    assert names, "No extern API imports found"

    # Verify every imported symbol exists in the verified ROM coredll-exports.json
    exports_data = json.loads(COREDLL_EXPORTS_JSON.read_text(encoding="utf-8"))
    rom_exports = {e["name"] for e in exports_data if e.get("name")}
    missing = sorted(set(names) - rom_exports)
    assert not missing, f"Imports missing from coredll-exports.json: {missing}"

    # Emit ARMv4T IAT thunk + .idata assembly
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
    (BUILD_DIR / "imports.s").write_text("\n".join(asm) + "\n", encoding="utf-8")

    (BUILD_DIR / "layout.ld").write_text(
        f"""ENTRY({ENTRY_SYMBOL})
SECTIONS {{
 . = 0x11000;
 .text : {{ *(.text*) *(.rodata*) }}
 . = ALIGN(4096);
 .data : {{ *(.data*) }}
 .bss : {{ *(.bss*) *(COMMON) }}
 . = ALIGN(4096);
 .idata : {{ *(.idata) }}
 /DISCARD/ : {{ *(.ARM.exidx*) *(.ARM.extab*) *(.comment*) *(.note*) }}
}}
""",
        encoding="utf-8",
    )

    common = [str(ZIG), "cc", "-target", "arm-freestanding-eabi", "-mcpu=cortex_a8+no_movt+strict_align-neon-vfp3-vfp2", "-marm"]
    run_cmd(
        common
        + [
            "-O2",
            "-Wall",
            "-Wextra",
            "-ffreestanding",
            "-fshort-wchar",
            "-fno-builtin",
            "-fno-pic",
            "-fno-stack-protector",
            "-fno-unwind-tables",
            "-fno-asynchronous-unwind-tables",
            "-c",
            str(source),
            "-o",
            "supervisor.o",
        ],
        BUILD_DIR,
    )
    run_cmd(common + ["-c", "imports.s", "-o", "imports.o"], BUILD_DIR)
    run_cmd(
        [
            str(ZIG),
            "build-exe",
            "supervisor.o",
            "imports.o",
            "-target",
            "arm-freestanding-eabi",
            "-mcpu=cortex_a8+no_movt+strict_align-neon-vfp3-vfp2",
            "-T",
            "layout.ld",
            "--emit-relocs",
            "-femit-bin=supervisor.elf",
            f"-fentry={ENTRY_SYMBOL}",
        ],
        BUILD_DIR,
    )

    with (BUILD_DIR / "supervisor.elf").open("rb") as f:
        elf = ELFFile(f)
        syms = elf.get_section_by_name(".symtab")
        unresolved = [s.name for s in syms.iter_symbols() if s["st_shndx"] == "SHN_UNDEF" and s.name]
        assert not unresolved, f"Unresolved ELF symbols: {unresolved}"

        sections = []
        for sec_name, flags in [(".text", 0x60000020), (".data", 0xC0000040), (".idata", 0xC0000040)]:
            sec = elf.get_section_by_name(sec_name)
            if sec is None:
                # Emit empty 4-byte placeholder if .data was optimized away
                prev = sections[-1]
                rva = align(prev["rva"] + max(prev["vs"], 1), 4096)
                sections.append(dict(name=sec_name, rva=rva, data=b"", vs=0, flags=flags))
                continue
            data = sec.data()
            vs = sec["sh_size"]
            if sec_name == ".data":
                bss = elf.get_section_by_name(".bss")
                if bss is not None and bss["sh_size"] > 0:
                    vs = max(vs, bss["sh_addr"] + bss["sh_size"] - sec["sh_addr"])
            sections.append(dict(name=sec_name, rva=sec["sh_addr"] - BASE, data=data, vs=vs, flags=flags))

        relocs = []
        reloc_types = {}
        for sec in elf.iter_sections():
            if sec["sh_type"] != "SHT_REL":
                continue
            target = elf.get_section(sec["sh_info"])
            if not (target["sh_flags"] & 2):
                continue
            if target.name == ".idata":
                continue
            assert target.name in (".text", ".data"), f"Unexpected reloc section: {target.name}"
            for r in sec.iter_relocations():
                t = r["r_info_type"]
                reloc_types[t] = reloc_types.get(t, 0) + 1
                if t == 2:  # R_ARM_ABS32 -> PE IMAGE_REL_BASED_HIGHLOW (3)
                    assert target["sh_addr"] <= r["r_offset"] < target["sh_addr"] + target["sh_size"]
                    relocs.append(r["r_offset"] - BASE)
                elif t not in (0, 3, 28, 29, 40):
                    raise ValueError(f"Unsupported ARM relocation type {t} at {r['r_offset']:#x}")
        entry = elf.header["e_entry"] - BASE

    # Build PE .reloc table
    relocdata = b""
    unique_relocs = sorted(set(relocs))
    for page in sorted({x & ~4095 for x in unique_relocs}):
        vals = [0x3000 | (x & 4095) for x in unique_relocs if (x & ~4095) == page]
        if len(vals) & 1:
            vals.append(0)
        relocdata += struct.pack("<II", page, 8 + len(vals) * 2) + struct.pack("<" + "H" * len(vals), *vals)

    last = sections[-1]
    rrva = align(last["rva"] + max(last["vs"], 1), 4096)
    sections.append(dict(name=".reloc", rva=rrva, data=relocdata, vs=len(relocdata), flags=0x42000040))

    headersize = align(0x80 + 24 + 224 + len(sections) * 40, 512)
    rawpos = headersize
    for sec in sections:
        sec["raw"] = rawpos
        sec["rawsize"] = align(len(sec["data"]), 512) if len(sec["data"]) > 0 else 0
        rawpos += sec["rawsize"]

    header = bytearray(headersize)
    header[:2] = b"MZ"
    struct.pack_into("<I", header, 0x3C, 0x80)
    header[0x80:0x84] = b"PE\0\0"
    # Machine=0x1c2 (ARM/Thumb interworking), Characteristics=0x102 (EXECUTABLE_IMAGE | 32BIT_MACHINE)
    struct.pack_into("<HHIIIHH", header, 0x84, 0x1C2, len(sections), 0, 0, 0, 224, 0x102)
    o = 0x98
    struct.pack_into(
        "<HBBIIIIII",
        header,
        o,
        0x10B,
        1,
        0,
        sections[0]["rawsize"],
        sum(s["rawsize"] for s in sections[1:]),
        0,
        entry,
        sections[0]["rva"],
        sections[1]["rva"],
    )
    struct.pack_into("<III", header, o + 28, BASE, 4096, 512)
    struct.pack_into("<HHHHHH", header, o + 40, 4, 0, 1, 0, 4, 2)
    struct.pack_into("<IIII", header, o + 52, 0, align(rrva + max(len(relocdata), 1), 4096), headersize, 0)
    # Subsystem=9 (IMAGE_SUBSYSTEM_WINDOWS_CE_GUI)
    struct.pack_into("<HH", header, o + 68, 9, 0)
    struct.pack_into("<IIIIII", header, o + 72, 0x100000, 0x10000, 0x100000, 0x1000, 0, 16)
    idata = sections[2]
    struct.pack_into("<II", header, o + 96 + 8, idata["rva"], 40)
    struct.pack_into("<II", header, o + 96 + 5 * 8, rrva, len(relocdata))

    for i, sec in enumerate(sections):
        pos = o + 224 + i * 40
        header[pos : pos + 8] = sec["name"].encode("ascii").ljust(8, b"\0")
        struct.pack_into(
            "<IIIIIIHHI",
            header,
            pos + 8,
            sec["vs"],
            sec["rva"],
            sec["rawsize"],
            sec["raw"] if sec["rawsize"] > 0 else 0,
            0,
            0,
            0,
            0,
            sec["flags"],
        )

    image = bytes(header) + b"".join(
        s["data"].ljust(s["rawsize"], b"\0") if s["rawsize"] > 0 else b"" for s in sections
    )
    OUT_EXE.write_bytes(image)

    # Validate output PE strictly with pefile
    pe = pefile.PE(data=image)
    assert pe.FILE_HEADER.Machine == 0x1C2
    assert pe.OPTIONAL_HEADER.Subsystem == 9
    assert pe.OPTIONAL_HEADER.ImageBase == BASE
    actual_imports = [x.name.decode("ascii") for d in pe.DIRECTORY_ENTRY_IMPORT for x in d.imports]
    assert actual_imports == names, (actual_imports, names)
    assert len(pe.DIRECTORY_ENTRY_IMPORT) == 1
    assert pe.DIRECTORY_ENTRY_IMPORT[0].dll.lower() == b"coredll.dll"
    parsed_relocs = [e.rva for b in pe.DIRECTORY_ENTRY_BASERELOC for e in b.entries if e.type == 3]
    assert sorted(parsed_relocs) == unique_relocs
    bad_warnings = [w for w in pe.get_warnings() if w.startswith("Invalid") or w.startswith("Corrupt")]
    assert not bad_warnings, bad_warnings

    report = {
        "file": str(OUT_EXE),
        "bytes": len(image),
        "textBytes": sections[0]["vs"],
        "sha256": hashlib.sha256(image).hexdigest(),
        "sourceFilesSHA256": source_hashes,
        "cpu": "cortex_a8+no_movt+strict_align-neon-vfp3-vfp2",
        "optLevel": "-O2",
        "movtDisabled": True,
        "machine": "0x01c2 (ARM/Thumb interworking)",
        "subsystem": "9 (Windows CE GUI)",
        "imageBase": hex(BASE),
        "entry": hex(BASE + entry),
        "imports": names,
        "importCount": len(names),
        "coredllExportsVerified": True,
        "highlowRelocations": len(parsed_relocs),
        "elfRelocationTypes": reloc_types,
    }
    OUT_REPORT.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    return report


if __name__ == "__main__":
    rep = build_supervisor()
    print(json.dumps(rep, indent=2))
