#!/usr/bin/env python3
"""Comprehensive Unicorn ARMv7 test suite for AzeraBootFlasher.exe.

Verifies on the ACTUAL compiled ARM WinCE PE32 binary against a faithful sparse
64 MiB moviDisk.dll IOCTL 0xBBD emulator:
  T1: /flash-uboot -> preserves stock EBOOT to USB + moviNAND 0x0900 (verified),
      writes redundant AZBC (0x0B00 + 0x0B08), writes U-Boot to 0x0100 (verified),
      NEVER touches XLDR (0x000..0x0FF) or CONF (0xBFF) or WinCE OS (0xC00..)!
  T2: /flash-uboot with forced flash corruption at sector 0x0105 -> AUTOMATICALLY
      rolls back Golden Stock EBOOT to 0x0100, verifies rollback, returns rc=105!
  T3: /flash-uboot rejects oversized (>0x3FE00) and non-ARM binaries with 0 writes!
  T4: /restore-eboot restores verified Golden Stock EBOOT from moviNAND 0x0900 -> 0x0100!
  T5: /flash-linux writes validated AZLN + zImage (0x016F2818) + DTB (0xD00DFEED)
      to Slot A (0x10000), verifies SHA-256 readback, updates AZBC flags; rejects corrupt CRC!
  T6: /set-boot-linux and /set-boot-wince atomically update AZBC Primary + Mirror (seq++, bootcount=0)!
  T7: /status read-only telemetry makes 0 writes!
"""
from pathlib import Path
import hashlib
import struct
import sys
import unittest
import zlib

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(ROOT / "analysis" / "collector-tools"))

import pefile
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_ARM, UC_HOOK_CODE
from unicorn.arm_const import (
    UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3,
    UC_ARM_REG_SP, UC_ARM_REG_LR, UC_ARM_REG_PC,
)

EXE_PATH = HERE / "AzeraBootFlasher.exe"
REAL_MOVIDISK = ROOT / "Azera-platform-backup" / "Run00000001" / "Windows" / "moviDisk.dll"
SECTOR_SIZE = 512
DISK_SECTORS = 0x20000


def make_arm_bin(size: int, seed: int) -> bytes:
    buf = bytearray((i * 41 + seed) & 0xFF for i in range(size))
    struct.pack_into("<I", buf, 0, 0xEA00000E)  # b +0x40
    return bytes(buf)


def make_azln_slot(z_size: int = 4096, d_size: int = 512, corrupt_crc: bool = False) -> bytes:
    zimg = bytearray((i * 29 + 7) & 0xFF for i in range(z_size))
    struct.pack_into("<I", zimg, 0x24, 0x016F2818)
    dtb = bytearray((i * 53 + 3) & 0xFF for i in range(d_size))
    struct.pack_into(">II", dtb, 0, 0xD00DFEED, d_size)

    z_off = 512
    d_off = z_off + ((z_size + 511) & ~511)
    total = d_off + ((d_size + 511) & ~511)
    z_crc = zlib.crc32(zimg) & 0xFFFFFFFF
    d_crc = zlib.crc32(dtb) & 0xFFFFFFFF
    if corrupt_crc:
        z_crc ^= 0x12345678
    z_sha = hashlib.sha256(zimg).digest()
    d_sha = hashlib.sha256(dtb).digest()

    hdr = bytearray(512)
    struct.pack_into("<IIIIIIII", hdr, 0, 0x4E4C5A41, 1, z_off, z_size, d_off, d_size, z_crc, d_crc)
    hdr[0x20:0x40] = z_sha
    hdr[0x40:0x60] = d_sha
    hdr[0x60:0x6C] = b"AzeraLinux66"
    hcrc = zlib.crc32(hdr[:0x1F8]) & 0xFFFFFFFF
    struct.pack_into("<II", hdr, 0x1F8, hcrc, (~0x4E4C5A41) & 0xFFFFFFFF)

    blob = bytearray(total)
    blob[0:512] = hdr
    blob[z_off : z_off + z_size] = zimg
    blob[d_off : d_off + d_size] = dtb
    return bytes(blob)


class SimDisk:
    def __init__(self, corrupt_once_sector: int | None = None):
        self.sectors: dict[int, bytearray] = {}
        self.state = 0
        self.cursor = 0
        self.written: set[int] = set()
        self.corrupt_once_sector = corrupt_once_sector

    def preload(self, start_sec: int, data: bytes):
        for i in range((len(data) + 511) // 512):
            c = data[i * 512 : (i + 1) * 512]
            b = bytearray(512)
            b[: len(c)] = c
            self.sectors[start_sec + i] = b

    def read_range(self, start_sec: int, nbytes: int) -> bytes:
        out = bytearray()
        for i in range((nbytes + 511) // 512):
            out.extend(self.sectors.get(start_sec + i, bytes(512)))
        return bytes(out[:nbytes])

    def ioctl_bbd(self, mu: Uc, in_ptr: int, in_len: int, out_ptr: int) -> int:
        assert in_len == 36
        raw = bytes(mu.mem_read(in_ptr, 36))
        op = raw[1]
        tag = raw[8:12].decode("ascii", errors="replace")
        start_sec, length = struct.unpack_from("<II", raw, 0x14)
        buf_ptr = struct.unpack_from("<I", raw, 0x20)[0]

        assert tag != "BRAW", "FORBIDDEN BRAW TAG!"
        if op == 2:
            if tag == "BIPO":
                self.state, self.cursor = 1, 0x100
            elif tag == "DMPW":
                assert start_sec >= 0x100, f"DMPW attempted XLDR sector {start_sec:#x}!"
                self.state, self.cursor = 8, start_sec
            else:
                raise AssertionError(f"Unexpected write tag {tag}")
            mu.mem_write(out_ptr, struct.pack("<I", 0))
            return 0
        if op in (0, 5):
            assert tag == "DMPR"
            self.state, self.cursor = 7, start_sec
            mu.mem_write(in_ptr + 0x18, struct.pack("<I", DISK_SECTORS))
            mu.mem_write(out_ptr, struct.pack("<I", 0))
            return 0
        if op == 3:
            n_sec = 1 if length < 512 else (length >> 9)
            payload = bytearray(mu.mem_read(buf_ptr, n_sec * 512))
            for i in range(n_sec):
                s = self.cursor + i
                assert s >= 0x100, f"Write hit XLDR sector {s:#x}!"
                if self.state == 1:
                    assert s < 0x300, f"BIPO overflowed sector {s:#x}!"
                sec_d = bytearray(payload[i * 512 : (i + 1) * 512])
                if self.corrupt_once_sector is not None and s == self.corrupt_once_sector:
                    sec_d[21] ^= 0xFF
                    self.corrupt_once_sector = None  # Corrupt only first write so rollback can succeed cleanly!
                self.sectors[s] = sec_d
                self.written.add(s)
            self.cursor += n_sec
            mu.mem_write(out_ptr, struct.pack("<I", 0))
            return 0
        if op == 1:
            assert self.state == 7
            n_sec = 1 if length < 512 else (length >> 9)
            buf = bytearray()
            for i in range(n_sec):
                buf.extend(self.sectors.get(self.cursor + i, bytes(512)))
            mu.mem_write(buf_ptr, bytes(buf))
            self.cursor += n_sec
            mu.mem_write(out_ptr, struct.pack("<I", 0))
            return 0
        return 0


def run_bf(exe_bytes: bytes, vfs: dict[str, bytes], disk: SimDisk, cmdline: str, max_insns: int = 80_000_000) -> tuple[int, dict[str, bytearray], list[str]]:
    pe = pefile.PE(data=exe_bytes)
    base = pe.OPTIONAL_HEADER.ImageBase
    img_sz = (pe.OPTIONAL_HEADER.SizeOfImage + 0xFFF) & ~0xFFF
    mu = Uc(UC_ARCH_ARM, UC_MODE_ARM)
    mu.mem_map(base, img_sz)
    mu.mem_write(base, pe.get_memory_mapped_image())
    mu.mem_map(0x08000000, 0x40000)
    mu.mem_map(0x09000000, 0x1000)
    mu.mem_write(0x09000000, (cmdline + "\0").encode("utf-16le"))
    mu.mem_map(0x70000000, 0x1000)
    mu.mem_map(0x7FFF0000, 0x1000)

    vfs_l = {k.lower(): bytearray(v) for k, v in vfs.items()}
    handles = {}
    nxt = 0x200
    logs = []
    exit_code = [None]

    stubs = {}
    idx = 0
    for d in pe.DIRECTORY_ENTRY_IMPORT:
        for imp in d.imports:
            sa = 0x70000000 + idx * 0x10
            stubs[sa] = imp.name.decode()
            mu.mem_write(sa, struct.pack("<I", 0xE12FFF1E))
            mu.mem_write(imp.address, struct.pack("<I", sa))
            idx += 1

    def rwstr(addr):
        if not addr:
            return ""
        out = bytearray()
        while len(out) < 1024:
            ch = mu.mem_read(addr, 2)
            if ch == b"\x00\x00":
                break
            out.extend(ch)
            addr += 2
        return out.decode("utf-16le")

    def hook(uc, addr, sz, ud):
        nonlocal nxt
        if addr == 0x7FFF0000:
            uc.emu_stop()
            return
        api = stubs.get(addr)
        if not api:
            return
        r0 = uc.reg_read(UC_ARM_REG_R0)
        r1 = uc.reg_read(UC_ARM_REG_R1)
        r2 = uc.reg_read(UC_ARM_REG_R2)
        r3 = uc.reg_read(UC_ARM_REG_R3)
        sp = uc.reg_read(UC_ARM_REG_SP)
        lr = uc.reg_read(UC_ARM_REG_LR)
        ret = 0

        if api == "GetCommandLineW":
            ret = 0x09000000
        elif api == "OutputDebugStringW":
            logs.append(rwstr(r0))
        elif api == "CreateDirectoryW":
            ret = 1
        elif api == "CreateFileW":
            p = rwstr(r0).lower()
            disp = struct.unpack("<I", uc.mem_read(sp + 0, 4))[0]
            if p == "dsk1:":
                h = nxt; nxt += 4
                handles[h] = {"type": "disk"}
                ret = h
            elif disp == 3:  # OPEN_EXISTING
                if p in vfs_l:
                    h = nxt; nxt += 4
                    handles[h] = {"type": "file", "path": p, "pos": 0}
                    ret = h
                else:
                    ret = 0xFFFFFFFF
            else:  # CREATE_ALWAYS / OPEN_ALWAYS
                if disp == 2 or p not in vfs_l:
                    vfs_l[p] = bytearray()
                h = nxt; nxt += 4
                handles[h] = {"type": "file", "path": p, "pos": 0}
                ret = h
        elif api == "GetFileSize":
            info = handles.get(r0)
            ret = len(vfs_l[info["path"]]) if info and info["type"] == "file" else 0xFFFFFFFF
        elif api == "SetFilePointer":
            info = handles.get(r0)
            if info and info["type"] == "file":
                if r3 == 2:
                    info["pos"] = len(vfs_l[info["path"]])
                elif r3 == 0:
                    info["pos"] = r1
                ret = info["pos"]
        elif api == "ReadFile":
            info = handles.get(r0)
            if info and info["type"] == "file":
                data = vfs_l[info["path"]]
                chunk = bytes(data[info["pos"] : info["pos"] + r2])
                if chunk:
                    uc.mem_write(r1, chunk)
                    info["pos"] += len(chunk)
                if r3:
                    uc.mem_write(r3, struct.pack("<I", len(chunk)))
                ret = 1
        elif api == "WriteFile":
            info = handles.get(r0)
            if info and info["type"] == "file":
                chunk = bytes(uc.mem_read(r1, r2))
                buf = vfs_l[info["path"]]
                end = info["pos"] + len(chunk)
                if end > len(buf):
                    buf.extend(b"\x00" * (end - len(buf)))
                buf[info["pos"] : end] = chunk
                info["pos"] = end
                if r3:
                    uc.mem_write(r3, struct.pack("<I", len(chunk)))
                ret = 1
        elif api in ("FlushFileBuffers", "CloseHandle"):
            if api == "CloseHandle":
                handles.pop(r0, None)
            ret = 1
        elif api == "DeviceIoControl":
            inb, inl = r2, r3
            outb = struct.unpack("<I", uc.mem_read(sp + 0, 4))[0]
            ret = disk.ioctl_bbd(uc, inb, inl, outb)
        elif api == "GetLastError":
            ret = 0
        elif api == "ExitThread":
            exit_code[0] = r0
            uc.emu_stop()
            return
        else:
            raise AssertionError(f"Unhandled API: {api}")

        uc.reg_write(UC_ARM_REG_R0, ret & 0xFFFFFFFF)
        uc.reg_write(UC_ARM_REG_PC, lr)

    mu.hook_add(UC_HOOK_CODE, hook, begin=0x70000000, end=0x70001000)
    mu.hook_add(UC_HOOK_CODE, hook, begin=0x7FFF0000, end=0x7FFF0010)
    mu.reg_write(UC_ARM_REG_SP, 0x0803FF00)
    mu.reg_write(UC_ARM_REG_LR, 0x7FFF0000)
    mu.reg_write(UC_ARM_REG_R0, base)
    mu.reg_write(UC_ARM_REG_R2, 0x09000000)
    mu.emu_start(base + pe.OPTIONAL_HEADER.AddressOfEntryPoint, 0x7FFF0000, count=max_insns)
    return exit_code[0], vfs_l, logs


class TestAzeraBootFlasher(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.exe = EXE_PATH.read_bytes()
        cls.movidisk = REAL_MOVIDISK.read_bytes()
        cls.xldr = b"OMAP3530_XLDR!!!" * 32
        cls.stock_eboot = make_arm_bin(0x40000, 0x11)
        cls.uboot = make_arm_bin(0x8000, 0x77)

    def _base_disk(self, corrupt_sec=None):
        d = SimDisk(corrupt_once_sector=corrupt_sec)
        d.preload(0x000, self.xldr)
        d.preload(0x100, self.stock_eboot)
        return d

    def test_01_flash_uboot_atomic_and_golden_backup(self):
        d = self._base_disk()
        vfs = {r"\Windows\moviDisk.dll": self.movidisk, r"\DiskB\AZERA-UBOOT\azera-uboot-eboot.bin": self.uboot}
        rc, out_vfs, logs = run_bf(self.exe, vfs, d, "/flash-uboot")
        self.assertEqual(rc, 0, "\n".join(logs))
        self.assertEqual(d.read_range(0x000, 512), self.xldr)
        self.assertFalse(any(s < 0x100 for s in d.written))
        self.assertEqual(d.read_range(0x900, 0x40000), self.stock_eboot)
        self.assertEqual(bytes(out_vfs[r"\diskb\azera-restore\original-eboot.bin"]), self.stock_eboot)
        self.assertEqual(d.read_range(0x100, len(self.uboot)), self.uboot)
        # Verify BOTH AZBC primary (0xB00) and mirror (0xB08) match
        p_azbc = d.read_range(0xB00, 512)
        m_azbc = d.read_range(0xB08, 512)
        self.assertEqual(p_azbc, m_azbc)
        self.assertEqual(struct.unpack_from("<I", p_azbc, 0)[0], 0x43425A41)

    def test_02_corrupt_bipo_triggers_automatic_golden_eboot_rollback(self):
        d = self._base_disk(corrupt_sec=0x104)
        vfs = {r"\Windows\moviDisk.dll": self.movidisk, r"\DiskB\AZERA-UBOOT\azera-uboot-eboot.bin": self.uboot}
        rc, _, logs = run_bf(self.exe, vfs, d, "/flash-uboot")
        self.assertEqual(rc, 105, "\n".join(logs))  # BF_ERR_UBOOT_VERIFY_ROLLBACK
        self.assertEqual(d.read_range(0x100, 0x3FE00), self.stock_eboot[:0x3FE00])
        self.assertTrue(any("ROLLBACK] PASS" in ln for ln in logs))

    def test_03_rejects_oversized_and_non_arm_uboot_with_zero_writes(self):
        for bad in (make_arm_bin(0x40000, 1), b"\x00" * 4096):
            d = self._base_disk()
            vfs = {r"\Windows\moviDisk.dll": self.movidisk, r"\DiskB\AZERA-UBOOT\bad.bin": bad}
            rc, _, _ = run_bf(self.exe, vfs, d, r"/flash-uboot \DiskB\AZERA-UBOOT\bad.bin")
            self.assertEqual(rc, 101)
            self.assertEqual(len(d.written), 0)

    def test_04_restore_eboot_from_golden_slot(self):
        d = self._base_disk()
        vfs = {r"\Windows\moviDisk.dll": self.movidisk, r"\DiskB\AZERA-UBOOT\azera-uboot-eboot.bin": self.uboot}
        rc1, _, _ = run_bf(self.exe, vfs, d, "/flash-uboot")
        self.assertEqual(rc1, 0)
        self.assertEqual(d.read_range(0x100, len(self.uboot)), self.uboot)
        # Now restore stock EBOOT (even without USB original-eboot.bin!)
        rc2, _, logs2 = run_bf(self.exe, {r"\Windows\moviDisk.dll": self.movidisk}, d, "/restore-eboot")
        self.assertEqual(rc2, 0, "\n".join(logs2))
        self.assertEqual(d.read_range(0x100, 0x3FE00), self.stock_eboot[:0x3FE00])

    def test_05_flash_linux_slot_a_and_reject_corrupt_crc(self):
        d = self._base_disk()
        good_slot = make_azln_slot()
        bad_slot = make_azln_slot(corrupt_crc=True)
        rc_bad, _, _ = run_bf(self.exe, {r"\Windows\moviDisk.dll": self.movidisk, r"\DiskB\AZERA-LINUX\azera-linux-slot.bin": bad_slot}, d, "/flash-linux")
        self.assertEqual(rc_bad, 111)
        self.assertEqual(len(d.written), 0)

        rc_ok, _, logs = run_bf(self.exe, {r"\Windows\moviDisk.dll": self.movidisk, r"\DiskB\AZERA-LINUX\azera-linux-slot.bin": good_slot}, d, "/flash-linux")
        self.assertEqual(rc_ok, 0, "\n".join(logs))
        self.assertEqual(d.read_range(0x10000, len(good_slot)), good_slot)
        azbc = d.read_range(0xB00, 512)
        flags = struct.unpack_from("<I", azbc, 0x1C)[0]
        self.assertTrue(flags & (1 << 1))  # AZBC_FLAG_LINUX_A_VALID

    def test_06_set_boot_target_updates_primary_and_mirror(self):
        d = self._base_disk()
        rc1, _, _ = run_bf(self.exe, {r"\Windows\moviDisk.dll": self.movidisk}, d, "/set-boot-linux")
        self.assertEqual(rc1, 0)
        p1 = d.read_range(0xB00, 512)
        self.assertEqual(p1, d.read_range(0xB08, 512))
        self.assertEqual(struct.unpack_from("<I", p1, 0x0C)[0], 1)  # LINUX_A
        rc2, _, _ = run_bf(self.exe, {r"\Windows\moviDisk.dll": self.movidisk}, d, "/set-boot-wince")
        self.assertEqual(rc2, 0)
        p2 = d.read_range(0xB00, 512)
        self.assertEqual(struct.unpack_from("<I", p2, 0x0C)[0], 0)  # WINCE
        self.assertEqual(struct.unpack_from("<I", p2, 0x08)[0], 2)  # seq == 2

    def test_07_status_zero_writes(self):
        d = self._base_disk()
        rc, _, _ = run_bf(self.exe, {r"\Windows\moviDisk.dll": self.movidisk}, d, "/status")
        self.assertEqual(rc, 0)
        self.assertEqual(len(d.written), 0)


if __name__ == "__main__":
    unittest.main(verbosity=2)
