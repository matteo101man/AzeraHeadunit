#!/usr/bin/env python3
"""Deterministic WinCE 6.0 XIP ROM Builder for the 2013 Hyundai Azera HG (OMAP3530).

Transforms `analysis/firmware/original-os.nb0` -> `azera-os.nb0` + `azera-config.bin` (GFCB)
without shifting ANY of the 189 existing XIP modules, without moving `ulRAMStart` (0x85500000),
`ulRAMFree` (0x8551B000), `ulRAMEnd` (0x86800000), or `ulCopyEntries` (0x85506000..0x85517714).

Strategy (empirically verified against original-os.nb0, extract_wince_rom.py, real ARM kernel.dll, and CERF):
  1. Rename TOCentry[183] filename string in-place at VA 0x8442AFEC (file 0x00429FEC) from
     "AutoStartUp.exe" (15 bytes) to "OrigStartUp.bak" (15 bytes). Zero XIP shift.
  2. When `--fast-sysinit` is supplied (injecting `AVNSysInit.exe`), rename TOCentry[187]
     filename string in-place at VA 0x84A70FE0 (file 0x00A6FFE0) from "AVNSysInit.exe"
     (14 bytes) to "OrigSysIni.bak" (14 bytes), and inject `AzeraFastSysInit.exe` as an
     uncompressed ROM FILESentry `AVNSysInit.exe` (saving 1,020 ms on every cold boot).
  3. Keep ROMHDR at its exact original VA 0x854F47EC (file 0x014F37EC), so ECEC+4, ECEC+8,
     and nk.exe's pTOC at VA 0x8400201C remain 100% intact.
  4. Place injected file payloads strictly inside verified non-overlapping arenas below
     ulRAMStart (0x85500000):
       - Tier 0 (Tail):  [table_end .. 0x85500000) (~38 KB). Zero files removed.
       - Tier 1 (GAC):   reclaims ONLY the 14 unused .NET CF 2.0 GAC FILESentry blobs
                         [0x84EE0E1C .. 0x8508EB1C) (1,760,512 bytes contiguous).
                         If uncompressed payloads exceed Tier 1 (e.g., 1.95 MB GMarket.exe),
                         applies native WinCE 6.0 LZX ROM compression (`wince_lzx.py`,
                         `FILE_ATTRIBUTE_COMPRESSED` 0x0800) to large non-boot payloads (>=64 KB),
                         shrinking GMarket.exe from 1.95 MB to ~1.03 MB so ALL injected files
                         fit inside Tier 1 with **HDR.ttf, HDB.ttf, and dsp_bridge.dll 100% UNTOUCHED**!
       - Tier 2 (Fonts): fallback ONLY if payloads still exceed Tier 1 even after LZX compression.
  5. Generate exact 512-byte GFCB (`azera-config.bin`) matching EBOOT's checksum protocol.
"""
from pathlib import Path
import argparse
import hashlib
import json
import struct
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "analysis" / "rom-tools" / "extract-wince-rom"))
sys.path.insert(0, str(Path(__file__).resolve().parent))

from wince_decompr.wincedecompr import CEDecompressROM
from wince_lzx import compress_rom_file

DEFAULT_ORIG_NB0 = ROOT / "analysis" / "firmware" / "original-os.nb0"
DEFAULT_ORIG_CFG = ROOT / "analysis" / "firmware" / "original-config.bin"
DEFAULT_SUPERVISOR = ROOT / "native-firmware" / "supervisor" / "AzeraBootSupervisor.exe"
DEFAULT_BOOT_SPLASH = ROOT / "native-firmware" / "boot-splash" / "AzeraBootSplash.exe"
DEFAULT_FAST_SYSINIT = ROOT / "native-firmware" / "fast-sysinit" / "AzeraFastSysInit.exe"
DEFAULT_GMARKET = ROOT / "usb-sky-menu" / "GMarket-replacement-v1-candidate" / "GMarket.exe"
DEFAULT_FLASHER = ROOT / "native-firmware" / "flasher" / "AzeraFlasher.exe"
DEFAULT_BOOT_FLASHER = ROOT / "native-firmware" / "boot-flasher" / "AzeraBootFlasher.exe"
DEFAULT_CHAINLOAD = ROOT / "linux-bsp" / "chainloader" / "AzeraChainload.exe"
DEFAULT_CHAINLOAD_DRV = ROOT / "linux-bsp" / "chainloader" / "AzeraChainloadDrv.dll"

ORIG_NB0_SHA256 = "3e71b7a72255a7688926314886c76b232c0c39ebaf514cd7c09866d6f996497c"
ORIG_NB0_SIZE = 21977108
ORIG_CFG_SHA256 = "12e2babde1c37f2a9c9efc5dd6eee09e156c714a09bc2f737fd7af621da8a321"

ROMHDR_SIZE = 84
TOCENTRY_SIZE = 32
FILEENTRY_SIZE = 28

ROMHDR_FMT = "<17I2HI2I"
TOCENTRY_FMT = "<8I"
FILEENTRY_FMT = "<7I"

EXPECTED_PHYSFIRST = 0x84001000
EXPECTED_ROMHDR_VA = 0x854F47EC
EXPECTED_ROMHDR_OFF = 0x014F37EC
EXPECTED_RAM_START = 0x85500000
EXPECTED_NUMMODS = 189
EXPECTED_NUMFILES = 75

EXPECTED_AUTOSTARTUP_IDX = 183
EXPECTED_AUTOSTARTUP_NAME_VA = 0x8442AFEC

EXPECTED_AVNSYSINIT_IDX = 187
EXPECTED_AVNSYSINIT_NAME_VA = 0x84A70FE0

GFCB_MAGIC = 0x42434647  # "GFCB"
GFCB_IMAGE_START = 0x80001000
GFCB_ENTRY = 0x8000AADC
GFCB_CHUNK_SIZE = 10_000_000

FILE_ATTR_READONLY = 0x0001
FILE_ATTR_HIDDEN = 0x0002
FILE_ATTR_SYSTEM = 0x0004
FILE_ATTR_COMPRESSED = 0x0800

# Verified contiguous reclaimable arenas in original-os.nb0 (zero overlaps with any module/file)
GAC_FILE_INDICES = list(range(48, 62))  # 14 .NET CF 2.0 GAC DLLs
GAC_ARENA_START = 0x84EE0E1C
GAC_ARENA_END = 0x8508EB1C  # 4-byte aligned floor of 0x8508EB1F (1,760,512 bytes)

HDB_FILE_INDEX = 70
HDR_FILE_INDEX = 71
FONT_ARENA_START = 0x85232230
FONT_ARENA_END = 0x854E6B7C  # 2,836,812 bytes contiguous

# Files kept strictly uncompressed for zero-latency cold boot
ALWAYS_UNCOMPRESSED_NAMES = {"autostartup.exe", "avnsysinit.exe", "azera-firmware.json"}
LZX_COMPRESS_THRESHOLD = 65536  # Only LZX-compress payloads >= 64 KB when needed to avoid font aliasing


def align4(v: int) -> int:
    return (v + 3) & ~3


def read_cstr(buf: bytes, off: int) -> str:
    end = buf.index(b"\x00", off)
    return buf[off:end].decode("ascii")


def parse_romhdr(buf: bytes, off: int) -> dict:
    names = [
        "dllfirst", "dlllast", "physfirst", "physlast", "nummods",
        "ulRAMStart", "ulRAMFree", "ulRAMEnd",
        "ulCopyEntries", "ulCopyOffset", "ulProfileLen", "ulProfileOffset",
        "numfiles", "ulKernelFlags", "ulFSRamPercent",
        "ulDrivglobStart", "ulDrivglobLen",
        "usCPUType", "usMiscFlags", "pExtensions",
        "ulTrackingStart", "ulTrackingLen",
    ]
    vals = struct.unpack_from(ROMHDR_FMT, buf, off)
    return dict(zip(names, vals))


def pack_romhdr(hdr: dict) -> bytes:
    keys = [
        "dllfirst", "dlllast", "physfirst", "physlast", "nummods",
        "ulRAMStart", "ulRAMFree", "ulRAMEnd",
        "ulCopyEntries", "ulCopyOffset", "ulProfileLen", "ulProfileOffset",
        "numfiles", "ulKernelFlags", "ulFSRamPercent",
        "ulDrivglobStart", "ulDrivglobLen",
        "usCPUType", "usMiscFlags", "pExtensions",
        "ulTrackingStart", "ulTrackingLen",
    ]
    return struct.pack(ROMHDR_FMT, *(hdr[k] for k in keys))


def compute_gfcb_sums(nb0: bytes) -> tuple:
    if len(nb0) % 4 != 0:
        raise ValueError(f"NB0 length {len(nb0)} is not 4-byte aligned")
    if len(nb0) > 3 * GFCB_CHUNK_SIZE:
        raise ValueError(f"NB0 length {len(nb0)} exceeds 30,000,000-byte GFCB 3-chunk limit")
    sums = []
    for i in range(3):
        start = i * GFCB_CHUNK_SIZE
        end = min(len(nb0), start + GFCB_CHUNK_SIZE)
        if start >= len(nb0):
            sums.append(0)
            continue
        chunk = nb0[start:end]
        count = len(chunk) // 4
        s = sum(struct.unpack_from(f"<{count}I", chunk, 0)) & 0xFFFFFFFF
        sums.append(s)
    return tuple(sums)


def build_gfcb(nb0: bytes, template_cfg: bytes) -> bytes:
    if len(template_cfg) != 512:
        raise ValueError(f"GFCB template must be 512 bytes, got {len(template_cfg)}")
    dwords = list(struct.unpack("<128I", template_cfg))
    if dwords[1] != GFCB_MAGIC:
        raise ValueError(f"Invalid GFCB magic: 0x{dwords[1]:08X}")
    if (sum(dwords) & 0xFFFFFFFF) != 0:
        raise ValueError("Template GFCB failed zero-DWORD-sum check")

    sum0, sum1, sum2 = compute_gfcb_sums(nb0)
    dwords[19] = GFCB_IMAGE_START
    dwords[20] = len(nb0)
    dwords[21] = GFCB_ENTRY
    dwords[22] = sum0
    dwords[23] = sum1
    dwords[24] = sum2
    dwords[0] = (-sum(dwords[1:])) & 0xFFFFFFFF

    out = struct.pack("<128I", *dwords)
    assert (sum(struct.unpack("<128I", out)) & 0xFFFFFFFF) == 0
    return out


class ArenaPool:
    """Deterministic contiguous VA allocator for ROM injection."""

    def __init__(self, arenas: list):
        self.arenas = [dict(a, cursor=align4(a["start"])) for a in arenas]

    def can_fit_all(self, sizes: list) -> bool:
        sim = [dict(a) for a in self.arenas]
        for sz in sorted(sizes, reverse=True):
            need = align4(sz)
            best = None
            for a in sim:
                avail = a["end"] - a["cursor"]
                if avail >= need:
                    if best is None or avail < (best["end"] - best["cursor"]):
                        best = a
            if best is None:
                return False
            best["cursor"] += need
        return True

    def alloc(self, size: int, label: str) -> tuple:
        need = align4(size)
        best = None
        for a in self.arenas:
            avail = a["end"] - a["cursor"]
            if avail >= need:
                if best is None or avail < (best["end"] - best["cursor"]):
                    best = a
        if best is None:
            raise MemoryError(
                f"Cannot allocate {size} bytes for {label}; arena free bytes: "
                + ", ".join(f"{a['name']}={a['end']-a['cursor']}" for a in self.arenas)
            )
        va = best["cursor"]
        best["cursor"] += need
        return va, best["name"]


def collect_protected_ranges(nb0: bytes, hdr: dict, ignore_file_indices: set) -> list:
    """Return every VA range belonging to modules, retained files, copy table, and boot headers."""
    load_off = hdr["physfirst"]
    toc_start = EXPECTED_ROMHDR_OFF + ROMHDR_SIZE
    files_start = toc_start + hdr["nummods"] * TOCENTRY_SIZE
    protected = [
        (load_off, load_off + 0x50, "ECEC_HEADER"),
        (load_off + 0x1000, load_off + 0x1050, "NK_FIXUP_PTOC"),
        (hdr["ulCopyOffset"], hdr["ulCopyOffset"] + hdr["ulCopyEntries"] * 16, "COPY_TABLE"),
    ]

    for i in range(hdr["nummods"]):
        off = toc_start + i * TOCENTRY_SIZE
        attrs, ft_lo, ft_hi, fsize, fname_va, e32_va, o32_va, loadoff_va = struct.unpack_from(TOCENTRY_FMT, nb0, off)
        name = read_cstr(nb0, fname_va - load_off)
        objcnt = struct.unpack_from("<H", nb0, e32_va - load_off)[0]
        protected.append((e32_va, e32_va + 112, f"MOD_E32:{name}"))
        protected.append((o32_va, o32_va + objcnt * 24, f"MOD_O32:{name}"))
        protected.append((fname_va, fname_va + len(name) + 1, f"MOD_NAME:{name}"))
        for s in range(objcnt):
            sv, sr, sp, sd, sa, sf = struct.unpack_from("<6I", nb0, (o32_va - load_off) + s * 24)
            if sp > 0 and sd >= load_off:
                protected.append((sd, sd + sp, f"MOD_SEC[{s}]:{name}"))

    for i in range(hdr["numfiles"]):
        off = files_start + i * FILEENTRY_SIZE
        attrs, ft_lo, ft_hi, real_sz, comp_sz, fname_va, loadoff = struct.unpack_from(FILEENTRY_FMT, nb0, off)
        name = read_cstr(nb0, fname_va - load_off)
        if i not in ignore_file_indices:
            protected.append((fname_va, fname_va + len(name) + 1, f"FILE_NAME:{name}"))
            if comp_sz > 0:
                protected.append((loadoff, loadoff + comp_sz, f"FILE_DATA[{i}]:{name}"))

    return protected


def assert_no_overlap(va_start: int, va_end: int, label: str, protected: list) -> None:
    for ps, pe, ptag in protected:
        if va_start < pe and va_end > ps:
            raise AssertionError(
                f"OVERLAP detected: {label} [0x{va_start:08X}..0x{va_end:08X}) "
                f"collides with {ptag} [0x{ps:08X}..0x{pe:08X})"
            )


def _compress_and_verify_item(raw_data: bytes, rom_name: str) -> bytes:
    """Compress raw_data with WinCE 6.0 LZX and self-verify round-trip via CEDecompressROM."""
    comp = compress_rom_file(raw_data)
    dcbuf = bytearray(len(raw_data) + 4096)
    rc = CEDecompressROM(comp, len(comp), dcbuf, len(raw_data), 0, 1, 4096)
    if rc != len(raw_data) or bytes(dcbuf[: len(raw_data)]) != raw_data:
        raise RuntimeError(f"WinCE LZX self-verification FAILED for {rom_name} (rc={rc}, expected={len(raw_data)})")
    return comp


def build_rom(
    orig_nb0_path: Path,
    orig_cfg_path: Path,
    out_nb0_path: Path,
    out_cfg_path: Path,
    injected_files: list,
    firmware_version: str = "1.1.0-native-a8",
    force_tier: int = 0,
    allow_lzx: bool = True,
    write_manifest_file: bool = True,
) -> dict:
    """Repack original-os.nb0 -> azera-os.nb0 + azera-config.bin.

    injected_files: list of dicts {rom_name: str, data: bytes, attrs: int (optional)}
    If `AVNSysInit.exe` is present in `injected_files`, stock TOCentry[187] `AVNSysInit.exe`
    is automatically renamed in-place to `OrigSysIni.bak` (14 bytes).
    """
    orig_nb0 = orig_nb0_path.read_bytes()
    orig_sha = hashlib.sha256(orig_nb0).hexdigest()
    if orig_sha != ORIG_NB0_SHA256 or len(orig_nb0) != ORIG_NB0_SIZE:
        raise ValueError(
            f"Unexpected original-os.nb0: size={len(orig_nb0)} sha256={orig_sha} "
            f"(expected {ORIG_NB0_SIZE}, {ORIG_NB0_SHA256})"
        )

    orig_cfg = orig_cfg_path.read_bytes()
    if hashlib.sha256(orig_cfg).hexdigest() != ORIG_CFG_SHA256:
        raise ValueError("Unexpected original-config.bin SHA-256")

    # Verify ECEC + ROMHDR + pTOC invariants
    ecec_sig, ptoc_va, romhdr_off_field = struct.unpack_from("<3I", orig_nb0, 0x40)
    assert ecec_sig == 0x43454345, f"Bad ECEC sig 0x{ecec_sig:08X}"
    assert ptoc_va == EXPECTED_ROMHDR_VA and romhdr_off_field == EXPECTED_ROMHDR_OFF
    nk_ptoc = struct.unpack_from("<I", orig_nb0, 0x101C)[0]
    assert nk_ptoc == EXPECTED_ROMHDR_VA, f"Unexpected nk.exe pTOC 0x{nk_ptoc:08X}"

    hdr = parse_romhdr(orig_nb0, EXPECTED_ROMHDR_OFF)
    assert hdr["physfirst"] == EXPECTED_PHYSFIRST
    assert hdr["ulRAMStart"] == EXPECTED_RAM_START
    assert hdr["nummods"] == EXPECTED_NUMMODS
    assert hdr["numfiles"] == EXPECTED_NUMFILES
    load_off = hdr["physfirst"]

    # Verify AutoStartUp.exe TOCentry[183] and AVNSysInit.exe TOCentry[187]
    toc_start = EXPECTED_ROMHDR_OFF + ROMHDR_SIZE
    files_start = toc_start + hdr["nummods"] * TOCENTRY_SIZE
    auto_off = toc_start + EXPECTED_AUTOSTARTUP_IDX * TOCENTRY_SIZE
    auto_entry = struct.unpack_from(TOCENTRY_FMT, orig_nb0, auto_off)
    auto_ft_lo, auto_ft_hi = auto_entry[1], auto_entry[2]
    assert auto_entry[4] == EXPECTED_AUTOSTARTUP_NAME_VA
    assert read_cstr(orig_nb0, EXPECTED_AUTOSTARTUP_NAME_VA - load_off) == "AutoStartUp.exe"

    sysinit_off = toc_start + EXPECTED_AVNSYSINIT_IDX * TOCENTRY_SIZE
    sysinit_entry = struct.unpack_from(TOCENTRY_FMT, orig_nb0, sysinit_off)
    assert sysinit_entry[4] == EXPECTED_AVNSYSINIT_NAME_VA
    assert read_cstr(orig_nb0, EXPECTED_AVNSYSINIT_NAME_VA - load_off) == "AVNSysInit.exe"

    # Parse existing FILESentry list
    orig_files = []
    for i in range(hdr["numfiles"]):
        off = files_start + i * FILEENTRY_SIZE
        attrs, ft_lo, ft_hi, real_sz, comp_sz, fname_va, loadoff = struct.unpack_from(FILEENTRY_FMT, orig_nb0, off)
        name = read_cstr(orig_nb0, fname_va - load_off)
        orig_files.append(
            dict(
                idx=i, attrs=attrs, ft_lo=ft_lo, ft_hi=ft_hi,
                real_sz=real_sz, comp_sz=comp_sz, fname_va=fname_va,
                loadoff=loadoff, name=name,
            )
        )

    # Normalize injected files and validate unique names
    items = []
    seen_names = set()
    for item in injected_files:
        rom_name = item["rom_name"]
        if rom_name.lower() in seen_names:
            raise ValueError(f"Duplicate injected filename: {rom_name}")
        seen_names.add(rom_name.lower())
        raw_data = bytes(item["data"])
        default_attr = (FILE_ATTR_READONLY | FILE_ATTR_SYSTEM) if rom_name.lower().endswith((".exe", ".dll")) else FILE_ATTR_READONLY
        base_attrs = item.get("attrs", default_attr) & ~FILE_ATTR_COMPRESSED
        items.append(
            dict(
                rom_name=rom_name,
                raw_data=raw_data,
                stored_data=raw_data,
                attrs=base_attrs,
                compressed=False,
            )
        )

    replace_sysinit = "avnsysinit.exe" in seen_names

    # Build deterministic azera-firmware.json manifest (always uncompressed)
    if write_manifest_file:
        manifest_obj = {
            "schema": "azera-native-firmware/v1",
            "version": firmware_version,
            "baseRomSha256": ORIG_NB0_SHA256,
            "renamedFactoryLauncher": {"from": "AutoStartUp.exe", "to": "OrigStartUp.bak"},
            "renamedSysInit": {"from": "AVNSysInit.exe", "to": "OrigSysIni.bak"} if replace_sysinit else None,
            "injectedFiles": [
                {
                    "name": it["rom_name"],
                    "size": len(it["raw_data"]),
                    "sha256": hashlib.sha256(it["raw_data"]).hexdigest(),
                    "attributes": f"0x{it['attrs']:04X}",
                }
                for it in items
            ],
        }
        manifest_bytes = (json.dumps(manifest_obj, indent=2, sort_keys=True) + "\n").encode("utf-8")
        items.append(
            dict(
                rom_name="azera-firmware.json",
                raw_data=manifest_bytes,
                stored_data=manifest_bytes,
                attrs=FILE_ATTR_READONLY,
                compressed=False,
            )
        )

    str_blob_size = sum(align4(len(it["rom_name"].encode("ascii")) + 1) for it in items)

    def _try_tier(tier: int, sizes: list) -> bool:
        removed_count = 0 if tier == 0 else len(GAC_FILE_INDICES)
        new_nf = hdr["numfiles"] - removed_count + len(items)
        tbl_end = align4(EXPECTED_ROMHDR_VA + ROMHDR_SIZE + hdr["nummods"] * TOCENTRY_SIZE + new_nf * FILEENTRY_SIZE)
        if tbl_end > EXPECTED_RAM_START:
            return False
        arenas = [{"name": "tail", "start": tbl_end, "end": EXPECTED_RAM_START}]
        extra = []
        if tier >= 1:
            arenas.append({"name": "gac_reclaimed", "start": GAC_ARENA_START, "end": GAC_ARENA_END})
        if tier >= 2:
            extra.append(orig_files[HDB_FILE_INDEX]["real_sz"])
            arenas.append({"name": "font_dedup_reclaimed", "start": FONT_ARENA_START, "end": FONT_ARENA_END})
        return ArenaPool(arenas).can_fit_all(sizes + extra)

    # Tier selection:
    #   1. Try Tier 0 (uncompressed, zero files removed)
    #   2. Try Tier 1 (uncompressed, 14 GAC files reclaimed, fonts untouched)
    #   3. If needed & allow_lzx: compress large non-boot payloads (>=64 KB) with native WinCE LZX
    #      and retry Tier 1 — eliminates Tier-2 HDR.ttf FontLink aliasing completely!
    #   4. Fallback to Tier 2 (font dedup) ONLY if even LZX-compressed payloads exceed Tier 1
    selected_tier = None
    lzx_compressed_names = []

    raw_sizes = [len(it["raw_data"]) for it in items] + [str_blob_size]
    if force_tier <= 0 and _try_tier(0, raw_sizes):
        selected_tier = 0
    elif force_tier <= 1 and _try_tier(1, raw_sizes):
        selected_tier = 1
    else:
        if allow_lzx and force_tier <= 1:
            for it in items:
                if it["rom_name"].lower() in ALWAYS_UNCOMPRESSED_NAMES:
                    continue
                if len(it["raw_data"]) >= LZX_COMPRESS_THRESHOLD:
                    comp = _compress_and_verify_item(it["raw_data"], it["rom_name"])
                    if len(comp) < len(it["raw_data"]):
                        it["stored_data"] = comp
                        it["attrs"] = it["attrs"] | FILE_ATTR_COMPRESSED
                        it["compressed"] = True
                        lzx_compressed_names.append(it["rom_name"])

            comp_sizes = [len(it["stored_data"]) for it in items] + [str_blob_size]
            if _try_tier(1, comp_sizes):
                selected_tier = 1
            elif _try_tier(2, comp_sizes):
                selected_tier = 2
        else:
            if _try_tier(2, raw_sizes):
                selected_tier = 2

    if selected_tier is None:
        raise MemoryError("Injected payloads exceed maximum safe capacity below ulRAMStart (0x85500000)")

    # Build ignore set for overlap verification
    reclaimed_file_indices = set()
    if selected_tier >= 1:
        reclaimed_file_indices.update(GAC_FILE_INDICES)
    if selected_tier >= 2:
        reclaimed_file_indices.update({HDB_FILE_INDEX, HDR_FILE_INDEX})

    protected = collect_protected_ranges(orig_nb0, hdr, reclaimed_file_indices)

    # Verify reclaimed arenas have ZERO overlaps with anything protected
    if selected_tier >= 1:
        assert_no_overlap(GAC_ARENA_START, GAC_ARENA_END, "GAC_ARENA", protected)
    if selected_tier >= 2:
        assert_no_overlap(FONT_ARENA_START, FONT_ARENA_END, "FONT_ARENA", protected)

    # Prepare mutable image buffer sized up to ulRAMStart (trimmed to physlast at the end)
    max_nb0_len = EXPECTED_RAM_START - load_off
    out_buf = bytearray(max_nb0_len)
    out_buf[: len(orig_nb0)] = orig_nb0

    # Step 1: In-place rename AutoStartUp.exe -> OrigStartUp.bak (exact 15-byte match)
    rename_fo = EXPECTED_AUTOSTARTUP_NAME_VA - load_off
    assert out_buf[rename_fo : rename_fo + 16] == b"AutoStartUp.exe\x00"
    out_buf[rename_fo : rename_fo + 16] = b"OrigStartUp.bak\x00"

    # Step 2: Optional in-place rename AVNSysInit.exe -> OrigSysIni.bak (exact 14-byte match)
    if replace_sysinit:
        sysinit_fo = EXPECTED_AVNSYSINIT_NAME_VA - load_off
        assert out_buf[sysinit_fo : sysinit_fo + 15] == b"AVNSysInit.exe\x00"
        out_buf[sysinit_fo : sysinit_fo + 15] = b"OrigSysIni.bak\x00"

    # Preserve HDB.ttf bytes before zeroing reclaimed arenas (used only if Tier 2 fallback fires)
    hdb_info = orig_files[HDB_FILE_INDEX]
    hdb_bytes = bytes(orig_nb0[hdb_info["loadoff"] - load_off : hdb_info["loadoff"] - load_off + hdb_info["comp_sz"]])
    assert hdb_info["real_sz"] == hdb_info["comp_sz"] == len(hdb_bytes)

    # Zero-fill reclaimed arenas for deterministic output
    if selected_tier >= 1:
        out_buf[GAC_ARENA_START - load_off : GAC_ARENA_END - load_off] = b"\x00" * (GAC_ARENA_END - GAC_ARENA_START)
    if selected_tier >= 2:
        out_buf[FONT_ARENA_START - load_off : FONT_ARENA_END - load_off] = b"\x00" * (FONT_ARENA_END - FONT_ARENA_START)

    # Build retained FILESentry list
    retained_files = []
    for f in orig_files:
        if selected_tier >= 1 and f["idx"] in GAC_FILE_INDICES:
            continue
        retained_files.append(dict(f))

    new_numfiles = len(retained_files) + len(items)
    table_end_va = align4(EXPECTED_ROMHDR_VA + ROMHDR_SIZE + hdr["nummods"] * TOCENTRY_SIZE + new_numfiles * FILEENTRY_SIZE)
    assert table_end_va <= EXPECTED_RAM_START

    # Zero any reclaimed tail of the old FILES table BEFORE placing any blobs into the tail arena
    old_files_end_fo = files_start + hdr["numfiles"] * FILEENTRY_SIZE
    new_files_end_fo = files_start + new_numfiles * FILEENTRY_SIZE
    if new_files_end_fo < old_files_end_fo:
        out_buf[new_files_end_fo:old_files_end_fo] = b"\x00" * (old_files_end_fo - new_files_end_fo)

    # Construct final ArenaPool
    arenas = [{"name": "tail", "start": table_end_va, "end": EXPECTED_RAM_START}]
    if selected_tier >= 1:
        arenas.append({"name": "gac_reclaimed", "start": GAC_ARENA_START, "end": GAC_ARENA_END})
    if selected_tier >= 2:
        arenas.append({"name": "font_dedup_reclaimed", "start": FONT_ARENA_START, "end": FONT_ARENA_END})
    pool = ArenaPool(arenas)

    placed_ranges = []

    def write_blob(va: int, blob: bytes, label: str) -> None:
        end_va = va + len(blob)
        assert load_off <= va and end_va <= EXPECTED_RAM_START, f"{label} out of ROM bounds"
        assert_no_overlap(va, end_va, label, protected)
        assert_no_overlap(va, end_va, label, placed_ranges)
        fo = va - load_off
        out_buf[fo : fo + len(blob)] = blob
        placed_ranges.append((va, end_va, label))

    # If Tier 2 fallback enabled, relocate HDB.ttf into gac_reclaimed and alias HDR.ttf -> relocated HDB.ttf
    font_reloc_info = None
    if selected_tier >= 2:
        gac_arena = next(a for a in pool.arenas if a["name"] == "gac_reclaimed")
        hdb_va = gac_arena["cursor"]
        gac_arena["cursor"] += align4(len(hdb_bytes))
        assert gac_arena["cursor"] <= gac_arena["end"]
        write_blob(hdb_va, hdb_bytes, "RELOC_HDB_TTF")
        for rf in retained_files:
            if rf["idx"] in (HDB_FILE_INDEX, HDR_FILE_INDEX):
                rf["loadoff"] = hdb_va
                rf["real_sz"] = len(hdb_bytes)
                rf["comp_sz"] = len(hdb_bytes)
                rf["attrs"] = rf["attrs"] & ~FILE_ATTR_COMPRESSED
        font_reloc_info = {
            "hdbRelocatedVa": f"0x{hdb_va:08X}",
            "hdrAliasedToHdb": True,
            "size": len(hdb_bytes),
        }

    # Allocate & write injected file payloads (largest-first for optimal contiguous packing)
    order = sorted(range(len(items)), key=lambda idx: len(items[idx]["stored_data"]), reverse=True)
    placements = {}
    for idx in order:
        it = items[idx]
        va, arena_name = pool.alloc(len(it["stored_data"]), f"INJECT_DATA:{it['rom_name']}")
        write_blob(va, it["stored_data"], f"INJECT_DATA:{it['rom_name']}")
        placements[idx] = (va, arena_name)

    # Allocate & write filename strings
    str_va, str_arena = pool.alloc(str_blob_size, "INJECT_FILENAMES")
    name_vas = {}
    cur_va = str_va
    for idx, it in enumerate(items):
        raw_name = it["rom_name"].encode("ascii") + b"\x00"
        write_blob(cur_va, raw_name, f"INJECT_NAME:{it['rom_name']}")
        name_vas[idx] = cur_va
        cur_va += align4(len(raw_name))

    # Compute final physlast (strictly <= ulRAMStart 0x85500000, 4-byte aligned)
    tail_arena = next(a for a in pool.arenas if a["name"] == "tail")
    new_physlast = align4(max(table_end_va, tail_arena["cursor"], hdr["physlast"]))
    assert new_physlast <= EXPECTED_RAM_START, f"physlast 0x{new_physlast:08X} exceeds ulRAMStart"

    # Write updated ROMHDR + preserved TOC (189) + new FILES table
    new_hdr = dict(hdr)
    new_hdr["physlast"] = new_physlast
    new_hdr["numfiles"] = new_numfiles

    out_buf[EXPECTED_ROMHDR_OFF : EXPECTED_ROMHDR_OFF + ROMHDR_SIZE] = pack_romhdr(new_hdr)

    # Emit retained + injected FILESentry records
    write_pos = files_start
    for rf in retained_files:
        struct.pack_into(
            FILEENTRY_FMT,
            out_buf,
            write_pos,
            rf["attrs"], rf["ft_lo"], rf["ft_hi"],
            rf["real_sz"], rf["comp_sz"], rf["fname_va"], rf["loadoff"],
        )
        write_pos += FILEENTRY_SIZE

    injected_report = []
    for idx, it in enumerate(items):
        data_va, arena_name = placements[idx]
        fname_va = name_vas[idx]
        real_sz = len(it["raw_data"])
        comp_sz = len(it["stored_data"])
        struct.pack_into(
            FILEENTRY_FMT,
            out_buf,
            write_pos,
            it["attrs"], auto_ft_lo, auto_ft_hi,
            real_sz, comp_sz, fname_va, data_va,
        )
        write_pos += FILEENTRY_SIZE
        injected_report.append(
            {
                "name": it["rom_name"],
                "size": real_sz,
                "storedSize": comp_sz,
                "compressed": it["compressed"],
                "sha256": hashlib.sha256(it["raw_data"]).hexdigest(),
                "attributes": f"0x{it['attrs']:04X}",
                "loadVa": f"0x{data_va:08X}",
                "nameVa": f"0x{fname_va:08X}",
                "arena": arena_name,
            }
        )

    assert write_pos == new_files_end_fo

    final_nb0 = bytes(out_buf[: new_physlast - load_off])
    assert len(final_nb0) == new_physlast - load_off
    assert len(final_nb0) % 4 == 0

    final_cfg = build_gfcb(final_nb0, orig_cfg)

    out_nb0_path.parent.mkdir(parents=True, exist_ok=True)
    out_cfg_path.parent.mkdir(parents=True, exist_ok=True)
    out_nb0_path.write_bytes(final_nb0)
    out_cfg_path.write_bytes(final_cfg)

    gfcb_dwords = struct.unpack("<128I", final_cfg)
    report = {
        "outputNb0": str(out_nb0_path),
        "outputConfig": str(out_cfg_path),
        "nb0Bytes": len(final_nb0),
        "nb0Sha256": hashlib.sha256(final_nb0).hexdigest(),
        "configBytes": len(final_cfg),
        "configSha256": hashlib.sha256(final_cfg).hexdigest(),
        "reclaimTier": selected_tier,
        "fontsUntouched": font_reloc_info is None,
        "fastSysInitReplaced": replace_sysinit,
        "lzxCompressedFiles": lzx_compressed_names,
        "romhdr": {
            "romhdrVa": f"0x{EXPECTED_ROMHDR_VA:08X}",
            "physfirst": f"0x{new_hdr['physfirst']:08X}",
            "physlast": f"0x{new_hdr['physlast']:08X}",
            "ulRAMStart": f"0x{new_hdr['ulRAMStart']:08X}",
            "ulRAMFree": f"0x{new_hdr['ulRAMFree']:08X}",
            "ulRAMEnd": f"0x{new_hdr['ulRAMEnd']:08X}",
            "nummods": new_hdr["nummods"],
            "numfiles": new_hdr["numfiles"],
            "ulCopyEntries": new_hdr["ulCopyEntries"],
            "ulCopyOffset": f"0x{new_hdr['ulCopyOffset']:08X}",
        },
        "gfcb": {
            "checksum": f"0x{gfcb_dwords[0]:08X}",
            "magic": "GFCB",
            "imageStart": f"0x{gfcb_dwords[19]:08X}",
            "span": f"0x{gfcb_dwords[20]:08X}",
            "entry": f"0x{gfcb_dwords[21]:08X}",
            "sum0": f"0x{gfcb_dwords[22]:08X}",
            "sum1": f"0x{gfcb_dwords[23]:08X}",
            "sum2": f"0x{gfcb_dwords[24]:08X}",
        },
        "fontRelocation": font_reloc_info,
        "injectedFiles": injected_report,
        "arenaUsage": [
            {
                "name": a["name"],
                "start": f"0x{a['start']:08X}",
                "end": f"0x{a['end']:08X}",
                "used": a["cursor"] - align4(a["start"]),
                "free": a["end"] - a["cursor"],
            }
            for a in pool.arenas
        ],
    }
    return report


def main() -> int:
    ap = argparse.ArgumentParser(description="Build deterministic Azera native WinCE XIP ROM (azera-os.nb0 + azera-config.bin)")
    ap.add_argument("--orig-nb0", type=Path, default=DEFAULT_ORIG_NB0)
    ap.add_argument("--orig-config", type=Path, default=DEFAULT_ORIG_CFG)
    ap.add_argument("--out-nb0", type=Path, default=Path(__file__).resolve().parent / "azera-os.nb0")
    ap.add_argument("--out-config", type=Path, default=Path(__file__).resolve().parent / "azera-config.bin")
    ap.add_argument("--out-report", type=Path, default=Path(__file__).resolve().parent / "rom-build-report.json")
    ap.add_argument("--supervisor", type=Path, default=DEFAULT_SUPERVISOR, help="Injected as AutoStartUp.exe")
    ap.add_argument("--boot-splash", type=Path, default=DEFAULT_BOOT_SPLASH, help="Injected as AzeraBootSplash.exe (animated G.Market AI heron)")
    ap.add_argument("--fast-sysinit", type=Path, default=DEFAULT_FAST_SYSINIT, help="Injected as AVNSysInit.exe (renaming stock to OrigSysIni.bak)")
    ap.add_argument("--no-fast-sysinit", action="store_true", help="Keep stock AVNSysInit.exe untouched")
    ap.add_argument("--gmarket", type=Path, default=DEFAULT_GMARKET, help="Injected as GMarket.exe (optional if missing)")
    ap.add_argument("--flasher", type=Path, default=DEFAULT_FLASHER, help="Optional AzeraFlasher.exe")
    ap.add_argument("--boot-flasher", type=Path, default=DEFAULT_BOOT_FLASHER, help="Optional AzeraBootFlasher.exe (zero-brick U-Boot & Linux slot utility)")
    ap.add_argument("--chainload", type=Path, default=DEFAULT_CHAINLOAD, help="Optional AzeraChainload.exe")
    ap.add_argument("--chainload-drv", type=Path, default=DEFAULT_CHAINLOAD_DRV, help="Optional kernel-mode AzeraChainloadDrv.dll (ACL1:)")
    ap.add_argument("--extra", action="append", default=[], help="Extra file as RomName=LocalPath")
    ap.add_argument("--version", default="1.2.0-native-a8")
    ap.add_argument("--force-tier", type=int, choices=(0, 1, 2), default=0)
    ap.add_argument("--no-lzx", action="store_true", help="Disable WinCE LZX compression for large payloads")
    args = ap.parse_args()

    injected = []
    if not args.supervisor.is_file():
        print(f"ERROR: supervisor binary not found: {args.supervisor}", file=sys.stderr)
        return 1
    injected.append({"rom_name": "AutoStartUp.exe", "data": args.supervisor.read_bytes()})

    if not args.no_fast_sysinit and args.fast_sysinit and args.fast_sysinit.is_file():
        injected.append({"rom_name": "AVNSysInit.exe", "data": args.fast_sysinit.read_bytes()})

    if args.gmarket and args.gmarket.is_file():
        injected.append({"rom_name": "GMarket.exe", "data": args.gmarket.read_bytes()})
    if args.boot_splash and args.boot_splash.is_file():
        injected.append({"rom_name": "AzeraBootSplash.exe", "data": args.boot_splash.read_bytes()})
    if args.flasher and args.flasher.is_file():
        injected.append({"rom_name": "AzeraFlasher.exe", "data": args.flasher.read_bytes()})
    if args.boot_flasher and args.boot_flasher.is_file():
        injected.append({"rom_name": "AzeraBootFlasher.exe", "data": args.boot_flasher.read_bytes()})
    if args.chainload and args.chainload.is_file():
        injected.append({"rom_name": "AzeraChainload.exe", "data": args.chainload.read_bytes()})
    if args.chainload_drv and args.chainload_drv.is_file():
        injected.append({"rom_name": "AzeraChainloadDrv.dll", "data": args.chainload_drv.read_bytes()})
    for spec in args.extra:
        if "=" not in spec:
            raise ValueError(f"--extra must be RomName=Path, got {spec!r}")
        rname, lpath = spec.split("=", 1)
        injected.append({"rom_name": rname, "data": Path(lpath).read_bytes()})

    report = build_rom(
        orig_nb0_path=args.orig_nb0,
        orig_cfg_path=args.orig_config,
        out_nb0_path=args.out_nb0,
        out_cfg_path=args.out_config,
        injected_files=injected,
        firmware_version=args.version,
        force_tier=args.force_tier,
        allow_lzx=not args.no_lzx,
    )
    args.out_report.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(report, indent=2))
    return 0


if __name__ == "__main__":
    sys.exit(main())
