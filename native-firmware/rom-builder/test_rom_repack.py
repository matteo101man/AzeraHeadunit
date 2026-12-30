#!/usr/bin/env python3
"""Automated unit & integration test suite for the Azera WinCE XIP ROM Builder.

Tests:
  1. GFCB self-check: `build_gfcb(original-os.nb0, original-config.bin)` reproduces
     `original-config.bin` byte-for-byte (SHA-256 exact match).
  2. Real ARM `kernel.dll` (`0x8404F7EC` `CEDecompressROM`) executed in Unicorn ARM
     verifying our WinCE 6.0 LZX compressor (`wince_lzx.py`) across zero blocks,
     incompressible random blocks, partial blocks, real `GMarket.exe` pages, and
     demand-paged random-access `skip=4096/8192` reads.
  3. Tier-0 (tail-only) repack: injects AzeraBootSupervisor.exe + AzeraFastSysInit.exe +
     azera-firmware.json with ZERO files removed (numfiles 75 -> 78), verifying both
     `OrigStartUp.bak` and `OrigSysIni.bak` in-place renames via `extract_wince_rom.py`.
  4. Tier-1 (GAC-reclaimed, uncompressed) repack: medium payload with HDR.ttf/HDB.ttf untouched.
  5. Production full Tier-1-LZX build: injects real `AzeraBootSupervisor.exe` (Cortex-A8) +
     real `AzeraFastSysInit.exe` (Cortex-A8) + real 1.95 MB `GMarket.exe` (LZX-compressed) +
     real `AzeraFlasher.exe` + real `AzeraChainload.exe` + `azera-firmware.json`, verifying:
       - Uses Tier 1 (`reclaimTier == 1`, `fontsUntouched == True`, `fontRelocation is None`)!
       - Bit-for-bit determinism across repeated builds
       - Full `extract_wince_rom.py` extraction with zero errors
       - All 189 modules intact (`OrigStartUp.bak` + `OrigSysIni.bak`)
       - Byte-exact extraction of ALL injected files (uncompressed + LZX-compressed GMarket.exe)
       - `HDR.ttf` (2,131,992 B), `HDB.ttf` (704,820 B), and `dsp_bridge.dll` (2,465,792 B)
         are 100% byte-for-byte untouched vs `original-os.nb0`!
       - Byte-exact GFCB zero-DWORD-sum and 3x 10,000,000-byte chunk checksums
       - `physlast <= 0x85500000` (`ulRAMStart` untouched)
"""
from pathlib import Path
import hashlib
import json
import os
import shutil
import struct
import tempfile
import unittest

from unicorn import Uc, UC_ARCH_ARM, UC_MODE_ARM, UC_HOOK_CODE
from unicorn.arm_const import (
    UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3,
    UC_ARM_REG_SP, UC_ARM_REG_LR, UC_ARM_REG_PC,
)

ROOT = Path(__file__).resolve().parents[2]
ROM_DIR = Path(__file__).resolve().parent
ORIG_NB0 = ROOT / "analysis" / "firmware" / "original-os.nb0"
ORIG_CFG = ROOT / "analysis" / "firmware" / "original-config.bin"
SUPERVISOR_EXE = ROOT / "native-firmware" / "supervisor" / "AzeraBootSupervisor.exe"
FAST_SYSINIT_EXE = ROOT / "native-firmware" / "fast-sysinit" / "AzeraFastSysInit.exe"
GMARKET_EXE = ROOT / "usb-sky-menu" / "GMarket-replacement-v1-candidate" / "GMarket.exe"
FLASHER_EXE = ROOT / "native-firmware" / "flasher" / "AzeraFlasher.exe"
CHAINLOAD_EXE = ROOT / "linux-bsp" / "chainloader" / "AzeraChainload.exe"

from build_rom import ORIG_CFG_SHA256, build_gfcb, build_rom
from verify_rom import verify_rom
from wince_lzx import compress_rom_file


def _decompress_with_real_kernel_dll(orig_nb0: bytes, comp_bytes: bytes, out_len: int, skip: int = 0) -> bytes:
    """Execute the REAL ARM kernel.dll CEDecompressROM (0x8404F7EC) from original-os.nb0 in Unicorn."""
    uc = Uc(UC_ARCH_ARM, UC_MODE_ARM)
    uc.mem_map(0x84000000, 0x01900000)
    uc.mem_write(0x84001000, orig_nb0)

    # Apply original COPYentry table at 0x849EAF10 so kernel.dll globals are initialized
    for i in range(2):
        src, dst, clen, _dlen = struct.unpack_from("<4I", orig_nb0, 0x849EAF10 - 0x84001000 + i * 16)
        if clen > 0:
            uc.mem_write(dst, orig_nb0[src - 0x84001000 : src - 0x84001000 + clen])

    STACK = 0x86000000
    INBUF = 0x86100000
    OUTBUF = 0x86300000
    HEAP = 0x86500000
    EXIT_ADDR = 0x86FF0000
    uc.mem_map(STACK, 0x40000)
    uc.mem_map(INBUF, 0x200000)
    uc.mem_map(OUTBUF, 0x200000)
    uc.mem_map(HEAP, 0x200000)
    uc.mem_map(EXIT_ADDR, 0x1000)
    uc.mem_write(INBUF, comp_bytes)
    heap_cursor = [HEAP]

    def hook_fn(uc_i, addr, size, ud):
        if addr == 0x8404BFC4:
            sz = uc_i.reg_read(UC_ARM_REG_R0)
            ptr = heap_cursor[0]
            heap_cursor[0] += (sz + 0xFFF) & ~0xFFF
            uc_i.reg_write(UC_ARM_REG_R0, ptr)
            uc_i.reg_write(UC_ARM_REG_PC, uc_i.reg_read(UC_ARM_REG_LR))
        elif addr == EXIT_ADDR:
            uc_i.emu_stop()

    uc.hook_add(UC_HOOK_CODE, hook_fn, begin=0x8404BFC4, end=0x8404BFC8)
    uc.hook_add(UC_HOOK_CODE, hook_fn, begin=EXIT_ADDR, end=EXIT_ADDR + 4)

    sp = STACK + 0x3F000
    uc.mem_write(sp, struct.pack("<3I", skip, 1, 4096))
    uc.reg_write(UC_ARM_REG_R0, INBUF)
    uc.reg_write(UC_ARM_REG_R1, len(comp_bytes))
    uc.reg_write(UC_ARM_REG_R2, OUTBUF)
    uc.reg_write(UC_ARM_REG_R3, out_len)
    uc.reg_write(UC_ARM_REG_SP, sp)
    uc.reg_write(UC_ARM_REG_LR, EXIT_ADDR)

    uc.emu_start(0x8404F7EC, EXIT_ADDR, count=50_000_000)
    rc = uc.reg_read(UC_ARM_REG_R0)
    assert rc == out_len, f"Real kernel.dll CEDecompressROM returned 0x{rc:08X} != {out_len}"
    return bytes(uc.mem_read(OUTBUF, out_len))


class TestWinCERomRepack(unittest.TestCase):
    def setUp(self):
        self.tmp = Path(tempfile.mkdtemp(prefix="azera_rom_test_"))

    def tearDown(self):
        shutil.rmtree(self.tmp, ignore_errors=True)

    def test_01_gfcb_reproduces_original_config_byte_for_byte(self):
        orig_nb0 = ORIG_NB0.read_bytes()
        orig_cfg = ORIG_CFG.read_bytes()
        rebuilt = build_gfcb(orig_nb0, orig_cfg)
        self.assertEqual(rebuilt, orig_cfg)
        self.assertEqual(hashlib.sha256(rebuilt).hexdigest(), ORIG_CFG_SHA256)

    def test_02_lzx_verified_by_real_arm_kernel_dll_in_unicorn(self):
        orig_nb0 = ORIG_NB0.read_bytes()
        gm_bytes = GMARKET_EXE.read_bytes()

        # Verify zero block, incompressible random block, partial block, and real GMarket PE pages
        samples = [
            b"\x00" * 4096,
            os.urandom(4096),
            (b"AzeraOMAP3530CortexA8!" * 90)[:1675],
            gm_bytes[:16384],
        ]
        for sample in samples:
            comp = compress_rom_file(sample)
            got = _decompress_with_real_kernel_dll(orig_nb0, comp, len(sample), skip=0)
            self.assertEqual(got, sample)

        # Also verify demand-paged random-access paging (skip=4096 and skip=8192)
        comp_16k = compress_rom_file(gm_bytes[:16384])
        page1 = _decompress_with_real_kernel_dll(orig_nb0, comp_16k, 4096, skip=4096)
        page2 = _decompress_with_real_kernel_dll(orig_nb0, comp_16k, 4096, skip=8192)
        self.assertEqual(page1, gm_bytes[4096:8192])
        self.assertEqual(page2, gm_bytes[8192:12288])

    def test_03_tier0_tail_only_supervisor_and_fast_sysinit(self):
        sup_bytes = SUPERVISOR_EXE.read_bytes()
        fsi_bytes = FAST_SYSINIT_EXE.read_bytes()
        out_nb0 = self.tmp / "t0.nb0"
        out_cfg = self.tmp / "t0-config.bin"
        rep = build_rom(
            ORIG_NB0,
            ORIG_CFG,
            out_nb0,
            out_cfg,
            injected_files=[
                {"rom_name": "AutoStartUp.exe", "data": sup_bytes},
                {"rom_name": "AVNSysInit.exe", "data": fsi_bytes},
            ],
            firmware_version="1.1.0-t0-test",
        )
        self.assertEqual(rep["reclaimTier"], 0)
        self.assertTrue(rep["fontsUntouched"])
        self.assertTrue(rep["fastSysInitReplaced"])
        self.assertEqual(rep["romhdr"]["nummods"], 189)
        self.assertEqual(rep["romhdr"]["numfiles"], 78)  # 75 + AutoStartUp + AVNSysInit + manifest

        ver = verify_rom(
            out_nb0,
            out_cfg,
            expected_injected={
                "AutoStartUp.exe": sup_bytes,
                "AVNSysInit.exe": fsi_bytes,
            },
        )
        self.assertTrue(ver["ok"])
        self.assertTrue(ver["fastSysInitReplaced"])
        self.assertTrue(ver["hdrUntouched"])
        self.assertTrue(ver["hdbUntouched"])
        self.assertTrue(ver["dspBridgeUntouched"])

    def test_04_tier1_gac_reclaimed_medium_payload(self):
        sup_bytes = SUPERVISOR_EXE.read_bytes()
        fake_ui = b"MZ" + bytes((i * 37) & 0xFF for i in range(524286))  # 512 KB
        fake_flasher = b"MZ" + bytes((i * 19) & 0xFF for i in range(32766))  # 32 KB
        fake_chain = b"MZ" + bytes((i * 53) & 0xFF for i in range(16382))  # 16 KB

        out_nb0 = self.tmp / "t1.nb0"
        out_cfg = self.tmp / "t1-config.bin"
        rep = build_rom(
            ORIG_NB0,
            ORIG_CFG,
            out_nb0,
            out_cfg,
            injected_files=[
                {"rom_name": "AutoStartUp.exe", "data": sup_bytes},
                {"rom_name": "GMarket.exe", "data": fake_ui},
                {"rom_name": "AzeraFlasher.exe", "data": fake_flasher},
                {"rom_name": "AzeraChainload.exe", "data": fake_chain},
            ],
            firmware_version="1.1.0-t1-test",
        )
        self.assertEqual(rep["reclaimTier"], 1)
        self.assertTrue(rep["fontsUntouched"])
        self.assertIsNone(rep["fontRelocation"])
        self.assertEqual(rep["lzxCompressedFiles"], [])  # Fits uncompressed in Tier 1!
        self.assertEqual(rep["romhdr"]["numfiles"], 75 - 14 + 5)  # 66

        ver = verify_rom(
            out_nb0,
            out_cfg,
            expected_injected={
                "AutoStartUp.exe": sup_bytes,
                "GMarket.exe": fake_ui,
                "AzeraFlasher.exe": fake_flasher,
                "AzeraChainload.exe": fake_chain,
            },
        )
        self.assertTrue(ver["ok"])
        self.assertTrue(ver["hdrUntouched"])
        self.assertTrue(ver["hdbUntouched"])

    def test_05_production_tier1_lzx_zero_font_aliasing_and_determinism(self):
        sup_bytes = SUPERVISOR_EXE.read_bytes()
        fsi_bytes = FAST_SYSINIT_EXE.read_bytes()
        gm_bytes = GMARKET_EXE.read_bytes()
        fl_bytes = FLASHER_EXE.read_bytes()
        ch_bytes = CHAINLOAD_EXE.read_bytes()

        nb0_a = self.tmp / "prod_a.nb0"
        cfg_a = self.tmp / "prod_a.bin"
        nb0_b = self.tmp / "prod_b.nb0"
        cfg_b = self.tmp / "prod_b.bin"

        injected = [
            {"rom_name": "AutoStartUp.exe", "data": sup_bytes},
            {"rom_name": "AVNSysInit.exe", "data": fsi_bytes},
            {"rom_name": "GMarket.exe", "data": gm_bytes},
            {"rom_name": "AzeraFlasher.exe", "data": fl_bytes},
            {"rom_name": "AzeraChainload.exe", "data": ch_bytes},
        ]
        rep_a = build_rom(ORIG_NB0, ORIG_CFG, nb0_a, cfg_a, injected, firmware_version="1.1.0-native-a8")
        rep_b = build_rom(ORIG_NB0, ORIG_CFG, nb0_b, cfg_b, injected, firmware_version="1.1.0-native-a8")

        # Strict bit-for-bit determinism
        self.assertEqual(rep_a["nb0Sha256"], rep_b["nb0Sha256"])
        self.assertEqual(rep_a["configSha256"], rep_b["configSha256"])

        # Zero font aliasing! Strictly Tier 1 (fits uncompressed if <=1.76 MB, or auto-LZX if larger)
        self.assertEqual(rep_a["reclaimTier"], 1)
        self.assertTrue(rep_a["fontsUntouched"])
        self.assertIsNone(rep_a["fontRelocation"])
        self.assertTrue(rep_a["fastSysInitReplaced"])

        extract_dir = self.tmp / "ext_prod"
        ver = verify_rom(
            nb0_a,
            cfg_a,
            expected_injected={
                "AutoStartUp.exe": sup_bytes,
                "AVNSysInit.exe": fsi_bytes,
                "GMarket.exe": gm_bytes,
                "AzeraFlasher.exe": fl_bytes,
                "AzeraChainload.exe": ch_bytes,
            },
            keep_extract_dir=extract_dir,
        )
        self.assertTrue(ver["ok"])
        self.assertEqual(ver["modulesCount"], 189)
        self.assertTrue(ver["fastSysInitReplaced"])
        self.assertTrue(ver["hdrUntouched"])
        self.assertTrue(ver["hdbUntouched"])
        self.assertTrue(ver["dspBridgeUntouched"])

        # Verify HDB.ttf (704,820 B) and HDR.ttf (2,131,992 B) are distinct and 100% original!
        hdb = (extract_dir / "fs" / "Windows" / "HDB.ttf").read_bytes()
        hdr = (extract_dir / "fs" / "Windows" / "HDR.ttf").read_bytes()
        self.assertEqual(len(hdb), 704820)
        self.assertEqual(len(hdr), 2131992)
        self.assertNotEqual(hdb, hdr)

        # Verify azera-firmware.json extracts and parses cleanly
        manifest = json.loads((extract_dir / "fs" / "Windows" / "azera-firmware.json").read_text(encoding="utf-8"))
        self.assertEqual(manifest["version"], "1.1.0-native-a8")
        self.assertEqual(manifest["renamedFactoryLauncher"]["to"], "OrigStartUp.bak")
        self.assertEqual(manifest["renamedSysInit"]["to"], "OrigSysIni.bak")

    def test_06_tier1_lzx_compression_avoids_tier2_font_aliasing_for_2mb_payload(self):
        sup_bytes = SUPERVISOR_EXE.read_bytes()
        fsi_bytes = FAST_SYSINIT_EXE.read_bytes()
        # 2.1 MB payload exceeds raw 1.76 MB GAC_ARENA -> auto-engages WinCE LZX to keep HDR.ttf untouched!
        big_ui = (GMARKET_EXE.read_bytes()[:262144] * 8) + b"\x00" * 1024  # 2,098,176 bytes

        out_nb0 = self.tmp / "lzx.nb0"
        out_cfg = self.tmp / "lzx-config.bin"
        rep = build_rom(
            ORIG_NB0,
            ORIG_CFG,
            out_nb0,
            out_cfg,
            injected_files=[
                {"rom_name": "AutoStartUp.exe", "data": sup_bytes},
                {"rom_name": "AVNSysInit.exe", "data": fsi_bytes},
                {"rom_name": "GMarket.exe", "data": big_ui},
            ],
            firmware_version="1.1.0-lzx-test",
        )
        self.assertEqual(rep["reclaimTier"], 1)
        self.assertTrue(rep["fontsUntouched"])
        self.assertIsNone(rep["fontRelocation"])
        self.assertEqual(rep["lzxCompressedFiles"], ["GMarket.exe"])

        ver = verify_rom(
            out_nb0,
            out_cfg,
            expected_injected={
                "AutoStartUp.exe": sup_bytes,
                "AVNSysInit.exe": fsi_bytes,
                "GMarket.exe": big_ui,
            },
        )
        self.assertTrue(ver["ok"])
        self.assertTrue(ver["hdrUntouched"])
        self.assertTrue(ver["hdbUntouched"])
        self.assertTrue(ver["dspBridgeUntouched"])
        self.assertTrue(ver["injectedVerified"]["GMarket.exe"]["compressed"])
        self.assertLess(
            ver["injectedVerified"]["GMarket.exe"]["storedSize"],
            ver["injectedVerified"]["GMarket.exe"]["size"],
        )


if __name__ == "__main__":
    unittest.main(verbosity=2)
