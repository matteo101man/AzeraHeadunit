#!/usr/bin/env python3
"""
Packager for 2013 Hyundai Azera HG Dual-OS Linux Boot Slot (AZLN format).

Builds a sector-aligned `azera-linux-slot.bin` matching `azera_azln_t` in
`native-firmware/docs/azera_flash_layout.h`:
  - Bytes 0..511:          512-byte AZLN header with IEEE CRC32 + SHA-256
  - Bytes 512..zImage_end: ARMv7 zImage (padded to 512-byte sector boundary)
  - Bytes dtb_off..end:    OMAP3530 DTB (padded to 512-byte sector boundary)
"""

import argparse
import hashlib
import os
import struct
import sys
import zlib

AZERA_SECTOR_SIZE = 512
AZLN_MAGIC = 0x4E4C5A41  # "AZLN" LE
AZLN_VERSION = 1
AZLN_MAGIC_TAIL = (~AZLN_MAGIC) & 0xFFFFFFFF
ZIMAGE_ARM_MAGIC = 0x016F2818
DTB_BE_MAGIC = 0xD00DFEED
MAX_SLOT_B_BYTES = 0x0C00000  # 12 MiB (fits both 16 MiB Slot A and 12 MiB Slot B)


def align512(n: int) -> int:
    return (n + AZERA_SECTOR_SIZE - 1) & ~(AZERA_SECTOR_SIZE - 1)


def pack_slot(zimage_path: str, dtb_path: str, out_path: str, label: str) -> dict:
    zimg = open(zimage_path, "rb").read()
    dtb = open(dtb_path, "rb").read()

    if len(zimg) < 0x30:
        raise ValueError(f"zImage too small: {len(zimg)} bytes")
    zmagic = struct.unpack_from("<I", zimg, 0x24)[0]
    if zmagic != ZIMAGE_ARM_MAGIC:
        raise ValueError(f"Invalid ARM zImage magic at +0x24: 0x{zmagic:08X} (expected 0x{ZIMAGE_ARM_MAGIC:08X})")

    if len(dtb) < 40:
        raise ValueError(f"DTB too small: {len(dtb)} bytes")
    dmagic = struct.unpack_from(">I", dtb, 0x00)[0]
    if dmagic != DTB_BE_MAGIC:
        raise ValueError(f"Invalid DTB magic at +0x00: 0x{dmagic:08X} (expected 0x{DTB_BE_MAGIC:08X})")

    zimage_offset = AZERA_SECTOR_SIZE
    zimage_size = len(zimg)
    zimage_padded = align512(zimage_size)
    dtb_offset = zimage_offset + zimage_padded
    dtb_size = len(dtb)
    dtb_padded = align512(dtb_size)
    total_size = dtb_offset + dtb_padded

    if total_size > MAX_SLOT_B_BYTES:
        raise ValueError(
            f"Slot image {total_size} bytes exceeds 12 MiB Slot B limit ({MAX_SLOT_B_BYTES} bytes)"
        )

    zimage_crc = zlib.crc32(zimg) & 0xFFFFFFFF
    dtb_crc = zlib.crc32(dtb) & 0xFFFFFFFF
    zimage_sha = hashlib.sha256(zimg).digest()
    dtb_sha = hashlib.sha256(dtb).digest()

    label_bytes = label.encode("ascii", errors="replace")[:63].ljust(64, b"\x00")
    reserved = b"\x00" * 344

    # Pack fields [0x00..0x1F7] (504 bytes)
    body = struct.pack(
        "<IIIIIIII32s32s64s344s",
        AZLN_MAGIC,
        AZLN_VERSION,
        zimage_offset,
        zimage_size,
        dtb_offset,
        dtb_size,
        zimage_crc,
        dtb_crc,
        zimage_sha,
        dtb_sha,
        label_bytes,
        reserved,
    )
    assert len(body) == 504, f"Unexpected AZLN body size: {len(body)}"

    header_crc = zlib.crc32(body) & 0xFFFFFFFF
    header = body + struct.pack("<II", header_crc, AZLN_MAGIC_TAIL)
    assert len(header) == 512, f"Unexpected AZLN header size: {len(header)}"

    blob = bytearray(total_size)
    blob[0:512] = header
    blob[zimage_offset : zimage_offset + zimage_size] = zimg
    blob[dtb_offset : dtb_offset + dtb_size] = dtb

    os.makedirs(os.path.dirname(os.path.abspath(out_path)), exist_ok=True)
    with open(out_path, "wb") as f:
        f.write(blob)

    # Round-trip self-verification
    verify_slot(out_path)

    return {
        "slot_path": out_path,
        "slot_size": total_size,
        "slot_sha256": hashlib.sha256(blob).hexdigest(),
        "zimage_offset": zimage_offset,
        "zimage_size": zimage_size,
        "zimage_crc32": f"0x{zimage_crc:08X}",
        "zimage_sha256": zimage_sha.hex(),
        "dtb_offset": dtb_offset,
        "dtb_size": dtb_size,
        "dtb_crc32": f"0x{dtb_crc:08X}",
        "dtb_sha256": dtb_sha.hex(),
        "header_crc32": f"0x{header_crc:08X}",
        "label": label[:63],
    }


def verify_slot(slot_path: str) -> None:
    data = open(slot_path, "rb").read()
    if len(data) < 512 or (len(data) % 512) != 0:
        raise ValueError("Slot file is not sector-aligned")
    magic, ver, zoff, zsz, doff, dsz, zcrc, dcrc = struct.unpack_from("<IIIIIIII", data, 0)
    zsha = data[0x20:0x40]
    dsha = data[0x40:0x60]
    hcrc, tail = struct.unpack_from("<II", data, 0x1F8)

    assert magic == AZLN_MAGIC, f"Bad magic 0x{magic:08X}"
    assert ver == AZLN_VERSION, f"Bad version {ver}"
    assert tail == AZLN_MAGIC_TAIL, f"Bad tail 0x{tail:08X}"
    assert (zlib.crc32(data[:0x1F8]) & 0xFFFFFFFF) == hcrc, "Header CRC32 mismatch"

    zimg = data[zoff : zoff + zsz]
    dtb = data[doff : doff + dsz]
    assert (zlib.crc32(zimg) & 0xFFFFFFFF) == zcrc, "zImage CRC32 mismatch"
    assert (zlib.crc32(dtb) & 0xFFFFFFFF) == dcrc, "DTB CRC32 mismatch"
    assert hashlib.sha256(zimg).digest() == zsha, "zImage SHA-256 mismatch"
    assert hashlib.sha256(dtb).digest() == dsha, "DTB SHA-256 mismatch"


def main() -> int:
    ap = argparse.ArgumentParser(description="Pack Azera HG AZLN Linux flash slot image")
    ap.add_argument("--zimage", required=True, help="Path to ARMv7 zImage")
    ap.add_argument("--dtb", required=True, help="Path to omap3-hyundai-azera-hg.dtb")
    ap.add_argument("--out", required=True, help="Output azera-linux-slot.bin path")
    ap.add_argument("--label", default="Azera HG Mainline Linux 6.6 LTS", help="Build label (<=63 chars)")
    args = ap.parse_args()

    info = pack_slot(args.zimage, args.dtb, args.out, args.label)
    print(f"Packed AZLN slot: {info['slot_path']} ({info['slot_size']} bytes, {info['slot_size']/1048576:.2f} MiB)")
    print(f"  zImage: off=0x{info['zimage_offset']:X} size={info['zimage_size']} crc={info['zimage_crc32']} sha256={info['zimage_sha256']}")
    print(f"  DTB:    off=0x{info['dtb_offset']:X} size={info['dtb_size']} crc={info['dtb_crc32']} sha256={info['dtb_sha256']}")
    print(f"  Header: crc={info['header_crc32']} label='{info['label']}' (VERIFIED)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
