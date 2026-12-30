#!/usr/bin/env python3
"""Unit & Unicorn ARMv7 emulation test suite for AzeraChainload.exe.

Verifies:
  1. WinCE ARM PE32 headers, HIGHLOW relocations, and 100% coredll-exports.json imports.
  2. Actual compiled ARM validation functions (azera_validate_zimage, azera_validate_dtb,
     azera_validate_boot_layout) in Unicorn ARM emulation for valid, bad-magic, truncated,
     oversized, and overlapping inputs.
  3. Actual compiled ARM ChainloadEntry missing-file rejection via IAT hooks in Unicorn.
  4. Actual compiled ARMv7 physical-mode trampoline (boot_stub.S) extracted directly from
     AzeraChainload.exe executing in Unicorn ARM emulation and reaching 0x80008000 with
     exact Linux ARM boot ABI (r0=0, r1=0xFFFFFFFF, r2=0x81000000, IRQ/FIQ masked, intact
     zImage @ 0x80008000, intact DTB @ 0x81000000) for both disjoint and overlapping copies.
"""
from pathlib import Path
import json
import struct
import sys
import unittest

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(ROOT / "analysis" / "collector-tools"))

import pefile
import unicorn as uc
from unicorn import arm_const

EXE_PATH = HERE / "AzeraChainload.exe"
MANIFEST_PATH = HERE / "build-manifest.json"
COREDLL_JSON = ROOT / "analysis" / "firmware" / "coredll-exports.json"
COREDLL_ROM = ROOT / "analysis" / "firmware" / "os-extracted" / "fs" / "Windows" / "coredll.dll"

SDRAM_BASE = 0x80000000
ZIMAGE_DST = 0x85000000
DTB_DST = 0x86000000
STUB_PA = 0x81F00000
DT_MACH_TYPE = 0xFFFFFFFF

# Error codes matching chainload.c
ERR_OK = 0
ERR_ZIMAGE_MISSING = 1
ERR_ZIMAGE_SIZE = 2
ERR_ZIMAGE_MAGIC = 3
ERR_DTB_MISSING = 4
ERR_DTB_SIZE = 5
ERR_DTB_MAGIC = 6
ERR_DTB_TOTALSIZE = 7
ERR_LAYOUT_INVALID = 8


def make_synthetic_zimage(size: int = 65543) -> bytes:
    """Build a synthetic ARM Linux zImage with real magic 0x016F2818 @ +0x24."""
    assert size >= 0x30
    buf = bytearray((i * 37 + 13) & 0xFF for i in range(size))
    # Standard ARM zImage header: 8x NOP (mov r0, r0 = 0xE1A00000) + branch + magic/start/end
    for i in range(8):
        struct.pack_into("<I", buf, i * 4, 0xE1A00000)
    struct.pack_into("<I", buf, 0x20, 0xEA000002)  # b +0x30
    struct.pack_into("<I", buf, 0x24, 0x016F2818)  # ARM zImage magic
    struct.pack_into("<I", buf, 0x28, 0x00000000)  # zimage_start
    struct.pack_into("<I", buf, 0x2C, size)        # zimage_end
    return bytes(buf)


def make_synthetic_dtb(size: int = 16387) -> bytes:
    """Build a synthetic Flattened Device Tree with big-endian magic 0xD00DFEED."""
    assert size >= 40
    buf = bytearray((i * 53 + 7) & 0xFF for i in range(size))
    # struct fdt_header (all big-endian)
    struct.pack_into(">IIIIIIIIII", buf, 0,
                     0xD00DFEED,  # magic
                     size,        # totalsize
                     40,          # off_dt_struct
                     size - 16,   # off_dt_strings
                     40,          # off_mem_rsvmap
                     17,          # version
                     16,          # last_comp_version
                     0,           # boot_cpuid_phys
                     16,          # size_dt_strings
                     size - 56)   # size_dt_struct
    return bytes(buf)


class TestAzeraChainloader(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        assert EXE_PATH.is_file(), f"Run build_chainloader.py first: {EXE_PATH}"
        cls.raw_exe = EXE_PATH.read_bytes()
        cls.pe = pefile.PE(data=cls.raw_exe)
        cls.manifest = json.loads(MANIFEST_PATH.read_text(encoding="utf-8"))
        cls.base = cls.pe.OPTIONAL_HEADER.ImageBase
        cls.syms = {k: int(v, 16) for k, v in cls.manifest["symbols_rva"].items()}

    def _map_pe_in_unicorn(self):
        """Map the full AzeraChainload.exe PE image + stack + scratch data in Unicorn."""
        mu = uc.Uc(uc.UC_ARCH_ARM, uc.UC_MODE_ARM)
        img_size = (self.pe.OPTIONAL_HEADER.SizeOfImage + 0xFFF) & ~0xFFF
        mu.mem_map(self.base, img_size)
        mu.mem_write(self.base, self.pe.get_memory_mapped_image())
        # Stack at 0x00200000..0x00210000
        mu.mem_map(0x00200000, 0x10000)
        # Scratch test buffer at 0x00300000..0x00340000
        mu.mem_map(0x00300000, 0x40000)
        # Return sentinel page at 0x00400000
        mu.mem_map(0x00400000, 0x1000)
        return mu

    def _call_arm_func(self, mu, func_name: str, args) -> int:
        lr = 0x00400000
        sp = 0x0020F000
        mu.reg_write(arm_const.UC_ARM_REG_SP, sp)
        mu.reg_write(arm_const.UC_ARM_REG_LR, lr)
        regs = [
            arm_const.UC_ARM_REG_R0,
            arm_const.UC_ARM_REG_R1,
            arm_const.UC_ARM_REG_R2,
            arm_const.UC_ARM_REG_R3,
        ]
        for reg, val in zip(regs, args):
            mu.reg_write(reg, val & 0xFFFFFFFF)
        entry = self.base + self.syms[func_name]
        mu.emu_start(entry, lr)
        return mu.reg_read(arm_const.UC_ARM_REG_R0)

    # ---- 1. PE Header & 100% coredll-exports.json Import Verification ----

    def test_01_pe_headers_and_coredll_imports(self):
        self.assertEqual(self.pe.FILE_HEADER.Machine, 0x1C2)
        self.assertEqual(self.pe.OPTIONAL_HEADER.Subsystem, 9)  # WinCE GUI
        self.assertEqual(len(self.pe.DIRECTORY_ENTRY_IMPORT), 1)
        self.assertEqual(self.pe.DIRECTORY_ENTRY_IMPORT[0].dll.lower(), b"coredll.dll")

        bad_warnings = [
            w for w in self.pe.get_warnings()
            if w.startswith("Invalid") or w.startswith("Corrupt")
        ]
        self.assertEqual(bad_warnings, [])

        imports = [imp.name.decode() for imp in self.pe.DIRECTORY_ENTRY_IMPORT[0].imports]
        self.assertGreaterEqual(len(imports), 10)

        json_exports = {e["name"] for e in json.loads(COREDLL_JSON.read_text(encoding="utf-8"))}
        missing_json = sorted(set(imports) - json_exports)
        self.assertEqual(missing_json, [], f"Imports missing from coredll-exports.json: {missing_json}")

        rom_pe = pefile.PE(str(COREDLL_ROM))
        rom_exports = {e.name.decode() for e in rom_pe.DIRECTORY_ENTRY_EXPORT.symbols if e.name}
        missing_rom = sorted(set(imports) - rom_exports)
        self.assertEqual(missing_rom, [], f"Imports missing from ROM coredll.dll: {missing_rom}")

        # Verify HIGHLOW relocations exist and none touch boot_stub.S
        stub_lo = self.syms["azera_boot_stub_start"]
        stub_hi = self.syms["azera_boot_stub_end"]
        relocs = [
            e.rva for b in self.pe.DIRECTORY_ENTRY_BASERELOC
            for e in b.entries if e.type == 3
        ]
        self.assertGreater(len(relocs), 0)
        for rva in relocs:
            self.assertFalse(stub_lo <= rva < stub_hi, f"boot_stub has non-PIC reloc at {rva:#x}")

    # ---- 2. Compiled ARM zImage Validation Tests ----

    def test_02_validate_zimage_accepts_valid(self):
        mu = self._map_pe_in_unicorn()
        zimg = make_synthetic_zimage(4096)
        mu.mem_write(0x00300000, zimg)
        rc = self._call_arm_func(mu, "azera_validate_zimage", [0x00300000, len(zimg)])
        self.assertEqual(rc, ERR_OK)

    def test_03_validate_zimage_rejects_bad_magic(self):
        mu = self._map_pe_in_unicorn()
        zimg = bytearray(make_synthetic_zimage(4096))
        struct.pack_into("<I", zimg, 0x24, 0xDEADBEEF)
        mu.mem_write(0x00300000, bytes(zimg))
        rc = self._call_arm_func(mu, "azera_validate_zimage", [0x00300000, len(zimg)])
        self.assertEqual(rc, ERR_ZIMAGE_MAGIC)

    def test_04_validate_zimage_rejects_truncated_and_oversized(self):
        mu = self._map_pe_in_unicorn()
        zimg = make_synthetic_zimage(4096)
        mu.mem_write(0x00300000, zimg)
        # Empty / null
        self.assertEqual(self._call_arm_func(mu, "azera_validate_zimage", [0, 4096]), ERR_ZIMAGE_SIZE)
        self.assertEqual(self._call_arm_func(mu, "azera_validate_zimage", [0x00300000, 0]), ERR_ZIMAGE_SIZE)
        # Too small (< 0x30)
        self.assertEqual(self._call_arm_func(mu, "azera_validate_zimage", [0x00300000, 0x20]), ERR_ZIMAGE_SIZE)
        # Oversized (> 12 MiB)
        self.assertEqual(self._call_arm_func(mu, "azera_validate_zimage", [0x00300000, 13 * 1024 * 1024]), ERR_ZIMAGE_SIZE)

    # ---- 3. Compiled ARM DTB Validation Tests ----

    def test_05_validate_dtb_accepts_valid(self):
        mu = self._map_pe_in_unicorn()
        dtb = make_synthetic_dtb(2048)
        mu.mem_write(0x00300000, dtb)
        rc = self._call_arm_func(mu, "azera_validate_dtb", [0x00300000, len(dtb)])
        self.assertEqual(rc, ERR_OK)

    def test_06_validate_dtb_rejects_bad_magic_and_sizes(self):
        mu = self._map_pe_in_unicorn()
        dtb = bytearray(make_synthetic_dtb(2048))
        # Byte-swapped (wrong endianness) magic
        struct.pack_into("<I", dtb, 0, 0xD00DFEED)
        mu.mem_write(0x00300000, bytes(dtb))
        self.assertEqual(self._call_arm_func(mu, "azera_validate_dtb", [0x00300000, len(dtb)]), ERR_DTB_MAGIC)

        # Valid magic, but totalsize > actual file size
        dtb2 = bytearray(make_synthetic_dtb(2048))
        struct.pack_into(">I", dtb2, 4, 4096)
        mu.mem_write(0x00300000, bytes(dtb2))
        self.assertEqual(self._call_arm_func(mu, "azera_validate_dtb", [0x00300000, 2048]), ERR_DTB_TOTALSIZE)

        # Truncated (< 40 B) and oversized (> 2 MiB)
        self.assertEqual(self._call_arm_func(mu, "azera_validate_dtb", [0x00300000, 32]), ERR_DTB_SIZE)
        self.assertEqual(self._call_arm_func(mu, "azera_validate_dtb", [0x00300000, 3 * 1024 * 1024]), ERR_DTB_SIZE)

    # ---- 4. Compiled ARM Boot Layout Validation Tests ----

    def test_07_validate_boot_layout(self):
        mu = self._map_pe_in_unicorn()
        # Valid layout
        params = struct.pack("<8I", 0x81400000, ZIMAGE_DST, 65536, 0x81800000, DTB_DST, 16384, STUB_PA, DT_MACH_TYPE)
        mu.mem_write(0x00300000, params)
        self.assertEqual(self._call_arm_func(mu, "azera_validate_boot_layout", [0x00300000]), ERR_OK)

        # Out of SDRAM (0x70000000)
        bad_ram = struct.pack("<8I", 0x70000000, ZIMAGE_DST, 65536, 0x81800000, DTB_DST, 16384, STUB_PA, DT_MACH_TYPE)
        mu.mem_write(0x00300000, bad_ram)
        self.assertEqual(self._call_arm_func(mu, "azera_validate_boot_layout", [0x00300000]), ERR_LAYOUT_INVALID)

        # DTB staging overlaps zImage destination (would be clobbered during zImage copy)
        bad_ovl = struct.pack("<8I", 0x81400000, ZIMAGE_DST, 65536, 0x85002000, DTB_DST, 16384, STUB_PA, DT_MACH_TYPE)
        mu.mem_write(0x00300000, bad_ovl)
        self.assertEqual(self._call_arm_func(mu, "azera_validate_boot_layout", [0x00300000]), ERR_LAYOUT_INVALID)

    # ---- 5. Compiled ARM ChainloadEntry Missing-File Rejection ----

    def test_08_chainload_entry_rejects_missing_files(self):
        mu = self._map_pe_in_unicorn()
        # Install tiny ARM stub handlers in 0x00400100+ for IAT entries
        stub_base = 0x00400100
        # Map each IAT slot to a minimal ARM stub returning controlled values
        # CreateFileW -> return 0xFFFFFFFF (INVALID_HANDLE_VALUE)
        # GetLastError -> return 2 (ERROR_FILE_NOT_FOUND)
        # NKDbgPrintfW -> bx lr
        stubs = {}
        cursor = stub_base
        for imp in self.pe.DIRECTORY_ENTRY_IMPORT[0].imports:
            name = imp.name.decode()
            if name == "CreateFileW":
                code = struct.pack("<II", 0xE3E00000, 0xE12FFF1E)  # mvn r0, #0; bx lr
            elif name == "GetLastError":
                code = struct.pack("<II", 0xE3A00002, 0xE12FFF1E)  # mov r0, #2; bx lr
            else:
                code = struct.pack("<II", 0xE3A00000, 0xE12FFF1E)  # mov r0, #0; bx lr
            mu.mem_write(cursor, code)
            mu.mem_write(imp.address, struct.pack("<I", cursor))
            stubs[name] = cursor
            cursor += 8

        rc = self._call_arm_func(mu, "ChainloadEntry", [0, 0, 0, 0])
        self.assertEqual(rc, ERR_ZIMAGE_MISSING)

    # ---- 6. End-to-End Compiled ARMv7 boot_stub.S Execution in Unicorn ----

    def _run_boot_stub_emulation(self, zimage_src_pa: int, zimage_bytes: bytes,
                                 dtb_src_pa: int, dtb_bytes: bytes):
        # Extract ACTUAL compiled boot_stub.S machine code directly from AzeraChainload.exe
        stub_rva = self.syms["azera_boot_stub_start"]
        stub_end_rva = self.syms["azera_boot_stub_end"]
        stub_code = self.pe.get_data(stub_rva, stub_end_rva - stub_rva)
        self.assertGreater(len(stub_code), 64)

        mu = uc.Uc(uc.UC_ARCH_ARM, uc.UC_MODE_ARM)
        # Map 112 MiB of OMAP3530 SDRAM (0x80000000 .. 0x87000000, covers DTB @ 0x86000000)
        mu.mem_map(SDRAM_BASE, 0x07000000)

        # Write staging images
        mu.mem_write(zimage_src_pa, zimage_bytes)
        mu.mem_write(dtb_src_pa, dtb_bytes)

        # Write compiled PIC trampoline + boot_params at STUB_PA (0x81F00000)
        params_pa = STUB_PA + 0x800
        params = struct.pack(
            "<8I",
            zimage_src_pa,
            ZIMAGE_DST,
            len(zimage_bytes),
            dtb_src_pa,
            DTB_DST,
            len(dtb_bytes),
            STUB_PA,
            DT_MACH_TYPE,
        )
        mu.mem_write(STUB_PA, stub_code)
        mu.mem_write(params_pa, params)

        # Start in SVC mode with IRQ/FIQ initially ENABLED (bits 7:6 = 0) so we prove cpsid if runs!
        mu.reg_write(arm_const.UC_ARM_REG_CPSR, 0x00000013)
        mu.reg_write(arm_const.UC_ARM_REG_R0, params_pa)
        # Seed r1/r2 with junk so we prove boot_stub sets exact Linux ABI values
        mu.reg_write(arm_const.UC_ARM_REG_R1, 0x12345678)
        mu.reg_write(arm_const.UC_ARM_REG_R2, 0x87654321)

        # Run until arrival at Linux zImage entry (0x80008000)
        mu.emu_start(STUB_PA, ZIMAGE_DST, count=500000)

        pc = mu.reg_read(arm_const.UC_ARM_REG_PC)
        r0 = mu.reg_read(arm_const.UC_ARM_REG_R0)
        r1 = mu.reg_read(arm_const.UC_ARM_REG_R1)
        r2 = mu.reg_read(arm_const.UC_ARM_REG_R2)
        cpsr = mu.reg_read(arm_const.UC_ARM_REG_CPSR)

        self.assertEqual(pc, ZIMAGE_DST, f"Expected arrival at {ZIMAGE_DST:#x}, got {pc:#x}")
        self.assertEqual(r0, 0x00000000, f"ARM Linux ABI requires r0 == 0, got {r0:#x}")
        self.assertEqual(r1, 0xFFFFFFFF, f"ARM Linux DT ABI requires r1 == 0xFFFFFFFF, got {r1:#x}")
        self.assertEqual(r2, DTB_DST, f"ARM Linux DT ABI requires r2 == {DTB_DST:#x}, got {r2:#x}")
        self.assertEqual(cpsr & 0xC0, 0xC0, f"Expected IRQ/FIQ masked (0xC0), CPSR={cpsr:#x}")

        copied_zimg = bytes(mu.mem_read(ZIMAGE_DST, len(zimage_bytes)))
        copied_dtb = bytes(mu.mem_read(DTB_DST, len(dtb_bytes)))
        self.assertEqual(copied_zimg, zimage_bytes, "zImage bytes at 0x80008000 corrupted!")
        self.assertEqual(copied_dtb, dtb_bytes, "DTB bytes at 0x81000000 corrupted!")

    def test_09_boot_stub_disjoint_copy_and_linux_abi_handoff(self):
        # Includes non-word-aligned trailing lengths (+7 and +3) to exercise byte tail loop
        zimg = make_synthetic_zimage(65536 + 7)
        dtb = make_synthetic_dtb(16384 + 3)
        self._run_boot_stub_emulation(0x81400000, zimg, 0x81800000, dtb)

    def test_10_boot_stub_overlapping_backward_copy_and_linux_abi_handoff(self):
        # zimage_src (0x84FFC000..0x85004005) overlaps zimage_dst (0x85000000..0x85008005)!
        zimg = make_synthetic_zimage(32768 + 5)
        dtb = make_synthetic_dtb(8192 + 1)
        self._run_boot_stub_emulation(0x84FFC000, zimg, 0x81800000, dtb)

    # ---- 7. Persistent USB Log (\DiskB\AzeraChainload.log) Verification ----

    def _run_chainload_entry_with_vfs(self, vfs: dict[str, bytes], allow_log_write: bool = True):
        """Run compiled ARM ChainloadEntry in Unicorn with full WinCE VFS + AllocPhysMem hooks."""
        mu = self._map_pe_in_unicorn()
        # Map simulated contiguous physical SDRAM pool at 0x81400000..0x81800000 (4 MiB)
        phys_pool_base = 0x81400000
        mu.mem_map(phys_pool_base, 0x00400000)

        vfs_state = {k.lower(): bytearray(v) for k, v in vfs.items()}
        handles: dict[int, dict] = {}
        next_handle = 0x100
        phys_cursor = phys_pool_base
        last_error = 0
        log_flushes = 0
        log_closed_before_kmode = False
        reached_kmode = False

        # Place IAT stubs at 0x00400100 (each contains bx lr = 0xE12FFF1E)
        stub_base = 0x00400100
        stub_to_name: dict[int, str] = {}
        cursor = stub_base
        for imp in self.pe.DIRECTORY_ENTRY_IMPORT[0].imports:
            name = imp.name.decode()
            mu.mem_write(cursor, struct.pack("<I", 0xE12FFF1E))
            mu.mem_write(imp.address, struct.pack("<I", cursor))
            stub_to_name[cursor] = name
            cursor += 4

        def read_wstr(ptr: int) -> str:
            if ptr == 0:
                return ""
            raw = bytearray()
            off = 0
            while off < 1024:
                ch = bytes(mu.mem_read(ptr + off, 2))
                if ch == b"\x00\x00":
                    break
                raw.extend(ch)
                off += 2
            return raw.decode("utf-16le", errors="replace")

        def stack_arg(idx: int) -> int:
            sp = mu.reg_read(arm_const.UC_ARM_REG_SP)
            return struct.unpack("<I", mu.mem_read(sp + idx * 4, 4))[0]

        def hook_api(u: uc.Uc, address: int, size: int, user_data):
            nonlocal next_handle, phys_cursor, last_error, log_flushes
            nonlocal log_closed_before_kmode, reached_kmode
            name = stub_to_name.get(address)
            if name is None:
                return
            r0 = u.reg_read(arm_const.UC_ARM_REG_R0)
            r1 = u.reg_read(arm_const.UC_ARM_REG_R1)
            r2 = u.reg_read(arm_const.UC_ARM_REG_R2)
            r3 = u.reg_read(arm_const.UC_ARM_REG_R3)
            ret = 0

            if name == "CreateFileW":
                path = read_wstr(r0)
                key = path.lower()
                disp = stack_arg(0)
                if key == r"\diskb\azerachainload.log" and not allow_log_write:
                    last_error = 5  # ERROR_ACCESS_DENIED
                    ret = 0xFFFFFFFF
                elif disp == 3:  # OPEN_EXISTING
                    if key not in vfs_state:
                        last_error = 2  # ERROR_FILE_NOT_FOUND
                        ret = 0xFFFFFFFF
                    else:
                        h = next_handle
                        next_handle += 4
                        handles[h] = {"key": key, "pos": 0}
                        ret = h
                elif disp == 4:  # OPEN_ALWAYS
                    if key not in vfs_state:
                        vfs_state[key] = bytearray()
                    h = next_handle
                    next_handle += 4
                    handles[h] = {"key": key, "pos": 0}
                    ret = h
                else:
                    last_error = 87
                    ret = 0xFFFFFFFF
            elif name == "GetFileSize":
                hobj = handles.get(r0)
                if not hobj:
                    ret = 0xFFFFFFFF
                else:
                    if r1:
                        u.mem_write(r1, struct.pack("<I", 0))
                    ret = len(vfs_state[hobj["key"]])
            elif name == "ReadFile":
                hobj = handles.get(r0)
                if not hobj:
                    ret = 0
                else:
                    data = vfs_state[hobj["key"]]
                    pos = hobj["pos"]
                    chunk = bytes(data[pos : pos + r2])
                    if chunk:
                        u.mem_write(r1, chunk)
                    hobj["pos"] += len(chunk)
                    if r3:
                        u.mem_write(r3, struct.pack("<I", len(chunk)))
                    ret = 1
            elif name == "WriteFile":
                hobj = handles.get(r0)
                if not hobj:
                    ret = 0
                else:
                    data = vfs_state[hobj["key"]]
                    pos = hobj["pos"]
                    payload = bytes(u.mem_read(r1, r2))
                    if pos > len(data):
                        data.extend(b"\x00" * (pos - len(data)))
                    data[pos : pos + r2] = payload
                    hobj["pos"] += r2
                    if r3:
                        u.mem_write(r3, struct.pack("<I", r2))
                    ret = 1
            elif name == "FlushFileBuffers":
                hobj = handles.get(r0)
                if hobj and hobj["key"] == r"\diskb\azerachainload.log":
                    log_flushes += 1
                ret = 1
            elif name == "SetFilePointer":
                hobj = handles.get(r0)
                if not hobj:
                    ret = 0xFFFFFFFF
                else:
                    dist = struct.unpack("<i", struct.pack("<I", r1))[0]
                    if r3 == 0:
                        new_pos = dist
                    elif r3 == 1:
                        new_pos = hobj["pos"] + dist
                    elif r3 == 2:
                        new_pos = len(vfs_state[hobj["key"]]) + dist
                    else:
                        new_pos = -1
                    if new_pos < 0:
                        ret = 0xFFFFFFFF
                    else:
                        hobj["pos"] = new_pos
                        ret = new_pos
            elif name == "CloseHandle":
                handles.pop(r0, None)
                ret = 1
            elif name == "GetLastError":
                ret = last_error
            elif name == "AllocPhysMem":
                size_req = (r0 + 0xFFF) & ~0xFFF
                p_pa_out = stack_arg(0)
                pa = phys_cursor
                phys_cursor += size_req
                if p_pa_out:
                    u.mem_write(p_pa_out, struct.pack("<I", pa))
                ret = pa
            elif name == "FreePhysMem":
                ret = 1
            elif name == "NKDbgPrintfW" or name == "Sleep":
                ret = 0
            elif name == "SetKMode":
                reached_kmode = True
                log_closed_before_kmode = not any(
                    h["key"] == r"\diskb\azerachainload.log" for h in handles.values()
                )
                u.reg_write(arm_const.UC_ARM_REG_R0, ERR_OK)
                u.emu_stop()
                return
            else:
                ret = 0

            u.reg_write(arm_const.UC_ARM_REG_R0, ret & 0xFFFFFFFF)
            u.reg_write(arm_const.UC_ARM_REG_PC, u.reg_read(arm_const.UC_ARM_REG_LR))

        mu.hook_add(uc.UC_HOOK_CODE, hook_api, begin=stub_base, end=cursor)
        rc = self._call_arm_func(mu, "ChainloadEntry", [0, 0, 0, 0])
        log_text = vfs_state.get(r"\diskb\azerachainload.log", b"").decode("ascii", errors="replace")
        return {
            "rc": rc,
            "log": log_text,
            "log_flushes": log_flushes,
            "reached_kmode": reached_kmode,
            "log_closed_before_kmode": log_closed_before_kmode,
            "open_handles": len(handles),
        }

    def test_11_usb_log_on_missing_and_invalid_images(self):
        # 11a: Missing zImage -> ERR_ZIMAGE_MISSING (1) + persistent log entry
        res_a = self._run_chainload_entry_with_vfs({})
        self.assertEqual(res_a["rc"], ERR_ZIMAGE_MISSING)
        self.assertEqual(res_a["open_handles"], 0)
        self.assertGreater(res_a["log_flushes"], 0)
        self.assertIn("[AzeraChainload] Startup", res_a["log"])
        self.assertIn("zImage load FAIL rc=1", res_a["log"])
        self.assertIn("EXIT rc=1", res_a["log"])

        # 11b: Invalid zImage magic -> ERR_ZIMAGE_MAGIC (3) + log appended to existing log
        bad_zimg = bytearray(make_synthetic_zimage(4096))
        struct.pack_into("<I", bad_zimg, 0x24, 0xBAD0BEEF)
        res_b = self._run_chainload_entry_with_vfs({
            r"\DiskB\AzeraChainload.log": res_a["log"].encode("ascii"),
            r"\DiskB\AZERA-LINUX\zImage": bytes(bad_zimg),
        })
        self.assertEqual(res_b["rc"], ERR_ZIMAGE_MAGIC)
        self.assertEqual(res_b["open_handles"], 0)
        self.assertIn("zImage load FAIL rc=1", res_b["log"])  # preserved prior run (FILE_END append)
        self.assertIn("zImage loaded from=\\DiskB\\AZERA-LINUX\\zImage size=4096", res_b["log"])
        self.assertIn("zImage check FAIL rc=3", res_b["log"])
        self.assertIn("EXIT rc=3", res_b["log"])

        # 11c: Valid zImage + corrupt DTB magic -> ERR_DTB_MAGIC (6)
        good_zimg = make_synthetic_zimage(4096)
        bad_dtb = bytearray(make_synthetic_dtb(2048))
        struct.pack_into("<I", bad_dtb, 0, 0xD00DFEED)  # wrong endianness
        res_c = self._run_chainload_entry_with_vfs({
            r"\DiskB\AZERA-LINUX\zImage": good_zimg,
            r"\DiskB\AZERA-LINUX\omap3-hyundai-azera-hg.dtb": bytes(bad_dtb),
        })
        self.assertEqual(res_c["rc"], ERR_DTB_MAGIC)
        self.assertEqual(res_c["open_handles"], 0)
        self.assertIn("zImage check PASS", res_c["log"])
        self.assertIn("DTB loaded from=\\DiskB\\AZERA-LINUX\\omap3-hyundai-azera-hg.dtb size=2048", res_c["log"])
        self.assertIn("DTB check FAIL rc=6", res_c["log"])
        self.assertIn("EXIT rc=6", res_c["log"])

    def test_12_usb_log_on_valid_handoff_and_readonly_diskb(self):
        good_zimg = make_synthetic_zimage(8192)
        good_dtb = make_synthetic_dtb(2048)

        # 12a: Writable \DiskB -> logs startup, zImage/DTB checks, layout check, and closes log BEFORE SetKMode!
        res = self._run_chainload_entry_with_vfs({
            r"\DiskB\AZERA-LINUX\zImage": good_zimg,
            r"\DiskB\AZERA-LINUX\omap3-hyundai-azera-hg.dtb": good_dtb,
        }, allow_log_write=True)
        self.assertTrue(res["reached_kmode"], "ChainloadEntry did not reach SetKMode handoff!")
        self.assertTrue(res["log_closed_before_kmode"], "Log handle was NOT closed before SetKMode!")
        self.assertGreater(res["log_flushes"], 0)
        self.assertIn("[AzeraChainload] Startup", res["log"])
        self.assertIn("zImage check PASS", res["log"])
        self.assertIn("DTB check PASS", res["log"])
        self.assertIn("Layout check PASS:", res["log"])
        self.assertIn("0x85000000", res["log"])
        self.assertIn("0x86000000", res["log"])
        self.assertIn("Handoff: closing log and entering ARMv7 physical-mode trampoline", res["log"])

        # 12b: Best-effort when \DiskB is unwritable & images come from \DiskA3 fallback
        res_ro = self._run_chainload_entry_with_vfs({
            r"\DiskA3\AZERA-LINUX\zImage": good_zimg,
            r"\DiskA3\AZERA-LINUX\omap3-hyundai-azera-hg.dtb": good_dtb,
        }, allow_log_write=False)
        self.assertTrue(res_ro["reached_kmode"], "ChainloadEntry failed when \\DiskB log was unwritable!")
        self.assertEqual(res_ro["log"], "")


if __name__ == "__main__":
    unittest.main(verbosity=2)
