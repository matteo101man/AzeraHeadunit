#!/usr/bin/env python3
"""Build azera-uboot-eboot.bin — Bare-Metal ARMv7-A Cortex-A8 Zero-Brick Stage-2 Bootloader.

Compiles start.S, uart3.c, wdt2.c, hsmmc1.c, crc32.c, main.c using local Zig 0.13.0:
  -target arm-freestanding-eabi -mcpu=cortex_a8 -marm -O2
Linked at exact physical SDRAM PA 0x87E00000 (stock XLDR load address).
Hard-enforces:
  - 0 compiler warnings (-Wall -Wextra -Werror)
  - 0 undefined ELF symbols
  - Entry point == 0x87E00000, first word is ARM branch (0xEA......)
  - Binary size strictly <= 0x3FE00 bytes (261,632 bytes)
"""
from pathlib import Path
import hashlib
import json
import struct
import subprocess
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
sys.path.insert(0, str(ROOT / "analysis" / "collector-tools"))

from elftools.elf.elffile import ELFFile

ZIG = ROOT / "analysis" / "collector-tools" / "ziglang" / "zig.exe"
BUILD = HERE / "build"
BUILD.mkdir(parents=True, exist_ok=True)

OUT_ELF = BUILD / "stage2.elf"
OUT_BIN = HERE / "azera-uboot-eboot.bin"
OUT_MANIFEST = HERE / "stage2-manifest.json"

LOAD_PA = 0x87E00000
MAX_BYTES = 0x3FE00

C_SOURCES = ["uart3.c", "wdt2.c", "hsmmc1.c", "crc32.c", "main.c"]
S_SOURCES = ["start.S"]


def run_cmd(args, forbid_warnings: bool = True):
    r = subprocess.run(args, cwd=BUILD, capture_output=True, text=True)
    if r.returncode != 0:
        raise RuntimeError(f"Command failed ({r.returncode}): {args}\n{r.stdout}\n{r.stderr}")
    if forbid_warnings and r.stderr.strip():
        raise RuntimeError(f"Compiler warnings/stderr forbidden: {args}\n{r.stderr.strip()}")


def elf_to_flat_bin(elf_path: Path) -> tuple[bytes, dict]:
    """Extract contiguous flat binary starting at LOAD_PA from PT_LOAD segments."""
    with elf_path.open("rb") as f:
        elf = ELFFile(f)
        assert elf.header["e_entry"] == LOAD_PA, f"Bad entry {elf.header['e_entry']:#x} != {LOAD_PA:#x}"

        syms = elf.get_section_by_name(".symtab")
        assert syms is not None, "Missing .symtab"
        undef = [s.name for s in syms.iter_symbols() if s["st_shndx"] == "SHN_UNDEF" and s.name]
        assert not undef, f"Undefined ELF symbols: {undef}"

        sym_map = {}
        for s in syms.iter_symbols():
            if s.name in (
                "_start", "_reset", "stage2_main",
                "azera_jump_linux", "azera_jump_wince", "azera_jump_raw",
                "azera_golden_bounce_stub", "azera_golden_bounce_stub_end",
                "__image_start", "__image_end", "__image_size",
                "__bss_start", "__bss_end",
            ):
                sym_map[s.name] = s["st_value"]

        chunks = []
        max_end = LOAD_PA
        for seg in elf.iter_segments():
            if seg["p_type"] != "PT_LOAD" or seg["p_filesz"] == 0:
                continue
            paddr = seg["p_paddr"]
            assert paddr >= LOAD_PA, f"Segment below LOAD_PA: {paddr:#x}"
            data = seg.data()
            chunks.append((paddr, data))
            max_end = max(max_end, paddr + len(data))

        total_len = max_end - LOAD_PA
        buf = bytearray(total_len)
        for paddr, data in chunks:
            off = paddr - LOAD_PA
            buf[off:off + len(data)] = data

        return bytes(buf), sym_map


def build():
    assert ZIG.is_file(), f"Missing Zig compiler: {ZIG}"

    objs = []
    # Assemble start.S
    for s in S_SOURCES:
        obj = BUILD / (Path(s).stem + ".o")
        run_cmd([
            str(ZIG), "cc",
            "-target", "arm-freestanding-eabi",
            "-mcpu=cortex_a8", "-marm",
            "-Wno-unused-command-line-argument",
            "-c", str(HERE / s),
            "-o", str(obj),
        ])
        objs.append(str(obj))

    # Compile C sources (Cortex-A8 ARMv7-A soft-float, freestanding, zero warnings)
    cpu_cc = "cortex_a8-neon-vfp3-vfp2+soft_float"
    for c in C_SOURCES:
        obj = BUILD / (Path(c).stem + ".o")
        run_cmd([
            str(ZIG), "cc",
            "-target", "arm-freestanding-eabi",
            f"-mcpu={cpu_cc}", "-marm",
            "-O2", "-ffreestanding", "-fno-builtin", "-fno-pic",
            "-fno-stack-protector", "-fno-unwind-tables", "-fno-asynchronous-unwind-tables",
            "-Wall", "-Wextra", "-Werror",
            "-I", str(HERE),
            "-c", str(HERE / c),
            "-o", str(obj),
        ])
        objs.append(str(obj))

    # Link ELF at exact 0x87E00000
    run_cmd([
        str(ZIG), "build-exe",
        *objs,
        "-target", "arm-freestanding-eabi",
        "-mcpu=cortex_a8",
        "-T", str(HERE / "stage2.ld"),
        f"-femit-bin={OUT_ELF}",
        "-fentry=_start",
    ])

    flat_bin, sym_map = elf_to_flat_bin(OUT_ELF)
    assert len(flat_bin) <= MAX_BYTES, f"Binary too large: {len(flat_bin):#x} > {MAX_BYTES:#x}"
    assert len(flat_bin) >= 32, f"Binary unexpectedly tiny: {len(flat_bin)}"

    word0, magic = struct.unpack_from("<II", flat_bin, 0)
    assert (word0 & 0xFF000000) == 0xEA000000, f"First word {word0:#010x} is not ARM B instruction"
    assert magic == 0x42555A41, f"Expected AZUB magic at +0x04, got {magic:#010x}"

    OUT_BIN.write_bytes(flat_bin)
    sha256 = hashlib.sha256(flat_bin).hexdigest()

    manifest = {
        "file": str(OUT_BIN),
        "elf": str(OUT_ELF),
        "bytes": len(flat_bin),
        "bytes_hex": hex(len(flat_bin)),
        "max_bytes": MAX_BYTES,
        "max_bytes_hex": hex(MAX_BYTES),
        "headroom_bytes": MAX_BYTES - len(flat_bin),
        "load_pa": hex(LOAD_PA),
        "first_word": hex(word0),
        "sha256": sha256,
        "compiler": "zig 0.13.0 (-target arm-freestanding-eabi -mcpu=cortex_a8 -marm -O2)",
        "compiler_warnings": 0,
        "undefined_symbols": 0,
        "bounce_stub_bytes": sym_map["azera_golden_bounce_stub_end"] - sym_map["azera_golden_bounce_stub"],
        "bss_bytes": sym_map["__bss_end"] - sym_map["__bss_start"],
        "symbols": {k: hex(v) for k, v in sorted(sym_map.items())},
    }
    OUT_MANIFEST.write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(manifest, indent=2))
    return manifest


if __name__ == "__main__":
    build()
