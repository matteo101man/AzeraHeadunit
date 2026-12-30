"""Unified Flex + Revenant reverse-engineering and firmware reconstruction pipeline
for the 2013 Hyundai Azera HG (TI OMAP3530 / Windows CE 6.0 ARMv7) head unit.

Combines:
  - AZGDO/flex (native Windows flex.exe + flex-mcp.exe) for instant ARM32 PE32
    disassembly, Fear Mode lifting, patching, and BinDiff
  - WinCE ARM32 .pdata exception-table & coredll ordinal extraction so Flex sees
    100% of internal functions in stripped ROM/DiskA binaries
  - DatanoiseTV/revenant (local Python library, zero Docker required) for
    OMAP3530 MMIO peripheral classification, Device Tree (.dts) generation, and
    Mermaid architecture graphs
"""

from __future__ import annotations

import argparse
import json
import re
import struct
import subprocess
import sys
from collections import defaultdict
from pathlib import Path
from typing import Any

ROOT = Path(__file__).resolve().parents[2]
TOOLS_DIR = ROOT / "analysis" / "tools"
FLEX_DIR = TOOLS_DIR / "flex" / "flex-v0.2.0-windows-x86_64"
FLEX_EXE = FLEX_DIR / "flex.exe"
FLEX_MCP = FLEX_DIR / "flex-mcp.exe"
FLEX_TUI = FLEX_DIR / "flex-tui.exe"
REVENANT_DIR = TOOLS_DIR / "revenant"
GHIDRA_DIR = ROOT / "analysis" / "bluetooth-re" / "tools" / "ghidra_12.1.4_PUBLIC"
ZIG_EXE = ROOT / "analysis" / "collector-tools" / "ziglang" / "zig.exe"
COREDLL_EXPORTS_JSON = ROOT / "analysis" / "firmware" / "coredll-exports.json"
OS_EXTRACTED_WIN = ROOT / "analysis" / "firmware" / "os-extracted" / "fs" / "Windows"
PLATFORM_WIN = ROOT / "Azera-platform-backup" / "Run00000001" / "Windows"
EARLY_BOOT_BIN = ROOT / "analysis" / "firmware" / "early-boot-region.bin"
ORIGINAL_OS_NB0 = ROOT / "analysis" / "firmware" / "original-os.nb0"
ORIGINAL_CONFIG_BIN = ROOT / "analysis" / "firmware" / "original-config.bin"

sys.path.insert(0, str(TOOLS_DIR))
import azera_omap3530 as omap  # noqa: E402

try:
    import pefile
except ImportError:
    pefile = None


CORE_DRIVERS: tuple[tuple[str, str], ...] = (
    ("nk.exe", "WinCE 6.0 OAL / Kernel"),
    ("AutoStartUp.exe", "ROM Startup Manager / Write-Protect / Recovery"),
    ("AVNSysInit.exe", "ROM Early System Init"),
    ("AVNRecovery.exe", "ROM Recovery Launcher"),
    ("bus.dll", "OMAP3530 Bus / PRCM Power & Clock Driver"),
    ("dma.dll", "OMAP3530 SDMA Driver"),
    ("gpio.dll", "OMAP3530 GPIO1-6 Driver"),
    ("spi.dll", "OMAP3530 McSPI1-4 Driver"),
    ("uart.dll", "OMAP3530 UART1-3 Driver"),
    ("quart.dll", "Azera External GPMC 16550 Quad-UART (COM4 Parrot BT)"),
    ("mcbsp.dll", "OMAP3530 McBSP Audio Interface Driver"),
    ("saf7730wav.dll", "NXP SAF7730 Audio DSP / Wave Driver"),
    ("ddi.dll", "OMAP3530 DSS Display & SPI Backlight Driver"),
    ("digen_touch.dll", "Touchscreen Controller Driver"),
    ("camera.dll", "Rearview Camera / ISP Capture Driver"),
    ("omap2430_micommgr_cdp.dll", "Hyundai Micom Manager (MIM1:) Driver"),
    ("moviDisk.dll", "Samsung moviNAND eMMC / HSMMC & 0xBBD Flash Driver"),
    ("musbotg.dll", "OMAP3530 MUSB OTG Driver"),
    ("musbhcd.dll", "OMAP3530 USB Host Driver"),
    ("rtc.dll", "RTC / TWL4030 Clock Driver"),
)


def load_coredll_ordinals() -> dict[int, str]:
    if not COREDLL_EXPORTS_JSON.is_file():
        return {}
    raw = json.loads(COREDLL_EXPORTS_JSON.read_text(encoding="utf-8"))
    out: dict[int, str] = {}
    if isinstance(raw, dict):
        items = raw.get("exports", raw)
        if isinstance(items, list):
            for entry in items:
                if "ordinal" in entry and "name" in entry:
                    out[int(entry["ordinal"])] = str(entry["name"])
        elif isinstance(items, dict):
            for k, v in items.items():
                if k.isdigit():
                    out[int(k)] = str(v)
    elif isinstance(raw, list):
        for entry in raw:
            if isinstance(entry, dict) and "ordinal" in entry and "name" in entry:
                out[int(entry["ordinal"])] = str(entry["name"])
    return out


def resolve_driver_path(name: str) -> Path | None:
    for base in (OS_EXTRACTED_WIN, PLATFORM_WIN, ROOT / "My Device" / "DiskA" / "application"):
        cand = base / name
        if cand.is_file():
            return cand
    p = Path(name)
    return p if p.is_file() else None


def extract_pe_symbols(pe_path: Path, coredll_map: dict[int, str] | None = None) -> dict[str, Any]:
    """Extract exact ARM32 WinCE function symbols from .pdata + exports + entry + imports."""
    if pefile is None:
        raise RuntimeError("pefile is required")
    pe = pefile.PE(str(pe_path), fast_load=True)
    pe.parse_data_directories(
        directories=[
            pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_EXPORT"],
            pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_IMPORT"],
            pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_EXCEPTION"],
        ]
    )
    base = pe.OPTIONAL_HEADER.ImageBase
    entry_va = base + pe.OPTIONAL_HEADER.AddressOfEntryPoint

    # Map VA -> name (exports take priority over auto-generated sub_ names)
    funcs: dict[int, dict[str, Any]] = {}
    exports: list[dict[str, Any]] = []
    if hasattr(pe, "DIRECTORY_ENTRY_EXPORT"):
        for sym in pe.DIRECTORY_ENTRY_EXPORT.symbols:
            va = base + sym.address
            name = sym.name.decode("ascii", "ignore") if sym.name else f"ord_{sym.ordinal}"
            exports.append({"va": va, "ordinal": sym.ordinal, "name": name})
            funcs[va] = {"va": va, "end": 0, "name": name, "source": "export"}

    if entry_va != base and entry_va not in funcs:
        funcs[entry_va] = {"va": entry_va, "end": 0, "name": "EntryPoint", "source": "entry"}

    # Parse WinCE ARM .pdata (8 bytes/entry: BeginAddress VA, packed flags/len/prolog)
    # In WinCE ARM32 (ARMv4/ARMv5/ARMv7), .pdata entry is:
    #   uint32 BeginAddress (absolute VA)
    #   uint32 FlagBits: bits[0..7]=prolog_len, bits[8..29]=func_len (in insns), bit30=32bit, bit31=eh
    ex_dir = pe.OPTIONAL_HEADER.DATA_DIRECTORY[3]
    pdata_count = 0
    if ex_dir.VirtualAddress and ex_dir.Size:
        pdata_bytes = pe.get_data(ex_dir.VirtualAddress, ex_dir.Size)
        for off in range(0, len(pdata_bytes) - 7, 8):
            begin_va, flags = struct.unpack_from("<II", pdata_bytes, off)
            if begin_va == 0:
                continue
            pdata_count += 1
            func_insns = (flags >> 8) & 0x3FFFFF
            is_32bit = (flags >> 30) & 1
            byte_len = func_insns * (4 if is_32bit else 2)
            end_va = begin_va + byte_len if byte_len else 0
            clean_va = begin_va & ~1
            if clean_va in funcs:
                funcs[clean_va]["end"] = end_va
            else:
                funcs[clean_va] = {
                    "va": begin_va,
                    "end": end_va,
                    "name": f"sub_{clean_va:08x}",
                    "source": "pdata",
                }

    # Resolve imports (including COREDLL ordinal lookup!)
    imports: list[dict[str, Any]] = []
    if hasattr(pe, "DIRECTORY_ENTRY_IMPORT"):
        for desc in pe.DIRECTORY_ENTRY_IMPORT:
            dll_name = desc.dll.decode("ascii", "ignore")
            is_coredll = dll_name.lower() in ("coredll.dll", "k.coredll.dll")
            for imp in desc.imports:
                iname = imp.name.decode("ascii", "ignore") if imp.name else None
                if not iname and imp.ordinal is not None:
                    if is_coredll and coredll_map and imp.ordinal in coredll_map:
                        iname = f"{coredll_map[imp.ordinal]}@{imp.ordinal}"
                    else:
                        iname = f"ord_{imp.ordinal}"
                imports.append({"dll": dll_name, "name": iname or "?", "ordinal": imp.ordinal})

    sorted_funcs = sorted(funcs.values(), key=lambda f: f["va"])
    pe.close()
    return {
        "file": str(pe_path),
        "name": pe_path.name,
        "image_base": base,
        "entry_va": entry_va,
        "pdata_count": pdata_count,
        "export_count": len(exports),
        "function_count": len(sorted_funcs),
        "functions": sorted_funcs,
        "exports": exports,
        "imports": imports,
    }


def write_flex_symbols_tsv(sym_info: dict[str, Any], out_path: Path) -> None:
    out_path.parent.mkdir(parents=True, exist_ok=True)
    lines = [f"0x{f['va']:08x}\t{f['name']}" for f in sym_info["functions"]]
    out_path.write_text("\n".join(lines) + ("\n" if lines else ""), encoding="utf-8", newline="\n")


def scan_omap_mmio(data: bytes) -> list[dict[str, Any]]:
    """Scan 32-bit little-endian literal pools in ARM32 code/data for OMAP3530 MMIO addresses.

    Detects both raw physical addresses (0x48xxxxxx, 0x49xxxxxx, 0x6C..0x6Exxxxxx, 0x18xxxxxx)
    and WinCE kernel virtual addresses mapped through the Azera OEMAddressTable.
    """
    hits: dict[int, dict[str, Any]] = {}
    for off in range(0, len(data) - 3, 4):
        word = struct.unpack_from("<I", data, off)[0]
        # Skip low/trivial offsets and non-aligned garbage
        pa = None
        via = "physical"
        if (0x4800_0000 <= word < 0x5000_0000) or (0x6C00_0000 <= word < 0x6F00_0000) or (0x1800_0000 <= word < 0x1860_0000):
            pa = word
        elif 0x9400_0000 <= word < 0xC000_0000:
            pa, via = omap.kva_to_pa(word)
        if pa is None:
            continue
        anchor = omap.lookup_mmio_page(pa)
        if anchor is None:
            continue
        page = anchor.addr & ~0xFFF
        rec = hits.get(page)
        if rec is None:
            rec = {
                "base_pa": f"0x{anchor.addr:08x}",
                "peripheral": anchor.peripheral,
                "kind": anchor.kind,
                "count": 0,
                "via": set(),
                "sample_offsets": [],
            }
            hits[page] = rec
        rec["count"] += 1
        rec["via"].add(via)
        if len(rec["sample_offsets"]) < 6:
            rec["sample_offsets"].append(f"0x{pa - anchor.addr:x}")
    result = []
    for rec in sorted(hits.values(), key=lambda r: (-r["count"], r["base_pa"])):
        rec["via"] = sorted(rec["via"])
        result.append(rec)
    return result


def extract_interesting_strings(data: bytes, limit: int = 30) -> list[str]:
    pat = re.compile(
        r"(OMAP|EVM3530|SAF7730|TWL4030|TRITON|Parrot|CK5050|MICOM|MIM1|GPIO|SPI|I2C|UART|McBSP|McSPI|HSMMC|movi|GFCB|KERN|CONF|LOGO|BIPO|DMPR|DMPW|DiskA|DiskB|AutoStartUp|AVNRecovery|AVNSysInit|UComH|HGaMedia|systemCfg|writable\.cgf|COM\d|IRQ|DMA|LCD|BACKLIGHT|CAMERA|TOUCH|USB|RNDIS)",
        re.IGNORECASE,
    )
    found: list[str] = []
    seen: set[str] = set()
    for regex, enc in ((rb"[\x20-\x7e]{5,}", "ascii"), (rb"(?:[\x20-\x7e]\x00){5,}", "utf-16le")):
        for m in re.finditer(regex, data):
            s = m.group().decode(enc, "ignore").strip()
            if 5 <= len(s) <= 120 and pat.search(s) and s not in seen:
                seen.add(s)
                found.append(s)
                if len(found) >= limit:
                    return found
    return found


def cmd_doctor(_args: argparse.Namespace) -> int:
    patched = omap.patch_revenant_mcu_db(REVENANT_DIR)
    checks = [
        ("flex CLI", FLEX_EXE),
        ("flex-mcp server", FLEX_MCP),
        ("flex-tui IDE", FLEX_TUI),
        ("revenant repo", REVENANT_DIR / "revenant" / "__init__.py"),
        ("Ghidra 12.1.4", GHIDRA_DIR / "support" / "analyzeHeadless.bat"),
        ("Zig ARM compiler", ZIG_EXE),
        ("coredll-exports.json", COREDLL_EXPORTS_JSON),
        ("original-os.nb0", ORIGINAL_OS_NB0),
        ("early-boot-region.bin", EARLY_BOOT_BIN),
        ("original-config.bin", ORIGINAL_CONFIG_BIN),
    ]
    print("=== Azera Flex + Revenant Toolchain Doctor ===")
    ok_all = True
    for label, path in checks:
        exists = path.exists()
        status = "OK  " if exists else "MISS"
        if not exists:
            ok_all = False
        print(f"  [{status}] {label:24s} {path}")
    print(f"  [{'OK  ' if patched else 'MISS'}] {'Revenant OMAP3530 DB':24s} patched={patched}")
    return 0 if ok_all else 1


def cmd_symbols(args: argparse.Namespace) -> int:
    target = resolve_driver_path(args.binary)
    if target is None:
        print(f"ERROR: cannot find binary: {args.binary}", file=sys.stderr)
        return 1
    coredll_map = load_coredll_ordinals()
    info = extract_pe_symbols(target, coredll_map)
    out_tsv = Path(args.out) if args.out else (ROOT / "analysis" / "firmware" / "revenant-azera" / "symbols" / f"{target.name}.tsv")
    write_flex_symbols_tsv(info, out_tsv)
    print(f"{target.name}: base=0x{info['image_base']:08x} .pdata={info['pdata_count']} exports={info['export_count']} total_funcs={info['function_count']} -> {out_tsv}")
    return 0


def cmd_flex_export(args: argparse.Namespace) -> int:
    target = resolve_driver_path(args.binary)
    if target is None:
        print(f"ERROR: cannot find binary: {args.binary}", file=sys.stderr)
        return 1
    coredll_map = load_coredll_ordinals()
    info = extract_pe_symbols(target, coredll_map)
    out_dir = Path(args.out) if args.out else (ROOT / "analysis" / "firmware" / "revenant-azera" / "flex-workspaces" / target.stem)
    out_dir.mkdir(parents=True, exist_ok=True)
    sym_tsv = out_dir / f"{target.name}.symbols.tsv"
    write_flex_symbols_tsv(info, sym_tsv)
    cmd = [str(FLEX_EXE), "export", str(target), "--symbols", str(sym_tsv), "--out", str(out_dir / "workspace"), "--fear"]
    print("Running:", " ".join(cmd))
    r = subprocess.run(cmd, capture_output=True, text=True)
    print(r.stdout)
    if r.stderr:
        print(r.stderr, file=sys.stderr)
    return r.returncode


def cmd_scan_firmware(args: argparse.Namespace) -> int:
    # Ensure Revenant has our OMAP3530 anchors and import its models/DTS/graph generators!
    omap.patch_revenant_mcu_db(REVENANT_DIR)
    sys.path.insert(0, str(REVENANT_DIR))
    from revenant.models.peripheral import Peripheral, PinAssignment
    from revenant.models.report import AnalysisReport
    from revenant.models.target import Architecture, Endianness, Subject, Target
    from revenant.report.dts import render_dts
    from revenant.report.graphs import architecture_mermaid
    from revenant.tools import mcu_db

    out_dir = Path(args.out) if args.out else (ROOT / "analysis" / "firmware" / "revenant-azera")
    sym_dir = out_dir / "symbols"
    out_dir.mkdir(parents=True, exist_ok=True)
    sym_dir.mkdir(parents=True, exist_ok=True)

    coredll_map = load_coredll_ordinals()
    all_mmio_bases: set[int] = set()
    periph_sources: dict[str, dict[str, Any]] = {}
    module_reports: list[dict[str, Any]] = []

    # 1. Scan early-boot-region.bin (X-Loader @ 0x0, EBOOT @ 0x20000)
    if EARLY_BOOT_BIN.is_file():
        eb_bytes = EARLY_BOOT_BIN.read_bytes()
        for label, chunk in (("xldrinand (0x00000..0x05000)", eb_bytes[0:0x5000]), ("ebootinand (0x20000..0x43000)", eb_bytes[0x20000:0x43000])):
            mmio = scan_omap_mmio(chunk)
            for h in mmio:
                base_int = int(h["base_pa"], 16)
                all_mmio_bases.add(base_int)
                p = periph_sources.setdefault(h["base_pa"], {
                    "base_pa": h["base_pa"],
                    "peripheral": h["peripheral"],
                    "kind": h["kind"],
                    "total_hits": 0,
                    "modules": [],
                })
                p["total_hits"] += h["count"]
                p["modules"].append(label)
            module_reports.append({
                "name": label,
                "role": "Bootloader stage",
                "size": len(chunk),
                "pdata_functions": 0,
                "exports": 0,
                "mmio_hits": mmio,
                "key_strings": extract_interesting_strings(chunk, 20),
            })

    # 2. Scan all core ROM drivers & startup executables + generate Flex symbol TSVs
    for drv_name, role in CORE_DRIVERS:
        p = resolve_driver_path(drv_name)
        if p is None:
            continue
        raw = p.read_bytes()
        sym_info = extract_pe_symbols(p, coredll_map)
        write_flex_symbols_tsv(sym_info, sym_dir / f"{drv_name}.tsv")
        mmio = scan_omap_mmio(raw)
        for h in mmio:
            base_int = int(h["base_pa"], 16)
            all_mmio_bases.add(base_int)
            ps = periph_sources.setdefault(h["base_pa"], {
                "base_pa": h["base_pa"],
                "peripheral": h["peripheral"],
                "kind": h["kind"],
                "total_hits": 0,
                "modules": [],
            })
            ps["total_hits"] += h["count"]
            if drv_name not in ps["modules"]:
                ps["modules"].append(drv_name)
        module_reports.append({
            "name": drv_name,
            "role": role,
            "path": str(p),
            "size": len(raw),
            "image_base": f"0x{sym_info['image_base']:08x}",
            "entry_va": f"0x{sym_info['entry_va']:08x}",
            "pdata_functions": sym_info["pdata_count"],
            "exports": sym_info["export_count"],
            "total_symbols": sym_info["function_count"],
            "import_dlls": sorted({i["dll"] for i in sym_info["imports"]}),
            "mmio_hits": mmio,
            "key_strings": extract_interesting_strings(raw, 15),
        })

    # 3. Verify Revenant's deterministic mcu_db.identify_by_mmio recognizes OMAP3530!
    vendor, family, ev = mcu_db.identify_by_mmio(all_mmio_bases)

    # 4. Build Revenant AnalysisReport -> generate .dts and architecture.mmd!
    periph_objs: list[Peripheral] = []
    for base_hex, rec in sorted(periph_sources.items()):
        periph_objs.append(
            Peripheral(
                name=rec["peripheral"].split("(")[0].strip().lower().replace(" ", "_").replace("/", "_"),
                kind=rec["kind"],
                base_address=int(base_hex, 16),
                description=f"{rec['peripheral']} — observed in: {', '.join(rec['modules'][:6])}",
                evidence=list(rec["modules"]),
                confidence=0.95,
            )
        )

    # Seed verified Azera hardware pin mappings already proven across ROM/CERF/driver RE
    pin_objs: list[PinAssignment] = [
        PinAssignment(pin="GPIO28", signal="IRQ", peripheral="azera_ext_uart4", direction="in", evidence="CERF/quart.dll COM4 Parrot CK5050P @ 0x18000000", confidence=1.0),
        PinAssignment(pin="GPIO29", signal="IRQ", peripheral="azera_ext_uart5", direction="in", evidence="CERF/quart.dll COM5 @ 0x18200000", confidence=1.0),
        PinAssignment(pin="GPIO41", signal="IRQ", peripheral="azera_ext_uart6", direction="in", evidence="CERF/quart.dll COM6 @ 0x18400000", confidence=1.0),
        PinAssignment(pin="GPIO92", signal="RESET_N", peripheral="azera_ext_uart4", direction="out", evidence="HGaPcomH/btNeoP Parrot CK5050P hard reset", confidence=1.0),
        PinAssignment(pin="GPIO118", signal="IRQ_SYNC", peripheral="mcspi3", direction="in", evidence="ddi.dll ExtEscape 0x18A94/0x18A95 SPI3 ch3 IRQ65", confidence=1.0),
    ]

    report = AnalysisReport(
        firmware="Azera-HG-2013-firmware-prefix.bin",
        target=Target(
            subject=Subject.FIRMWARE_MCU,
            arch=Architecture.ARM,
            endianness=Endianness.LITTLE,
            vendor=vendor or "Texas Instruments",
            family=family or "OMAP3530",
            soc="OMAP3530 (Hyundai Azera HG / HACO Gen2.0)",
            cpu="cortex-a8",
            flash_size=0x0400_0000,
            ram_size=0x1000_0000,
            evidence=ev,
            confidence=1.0,
        ),
        peripherals=periph_objs,
        pinmap=pin_objs,
    )

    dts_text = render_dts(report.target, report.peripherals, report.pinmap)
    dts_text = dts_text.replace(
        "\tmemory@20000000 {\n\t\tdevice_type = \"memory\";\n\t\treg = <0x20000000 0x10000000>; /* TODO verify base/size */",
        "\tmemory@80000000 {\n\t\tdevice_type = \"memory\";\n\t\treg = <0x80000000 0x10000000>; /* Verified Azera OEMAddressTable: 256 MiB contiguous SDRAM */",
    )
    mmd_text = architecture_mermaid(report)

    (out_dir / "devicetree.dts").write_text(dts_text, encoding="utf-8", newline="\n")
    (out_dir / "architecture.mmd").write_text(mmd_text, encoding="utf-8", newline="\n")
    inventory_payload = {
        "soc_identification": {"vendor": vendor, "family": family, "evidence": ev},
        "total_peripherals": len(periph_sources),
        "total_modules_scanned": len(module_reports),
        "total_pdata_functions": sum(m["pdata_functions"] for m in module_reports),
        "peripherals": sorted(periph_sources.values(), key=lambda x: x["base_pa"]),
        "modules": module_reports,
    }
    (out_dir / "hardware-inventory.json").write_text(json.dumps(inventory_payload, indent=2), encoding="utf-8", newline="\n")

    # Human-readable summary markdown
    md_lines = [
        "# Azera HG (TI OMAP3530) Hardware & Firmware Inventory (Revenant + Flex)",
        "",
        f"- **Revenant MMIO Identification:** `{vendor} {family}`",
        f"- **Evidence:** {ev[0] if ev else 'n/a'}",
        f"- **Modules scanned:** {len(module_reports)} (2 boot stages + {len(module_reports) - 2} core WinCE ARM32 ROM binaries)",
        f"- **Exact `.pdata` functions extracted for Flex:** {inventory_payload['total_pdata_functions']:,}",
        f"- **Distinct OMAP3530 / Azera MMIO peripherals detected:** {len(periph_sources)}",
        "",
        "## Peripherals Discovered Across Bootloader & Core Drivers",
        "",
        "| Physical Base | Peripheral | Kind | Total Refs | Modules |",
        "|---|---|---|---:|---|",
    ]
    for rec in sorted(periph_sources.values(), key=lambda x: x["base_pa"]):
        mods = ", ".join(rec["modules"])
        md_lines.append(f"| `{rec['base_pa']}` | {rec['peripheral']} | `{rec['kind']}` | {rec['total_hits']} | {mods} |")

    md_lines += [
        "",
        "## Core Firmware Modules & Flex Symbol Sidecars",
        "",
        "| Module | Role | Base VA | `.pdata` Funcs | Exports | MMIO Blocks |",
        "|---|---|---|---:|---:|---:|",
    ]
    for m in module_reports:
        md_lines.append(
            f"| `{m['name']}` | {m['role']} | `{m.get('image_base', 'raw')}` | {m['pdata_functions']} | {m['exports']} | {len(m['mmio_hits'])} |"
        )

    (out_dir / "hardware-map.md").write_text("\n".join(md_lines) + "\n", encoding="utf-8", newline="\n")
    print(f"Identified: {vendor} {family}")
    print(f"Scanned {len(module_reports)} modules, extracted {inventory_payload['total_pdata_functions']} .pdata functions, found {len(periph_sources)} OMAP3530/Azera peripherals.")
    print(f"Outputs written to: {out_dir}")
    return 0


def main() -> int:
    ap = argparse.ArgumentParser(description="Azera Flex + Revenant firmware RE pipeline")
    sub = ap.add_subparsers(dest="cmd", required=True)
    sub.add_parser("doctor", help="Verify Flex, Revenant, Ghidra, Zig, and firmware backups")
    p_sym = sub.add_parser("symbols", help="Extract WinCE ARM32 .pdata/export symbols TSV for Flex")
    p_sym.add_argument("binary", help="Path or ROM binary name (e.g. moviDisk.dll)")
    p_sym.add_argument("-o", "--out", help="Output TSV path")
    p_fx = sub.add_parser("flex-export", help="Run Flex Fear Mode export with .pdata symbols")
    p_fx.add_argument("binary", help="Path or ROM binary name")
    p_fx.add_argument("-o", "--out", help="Output directory")
    p_sc = sub.add_parser("scan-firmware", help="Run Revenant+Flex OMAP3530 hardware/firmware scan")
    p_sc.add_argument("-o", "--out", help="Output directory (default: analysis/firmware/revenant-azera)")
    args = ap.parse_args()
    return {
        "doctor": cmd_doctor,
        "symbols": cmd_symbols,
        "flex-export": cmd_flex_export,
        "scan-firmware": cmd_scan_firmware,
    }[args.cmd](args)


if __name__ == "__main__":
    raise SystemExit(main())
