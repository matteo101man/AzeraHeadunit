"""Build AzeraFlasher.exe (ARM WinCE 6.0 PE with HIGHLOW relocations).

Uses the local Zig ARM compiler, pyelftools, and pefile, and validates 100% of
imports against analysis/firmware/coredll-exports.json. Never runs cerf.exe.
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

BUILD = HERE / "build"
BUILD.mkdir(exist_ok=True)
ZIG = ROOT / "analysis" / "collector-tools" / "ziglang" / "zig.exe"
COREDLL_EXPORTS_PATH = ROOT / "analysis" / "firmware" / "coredll-exports.json"
OUT_EXE = HERE / "AzeraFlasher.exe"
BASE = 0x10000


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


def build() -> dict:
    src_text = (HERE / "flasher.c").read_text(encoding="utf-8")
    names = re.findall(r"extern\s+[^;\n]*?\b(\w+)\s*\(", src_text)
    names = list(dict.fromkeys(names))
    assert names, "No extern API imports found in flasher.c"

    # Pre-check 100% of imports against coredll-exports.json
    coredll_list = json.loads(COREDLL_EXPORTS_PATH.read_text(encoding="utf-8"))
    coredll_map = {e["name"]: e["ordinal"] for e in coredll_list}
    missing = [n for n in names if n not in coredll_map]
    assert not missing, f"Imports missing from coredll-exports.json: {missing}"

    # Generate ARM IAT stubs and PE import directory
    asm = [".syntax unified", ".arm", '.section .text.api,"ax",%progbits']
    for i, name in enumerate(names):
        asm += [
            f".global {name}",
            f".type {name},%function",
            f"{name}:",
            f"  ldr ip, =iat_{i}",
            "  ldr ip, [ip]",
            "  bx ip",
            ".ltorg",
        ]
    asm += [
        '.section .idata,"aw",%progbits',
        ".balign 8",
        "imports:",
        f"  .long ilt-{BASE:#x}, 0, 0, dllname-{BASE:#x}, iat-{BASE:#x}",
        "  .long 0, 0, 0, 0, 0",
        "ilt:",
    ]
    asm += [f"  .long hint_{i}-{BASE:#x}" for i in range(len(names))] + ["  .long 0", "iat:"]
    for i in range(len(names)):
        asm += [f"iat_{i}:", f"  .long hint_{i}-{BASE:#x}"]
    asm += ["  .long 0", "dllname:", '  .asciz "coredll.dll"']
    for i, name in enumerate(names):
        asm += [".balign 2", f"hint_{i}:", "  .short 0", f'  .asciz "{name}"']
    (BUILD / "imports.s").write_text("\n".join(asm) + "\n", encoding="utf-8")

    (BUILD / "layout.ld").write_text(
        f"""ENTRY(AzeraFlasherEntry)
SECTIONS {{
  . = {BASE + 0x1000:#x};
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

    # Cortex-A8 ARMv7-A literal-pool codegen:
    # Zig 0.13.0 (Clang/LLVM 18) exposes `-mcpu=cortex_a8+no_movt` to suppress
    # MOVW/MOVT (emitting R_ARM_ABS32 -> WinCE PE32 HIGHLOW) and disables
    # NEON/VFP so WinCE 6.0 / Unicorn ARM32 never hit VFP-disabled traps.
    cpu_cc = "cortex_a8+no_movt+strict_align-neon-vfp3-vfp2+soft_float"
    common = [str(ZIG), "cc", "-target", "arm-freestanding-eabi", f"-mcpu={cpu_cc}", "-marm"]
    run_cmd(
        common
        + [
            "-O2",
            "-Wall",
            "-Wextra",
            "-Werror",
            "-ffreestanding",
            "-fshort-wchar",
            "-fno-builtin",
            "-fno-pic",
            "-fno-stack-protector",
            "-fno-unwind-tables",
            "-fno-asynchronous-unwind-tables",
            "-c",
            str(HERE / "flasher.c"),
            "-o",
            "flasher.o",
        ],
        forbid_warnings=True,
    )
    run_cmd(common + ["-Wno-unused-command-line-argument", "-c", "imports.s", "-o", "imports.o"], forbid_warnings=True)
    run_cmd(
        [
            str(ZIG),
            "build-exe",
            "flasher.o",
            "imports.o",
            "-target",
            "arm-freestanding-eabi",
            f"-mcpu={cpu_cc}",
            "-T",
            "layout.ld",
            "--emit-relocs",
            "-femit-bin=flasher.elf",
            "-fentry=AzeraFlasherEntry",
        ],
        forbid_warnings=True,
    )

    with (BUILD / "flasher.elf").open("rb") as f:
        elf = ELFFile(f)
        syms = elf.get_section_by_name(".symtab")
        unresolved = [s.name for s in syms.iter_symbols() if s["st_shndx"] == "SHN_UNDEF" and s.name]
        assert not unresolved, f"Unresolved symbols: {unresolved}"

        sections = []
        for name, flags in [(".text", 0x60000020), (".data", 0xC0000040), (".idata", 0xC0000040)]:
            sec = elf.get_section_by_name(name)
            data = sec.data()
            vs = sec["sh_size"]
            if name == ".data":
                bss = elf.get_section_by_name(".bss")
                if bss is not None:
                    vs = max(vs, bss["sh_addr"] + bss["sh_size"] - sec["sh_addr"])
            sections.append(dict(name=name, rva=sec["sh_addr"] - BASE, data=data, vs=vs, flags=flags))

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
                if t == 2:  # R_ARM_ABS32 -> PE HIGHLOW
                    assert target["sh_addr"] <= r["r_offset"] < target["sh_addr"] + target["sh_size"]
                    relocs.append(r["r_offset"] - BASE)
                elif t not in (0, 3, 28, 29, 40):
                    raise ValueError(f"Unsupported ARM relocation type {t} at {r['r_offset']:#x}")
        entry_rva = elf.header["e_entry"] - BASE

    reloc_data = b""
    unique_relocs = sorted(set(relocs))
    for page in sorted({x & ~4095 for x in unique_relocs}):
        vals = [0x3000 | (x & 4095) for x in unique_relocs if (x & ~4095) == page]
        if len(vals) & 1:
            vals.append(0)
        reloc_data += struct.pack("<II", page, 8 + len(vals) * 2) + struct.pack("<" + "H" * len(vals), *vals)

    last = sections[-1]
    rrva = align(last["rva"] + last["vs"], 4096)
    sections.append(dict(name=".reloc", rva=rrva, data=reloc_data, vs=len(reloc_data), flags=0x42000040))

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
        "<HBBIIIIII",
        header,
        o,
        0x10B,
        1,
        0,
        sections[0]["rawsize"],
        sum(s["rawsize"] for s in sections[1:]),
        0,
        entry_rva,
        sections[0]["rva"],
        sections[1]["rva"],
    )
    struct.pack_into("<III", header, o + 28, BASE, 4096, 512)
    struct.pack_into("<HHHHHH", header, o + 40, 4, 0, 1, 0, 4, 2)
    struct.pack_into("<IIII", header, o + 52, 0, align(rrva + len(reloc_data), 4096), headersize, 0)
    struct.pack_into("<HH", header, o + 68, 9, 0)
    struct.pack_into("<IIIIII", header, o + 72, 0x100000, 0x10000, 0x100000, 0x1000, 0, 16)
    idata = sections[2]
    struct.pack_into("<II", header, o + 96 + 8, idata["rva"], 40)
    struct.pack_into("<II", header, o + 96 + 5 * 8, rrva, len(reloc_data))
    for i, sec in enumerate(sections):
        pos = o + 224 + i * 40
        header[pos : pos + 8] = sec["name"].encode().ljust(8, b"\0")
        struct.pack_into(
            "<IIIIIIHHI",
            header,
            pos + 8,
            sec["vs"],
            sec["rva"],
            sec["rawsize"],
            sec["raw"],
            0,
            0,
            0,
            0,
            sec["flags"],
        )

    image = bytes(header) + b"".join(s["data"].ljust(s["rawsize"], b"\0") for s in sections)

    # Hard safety invariant: forbidden raw/bootloader tags must NEVER appear in binary!
    for forbidden in (b"DMPW", b"BIPO", b"BRAW"):
        assert forbidden not in image, f"Forbidden tag {forbidden!r} found in compiled binary!"

    OUT_EXE.write_bytes(image)

    # Post-build PE verification
    pe = pefile.PE(data=image)
    assert pe.FILE_HEADER.Machine == 0x1C2
    assert pe.OPTIONAL_HEADER.Subsystem == 9
    assert pe.OPTIONAL_HEADER.ImageBase == BASE
    assert len(pe.DIRECTORY_ENTRY_IMPORT) == 1
    assert pe.DIRECTORY_ENTRY_IMPORT[0].dll.lower() == b"coredll.dll"
    actual_imports = [imp.name.decode() for imp in pe.DIRECTORY_ENTRY_IMPORT[0].imports]
    assert actual_imports == names, (actual_imports, names)
    for imp in actual_imports:
        assert imp in coredll_map, f"Missing coredll export: {imp}"
    parsed_relocs = [e.rva for b in pe.DIRECTORY_ENTRY_BASERELOC for e in b.entries if e.type == 3]
    assert sorted(parsed_relocs) == unique_relocs
    assert not pe.get_warnings(), pe.get_warnings()

    report = dict(
        file=str(OUT_EXE),
        bytes=len(image),
        sha256=hashlib.sha256(image).hexdigest(),
        cpu_target=cpu_cc,
        optimization="-O2",
        compiler_warnings=0,
        machine="ARM/Thumb interworking 0x1c2",
        subsystem="Windows CE GUI 9",
        image_base=hex(BASE),
        entry=hex(BASE + entry_rva),
        sections=[dict(name=s["name"], rva=hex(s["rva"]), vs=s["vs"], rawsize=s["rawsize"]) for s in sections],
        imports=[dict(name=n, coredll_ordinal=coredll_map[n]) for n in actual_imports],
        highlow_relocations=len(parsed_relocs),
        elf_relocation_types=reloc_types,
        forbidden_tags_absent=["DMPW", "BIPO", "BRAW"],
    )
    (HERE / "build-validation.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    return report


if __name__ == "__main__":
    rep = build()
    print(json.dumps(rep, indent=2))
