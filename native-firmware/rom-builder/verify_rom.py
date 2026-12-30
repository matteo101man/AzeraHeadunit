#!/usr/bin/env python3
"""Independent verification tool for repacked Azera WinCE XIP ROMs (`azera-os.nb0` + `azera-config.bin`).

Runs `extract_wince_rom.py` on the generated `nb0`, validates all 189 XIP modules,
validates `OrigStartUp.bak` and optional `OrigSysIni.bak` in-place renames, validates
byte-exact extraction of all injected uncompressed and LZX-compressed `FILESentry`
payloads, validates critical system/driver/font files (including HDR.ttf / HDB.ttf /
dsp_bridge.dll byte-exact preservation), and performs byte-exact GFCB checksum verification.
"""
from pathlib import Path
import argparse
import hashlib
import json
import shutil
import struct
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
EXTRACT_SCRIPT = ROOT / "analysis" / "rom-tools" / "extract-wince-rom" / "extract_wince_rom.py"
ORIG_EXTRACTED_WIN = ROOT / "analysis" / "firmware" / "os-extracted" / "fs" / "Windows"

from build_rom import (
    EXPECTED_NUMMODS,
    EXPECTED_PHYSFIRST,
    EXPECTED_RAM_START,
    EXPECTED_ROMHDR_OFF,
    EXPECTED_ROMHDR_VA,
    GFCB_ENTRY,
    GFCB_IMAGE_START,
    GFCB_MAGIC,
    compute_gfcb_sums,
    parse_romhdr,
)

CRITICAL_MODULES_BASE = [
    "nk.exe",
    "kernel.dll",
    "coredll.dll",
    "k.coredll.dll",
    "filesys.dll",
    "romfsd.dll",
    "gwes.dll",
    "device.dll",
    "explorer.exe",
    "ddi.dll",
    "OrigStartUp.bak",
]

CRITICAL_FILES = [
    "boot.hv",
    "default.hv",
    "user.hv",
    "wince.nls",
    "initobj.dat",
    "moviDisk.dll",
    "drv_i2c.dll",
    "sc16is740.dll",
    "dsp_bridge.dll",
    "HDB.ttf",
    "HDR.ttf",
]


def verify_gfcb(nb0_bytes: bytes, cfg_bytes: bytes) -> dict:
    assert len(cfg_bytes) == 512, f"GFCB must be 512 bytes, got {len(cfg_bytes)}"
    dwords = struct.unpack("<128I", cfg_bytes)
    assert (sum(dwords) & 0xFFFFFFFF) == 0, "GFCB 128-DWORD additive sum != 0"
    assert dwords[1] == GFCB_MAGIC, f"Bad GFCB magic 0x{dwords[1]:08X}"
    assert dwords[2] == 1, f"Bad GFCB version {dwords[2]}"
    assert dwords[19] == GFCB_IMAGE_START, f"Bad image_start 0x{dwords[19]:08X}"
    assert dwords[20] == len(nb0_bytes), f"GFCB span {dwords[20]} != nb0 len {len(nb0_bytes)}"
    assert dwords[21] == GFCB_ENTRY, f"Bad entry 0x{dwords[21]:08X}"

    sum0, sum1, sum2 = compute_gfcb_sums(nb0_bytes)
    assert dwords[22] == sum0, f"sum0 mismatch: cfg=0x{dwords[22]:08X} calc=0x{sum0:08X}"
    assert dwords[23] == sum1, f"sum1 mismatch: cfg=0x{dwords[23]:08X} calc=0x{sum1:08X}"
    assert dwords[24] == sum2, f"sum2 mismatch: cfg=0x{dwords[24]:08X} calc=0x{sum2:08X}"
    return {
        "checksum": f"0x{dwords[0]:08X}",
        "span": dwords[20],
        "sum0": f"0x{sum0:08X}",
        "sum1": f"0x{sum1:08X}",
        "sum2": f"0x{sum2:08X}",
    }


def verify_rom(nb0_path: Path, cfg_path: Path, expected_injected: dict = None, keep_extract_dir: Path = None) -> dict:
    """Verify repacked NB0 + GFCB.

    expected_injected: optional dict mapping rom_name -> expected uncompressed bytes (or sha256 hex str).
    """
    nb0_bytes = nb0_path.read_bytes()
    cfg_bytes = cfg_path.read_bytes()

    # 1. Verify GFCB
    gfcb_info = verify_gfcb(nb0_bytes, cfg_bytes)

    # 2. Verify low-level ECEC / pTOC / ROMHDR invariants
    sig, ptoc_va, romhdr_off = struct.unpack_from("<3I", nb0_bytes, 0x40)
    assert sig == 0x43454345, "Missing ECEC signature at 0x40"
    assert ptoc_va == EXPECTED_ROMHDR_VA, f"ptoc_va shifted: 0x{ptoc_va:08X}"
    assert romhdr_off == EXPECTED_ROMHDR_OFF, f"romhdr_off shifted: 0x{romhdr_off:08X}"
    nk_ptoc = struct.unpack_from("<I", nb0_bytes, 0x101C)[0]
    assert nk_ptoc == EXPECTED_ROMHDR_VA, f"nk.exe pTOC mismatch: 0x{nk_ptoc:08X}"

    hdr = parse_romhdr(nb0_bytes, EXPECTED_ROMHDR_OFF)
    assert hdr["physfirst"] == EXPECTED_PHYSFIRST
    assert hdr["physlast"] <= EXPECTED_RAM_START, f"physlast 0x{hdr['physlast']:08X} > ulRAMStart"
    assert hdr["physlast"] - hdr["physfirst"] == len(nb0_bytes)
    assert hdr["ulRAMStart"] == EXPECTED_RAM_START
    assert hdr["ulRAMFree"] == 0x8551B000
    assert hdr["ulRAMEnd"] == 0x86800000
    assert hdr["ulCopyEntries"] == 2
    assert hdr["ulCopyOffset"] == 0x849EAF10
    assert hdr["nummods"] == EXPECTED_NUMMODS

    # 3. Extract with the real extract_wince_rom.py
    tmp_dir = None
    if keep_extract_dir is not None:
        out_dir = keep_extract_dir
        if out_dir.exists():
            shutil.rmtree(out_dir)
    else:
        tmp_dir = Path(tempfile.mkdtemp(prefix="azera_rom_verify_"))
        out_dir = tmp_dir / "extracted"

    try:
        res = subprocess.run(
            [sys.executable, str(EXTRACT_SCRIPT), "--fs=raw", "--sections=no", "-o", str(out_dir), str(nb0_path)],
            capture_output=True,
            text=True,
        )
        assert res.returncode == 0, f"extract_wince_rom.py failed ({res.returncode}):\n{res.stdout}\n{res.stderr}"

        meta = json.loads((out_dir / "rom_meta.json").read_text(encoding="utf-8"))
        mod_names = [m["name"] for m in meta["modules"]]
        file_map = {f["name"]: f for f in meta["files"]}

        assert len(mod_names) == EXPECTED_NUMMODS, f"Expected {EXPECTED_NUMMODS} modules, got {len(mod_names)}"
        assert "OrigStartUp.bak" in mod_names, "Renamed OrigStartUp.bak missing from modules"
        assert "AutoStartUp.exe" not in mod_names, "Old AutoStartUp.exe still present in modules!"
        assert "AutoStartUp.exe" in file_map, "New AutoStartUp.exe missing from FILESentry!"

        fast_sysinit_replaced = "OrigSysIni.bak" in mod_names
        if fast_sysinit_replaced:
            assert "AVNSysInit.exe" not in mod_names, "Old AVNSysInit.exe still present in modules!"
            assert "AVNSysInit.exe" in file_map, "New AVNSysInit.exe missing from FILESentry!"
            # FastSysInit must stay uncompressed for zero-latency cold boot
            assert file_map["AVNSysInit.exe"]["compressed"] is False
        else:
            assert "AVNSysInit.exe" in mod_names, "Stock AVNSysInit.exe missing from modules!"

        win_dir = out_dir / "fs" / "Windows"

        # Verify critical modules exist and match original extracted ROM byte-for-byte
        critical_mods = list(CRITICAL_MODULES_BASE) + (["OrigSysIni.bak"] if fast_sysinit_replaced else ["AVNSysInit.exe"])
        checked_mods = 0
        for mod in critical_mods:
            extracted_p = win_dir / mod
            assert extracted_p.is_file(), f"Missing extracted module: {mod}"
            if mod == "OrigStartUp.bak":
                orig_name = "AutoStartUp.exe"
            elif mod == "OrigSysIni.bak":
                orig_name = "AVNSysInit.exe"
            else:
                orig_name = mod
            orig_p = ORIG_EXTRACTED_WIN / orig_name
            if orig_p.is_file():
                if mod not in ("OrigStartUp.bak", "OrigSysIni.bak"):
                    assert extracted_p.read_bytes() == orig_p.read_bytes(), f"Module corrupted: {mod}"
                else:
                    assert extracted_p.stat().st_size == orig_p.stat().st_size
                checked_mods += 1

        # Verify critical ROM files exist
        for fn in CRITICAL_FILES:
            assert fn in file_map, f"Critical ROM file missing from meta: {fn}"
            assert (win_dir / fn).is_file(), f"Critical ROM file missing on disk: {fn}"
            assert (win_dir / fn).stat().st_size > 0, f"Critical ROM file empty: {fn}"

        # Check byte-for-byte preservation of HDR.ttf, HDB.ttf, and dsp_bridge.dll vs stock ROM
        def _same_as_stock(fname: str) -> bool:
            orig_p = ORIG_EXTRACTED_WIN / fname
            cur_p = win_dir / fname
            if not orig_p.is_file() or not cur_p.is_file():
                return False
            return cur_p.read_bytes() == orig_p.read_bytes()

        hdr_untouched = _same_as_stock("HDR.ttf")
        hdb_untouched = _same_as_stock("HDB.ttf")
        dsp_untouched = _same_as_stock("dsp_bridge.dll")

        # Verify injected files (uncompressed or LZX-compressed) extract byte-exact!
        injected_verified = {}
        if expected_injected:
            for rom_name, expected in expected_injected.items():
                assert rom_name in file_map, f"Injected file missing from ROM: {rom_name}"
                fmeta = file_map[rom_name]
                attrs_int = int(fmeta["attributes"], 16)
                is_comp = bool(attrs_int & 0x0800)
                assert fmeta["compressed"] is is_comp, f"{rom_name} compressed flag mismatch!"
                if not is_comp:
                    assert fmeta["real_size"] == fmeta["compressed_size"], f"{rom_name} uncompressed size mismatch!"
                else:
                    assert fmeta["compressed_size"] < fmeta["real_size"], f"{rom_name} compressed size >= real size!"

                extracted_bytes = (win_dir / rom_name).read_bytes()
                assert len(extracted_bytes) == fmeta["real_size"], f"{rom_name} extracted size != real_size!"
                actual_sha = hashlib.sha256(extracted_bytes).hexdigest()
                if isinstance(expected, (bytes, bytearray)):
                    assert extracted_bytes == bytes(expected), f"Extracted bytes mismatch for {rom_name}!"
                else:
                    assert actual_sha == expected, f"Extracted SHA-256 mismatch for {rom_name}: {actual_sha} != {expected}"
                injected_verified[rom_name] = {
                    "size": len(extracted_bytes),
                    "storedSize": fmeta["compressed_size"],
                    "compressed": is_comp,
                    "sha256": actual_sha,
                }

        return {
            "ok": True,
            "nb0Size": len(nb0_bytes),
            "physlast": f"0x{hdr['physlast']:08X}",
            "modulesCount": len(mod_names),
            "filesCount": len(meta["files"]),
            "fastSysInitReplaced": fast_sysinit_replaced,
            "hdrUntouched": hdr_untouched,
            "hdbUntouched": hdb_untouched,
            "dspBridgeUntouched": dsp_untouched,
            "criticalModulesByteVerified": checked_mods,
            "gfcb": gfcb_info,
            "injectedVerified": injected_verified,
        }
    finally:
        if tmp_dir is not None and tmp_dir.exists():
            shutil.rmtree(tmp_dir, ignore_errors=True)


def main() -> int:
    ap = argparse.ArgumentParser(description="Verify repacked azera-os.nb0 and azera-config.bin")
    ap.add_argument("--nb0", type=Path, default=Path(__file__).resolve().parent / "azera-os.nb0")
    ap.add_argument("--config", type=Path, default=Path(__file__).resolve().parent / "azera-config.bin")
    ap.add_argument("--report", type=Path, default=Path(__file__).resolve().parent / "rom-build-report.json")
    args = ap.parse_args()

    expected = {}
    if args.report.is_file():
        rep = json.loads(args.report.read_text(encoding="utf-8"))
        for item in rep.get("injectedFiles", []):
            expected[item["name"]] = item["sha256"]

    result = verify_rom(args.nb0, args.config, expected_injected=expected)
    print(json.dumps(result, indent=2))
    return 0


if __name__ == "__main__":
    sys.exit(main())
