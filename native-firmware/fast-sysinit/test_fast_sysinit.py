#!/usr/bin/env python3
"""Automated verification + Unicorn ARM emulation test suite for AzeraFastSysInit.exe.

Tests the REAL compiled Cortex-A8 ARMv7 WinCE PE32 binary (`AzeraFastSysInit.exe`):
  1. Validates PE32 headers (Machine 0x1c2, Subsystem 9, ImageBase 0x10000, HIGHLOW relocs).
  2. Verifies 100% of imported APIs exist in `analysis/firmware/coredll-exports.json`.
  3. Verifies `Sleep` is NOT imported (zero-sleep guarantee).
  4. Executes the compiled ARM machine code in Unicorn ARM emulation across:
     - Scenario 1: Calib absent (default.hv fallback) -> zero sleeps, zero reg writes, SignalStarted(25).
     - Scenario 2: Stock 86-byte Hyundai binary `\DiskA3\System\calib.cgf` -> restores CalibrationData + CalibCheck=0.
     - Scenario 3: `\DiskA3\System\calib.bak` takes priority over `calib.cgf`.
     - Scenario 4: Plain ASCII `\DiskA3\System\calib.bak` -> converted to UTF-16LE REG_SZ + CalibCheck=0.
     - Scenario 5: Corrupt/truncated calibration file + empty cmdline -> safely ignored, defaults to SignalStarted(25).
     - Scenario 6: Custom launch ID cmdline ("30") -> emits SIGNAL_STARTED id=30 and calls SignalStarted(30).
"""
from pathlib import Path
import json
import struct
import unittest

import pefile
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_ARM, UC_HOOK_CODE
from unicorn.arm_const import (
    UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3,
    UC_ARM_REG_SP, UC_ARM_REG_LR, UC_ARM_REG_PC,
)

ROOT = Path(__file__).resolve().parents[2]
DIR = Path(__file__).resolve().parent
EXE_PATH = DIR / "AzeraFastSysInit.exe"
COREDLL_EXPORTS_JSON = ROOT / "analysis" / "firmware" / "coredll-exports.json"

# Exact real car calibration string from My Device\DiskA3\System\calib.cgf (86 bytes)
REAL_CAR_CALIB_TEXT = "509,568 220,236 219,800 806,815 809,286 "


def make_stock_calib_blob(text: str) -> bytes:
    payload = (text + "\x00").encode("utf-16le")
    return struct.pack("<I", len(payload)) + payload


class MockFastSysInitEnv:
    STUB_BASE = 0x70000000
    STUB_STRIDE = 0x10
    STACK_BASE = 0x00200000
    STACK_SIZE = 0x00020000
    CMDLINE_ADDR = 0x00300000
    EXIT_SENTINEL = 0x7FFF0000

    def __init__(self, cmdline: str = "25", files: dict = None, reg_key_exists: bool = True):
        self.cmdline = cmdline
        # files: dict mapping lower_path -> bytes
        self.files = {k.lower(): bytes(v) for k, v in (files or {}).items()}
        self.reg_key_exists = reg_key_exists

        self.signal_started_ids = []
        self.debug_strings = []
        self.opened_files = []
        self.reg_writes = {}  # (subkey_lower, valname_lower) -> (dwType, bytes)
        self.reg_created_keys = []
        self.exit_thread_code = None

        self._next_handle = 0x100
        self._file_handles = {}  # handle -> (data_bytes, pos)
        self._reg_handles = {}   # handle -> subkey_lower

    def _read_u32(self, uc: Uc, addr: int) -> int:
        return struct.unpack("<I", uc.mem_read(addr, 4))[0]

    def _write_u32(self, uc: Uc, addr: int, val: int) -> None:
        uc.mem_write(addr, struct.pack("<I", val & 0xFFFFFFFF))

    def _read_wstr(self, uc: Uc, addr: int) -> str:
        if addr == 0:
            return ""
        out = bytearray()
        pos = addr
        while len(out) < 1024:
            ch = uc.mem_read(pos, 2)
            if ch == b"\x00\x00":
                break
            out.extend(ch)
            pos += 2
        return out.decode("utf-16le")

    def run(self, exe_bytes: bytes) -> None:
        pe = pefile.PE(data=exe_bytes)
        image_base = pe.OPTIONAL_HEADER.ImageBase
        map_size = (pe.OPTIONAL_HEADER.SizeOfImage + 0xFFF) & ~0xFFF

        uc = Uc(UC_ARCH_ARM, UC_MODE_ARM)
        uc.mem_map(image_base, map_size)
        uc.mem_write(image_base, pe.get_memory_mapped_image())

        uc.mem_map(self.STACK_BASE, self.STACK_SIZE)
        uc.mem_map(self.CMDLINE_ADDR, 0x1000)
        uc.mem_write(self.CMDLINE_ADDR, (self.cmdline + "\0").encode("utf-16le"))

        uc.mem_map(self.STUB_BASE, 0x1000)
        uc.mem_map(self.EXIT_SENTINEL, 0x1000)

        stub_map = {}
        idx = 0
        for entry in pe.DIRECTORY_ENTRY_IMPORT:
            for imp in entry.imports:
                api_name = imp.name.decode("ascii")
                stub_addr = self.STUB_BASE + idx * self.STUB_STRIDE
                stub_map[stub_addr] = api_name
                uc.mem_write(stub_addr, struct.pack("<I", 0xE12FFF1E))
                uc.mem_write(imp.address, struct.pack("<I", stub_addr))
                idx += 1

        def hook_api(uc_inst: Uc, address: int, size: int, user_data):
            if address == self.EXIT_SENTINEL:
                uc_inst.emu_stop()
                return
            api = stub_map.get(address)
            if api is None:
                return
            r0 = uc_inst.reg_read(UC_ARM_REG_R0)
            r1 = uc_inst.reg_read(UC_ARM_REG_R1)
            r2 = uc_inst.reg_read(UC_ARM_REG_R2)
            r3 = uc_inst.reg_read(UC_ARM_REG_R3)
            sp = uc_inst.reg_read(UC_ARM_REG_SP)
            lr = uc_inst.reg_read(UC_ARM_REG_LR)

            ret = 0
            if api == "SignalStarted":
                self.signal_started_ids.append(r0)
            elif api == "GetCommandLineW":
                ret = self.CMDLINE_ADDR
            elif api == "OutputDebugStringW":
                self.debug_strings.append(self._read_wstr(uc_inst, r0))
            elif api == "CreateFileW":
                path = self._read_wstr(uc_inst, r0)
                self.opened_files.append(path)
                data = self.files.get(path.lower())
                if data is None:
                    ret = 0xFFFFFFFF  # INVALID_HANDLE_VALUE
                else:
                    h = self._next_handle
                    self._next_handle += 4
                    self._file_handles[h] = [data, 0]
                    ret = h
            elif api == "GetFileSize":
                entry_f = self._file_handles.get(r0)
                ret = len(entry_f[0]) if entry_f is not None else 0xFFFFFFFF
            elif api == "ReadFile":
                entry_f = self._file_handles.get(r0)
                if entry_f is None:
                    ret = 0
                else:
                    data, pos = entry_f
                    chunk = data[pos : pos + r2]
                    uc_inst.mem_write(r1, chunk)
                    entry_f[1] = pos + len(chunk)
                    if r3:
                        self._write_u32(uc_inst, r3, len(chunk))
                    ret = 1
            elif api == "CloseHandle":
                self._file_handles.pop(r0, None)
                ret = 1
            elif api == "RegOpenKeyExW":
                subkey = self._read_wstr(uc_inst, r1)
                phk = self._read_u32(uc_inst, sp + 0)
                if r0 == 0x80000002 and self.reg_key_exists:
                    h = self._next_handle
                    self._next_handle += 4
                    self._reg_handles[h] = subkey.lower()
                    self._write_u32(uc_inst, phk, h)
                    ret = 0
                else:
                    ret = 2  # ERROR_FILE_NOT_FOUND
            elif api == "RegCreateKeyExW":
                subkey = self._read_wstr(uc_inst, r1)
                phk = self._read_u32(uc_inst, sp + 12)
                pdisp = self._read_u32(uc_inst, sp + 16)
                self.reg_created_keys.append(subkey)
                h = self._next_handle
                self._next_handle += 4
                self._reg_handles[h] = subkey.lower()
                self._write_u32(uc_inst, phk, h)
                if pdisp:
                    self._write_u32(uc_inst, pdisp, 1)
                ret = 0
            elif api == "RegSetValueExW":
                subkey = self._reg_handles.get(r0)
                valname = self._read_wstr(uc_inst, r1)
                dw_type = r3
                lp_data = self._read_u32(uc_inst, sp + 0)
                cb_data = self._read_u32(uc_inst, sp + 4)
                if subkey is None:
                    ret = 6
                else:
                    raw_val = bytes(uc_inst.mem_read(lp_data, cb_data))
                    self.reg_writes[(subkey, valname.lower())] = (dw_type, raw_val)
                    ret = 0
            elif api == "RegCloseKey":
                self._reg_handles.pop(r0, None)
                ret = 0
            elif api == "ExitThread":
                self.exit_thread_code = r0
                uc_inst.emu_stop()
                return
            else:
                raise AssertionError(f"Unhandled WinCE API: {api}")

            uc_inst.reg_write(UC_ARM_REG_R0, ret & 0xFFFFFFFF)
            uc_inst.reg_write(UC_ARM_REG_PC, lr)

        uc.hook_add(UC_HOOK_CODE, hook_api, begin=self.STUB_BASE, end=self.STUB_BASE + 0x1000)
        uc.hook_add(UC_HOOK_CODE, hook_api, begin=self.EXIT_SENTINEL, end=self.EXIT_SENTINEL + 0x10)

        entry_va = image_base + pe.OPTIONAL_HEADER.AddressOfEntryPoint
        uc.reg_write(UC_ARM_REG_SP, self.STACK_BASE + self.STACK_SIZE - 0x100)
        uc.reg_write(UC_ARM_REG_LR, self.EXIT_SENTINEL)
        uc.emu_start(entry_va, self.EXIT_SENTINEL, count=200000)


class TestAzeraFastSysInit(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        assert EXE_PATH.is_file(), f"Build {EXE_PATH} first"
        cls.exe_bytes = EXE_PATH.read_bytes()
        cls.pe = pefile.PE(data=cls.exe_bytes)
        cls.rom_exports = {
            e["name"] for e in json.loads(COREDLL_EXPORTS_JSON.read_text(encoding="utf-8")) if e.get("name")
        }

    def test_01_pe_headers_coredll_and_no_sleep(self):
        self.assertEqual(self.pe.FILE_HEADER.Machine, 0x1C2)
        self.assertEqual(self.pe.OPTIONAL_HEADER.Subsystem, 9)
        self.assertEqual(self.pe.OPTIONAL_HEADER.ImageBase, 0x10000)
        self.assertEqual(len(self.pe.DIRECTORY_ENTRY_IMPORT), 1)
        self.assertEqual(self.pe.DIRECTORY_ENTRY_IMPORT[0].dll.lower(), b"coredll.dll")

        imports = [imp.name.decode("ascii") for imp in self.pe.DIRECTORY_ENTRY_IMPORT[0].imports]
        self.assertEqual(sorted(set(imports) - self.rom_exports), [])
        self.assertNotIn("Sleep", imports, "AzeraFastSysInit.exe must NEVER import Sleep!")

        relocs = [e.rva for b in self.pe.DIRECTORY_ENTRY_BASERELOC for e in b.entries if e.type == 3]
        self.assertGreater(len(relocs), 0)

    def test_02_calib_absent_zero_sleep_immediate_signal_started_25(self):
        env = MockFastSysInitEnv(cmdline="25", files={})
        env.run(self.exe_bytes)

        self.assertEqual(env.opened_files, [r"\DiskA3\System\calib.bak", r"\DiskA3\System\calib.cgf"])
        self.assertEqual(env.reg_writes, {})
        self.assertEqual(env.signal_started_ids, [25])
        self.assertEqual(env.exit_thread_code, 0)
        self.assertIn("[AZERA-FAST-SYSINIT] CALIB_DEFAULT_HV\r\n", env.debug_strings)
        self.assertIn("[AZERA-FAST-SYSINIT] SIGNAL_STARTED id=25\r\n", env.debug_strings)

    def test_03_stock_binary_calib_cgf_restores_touch_registry(self):
        blob = make_stock_calib_blob(REAL_CAR_CALIB_TEXT)
        self.assertEqual(len(blob), 86)  # Exact byte size of My Device\DiskA3\System\calib.cgf

        env = MockFastSysInitEnv(
            cmdline="25",
            files={r"\DiskA3\System\calib.cgf": blob},
            reg_key_exists=True,
        )
        env.run(self.exe_bytes)

        self.assertEqual(env.signal_started_ids, [25])
        self.assertEqual(env.exit_thread_code, 0)
        self.assertIn("[AZERA-FAST-SYSINIT] CALIB_RESTORED\r\n", env.debug_strings)
        self.assertIn("[AZERA-FAST-SYSINIT] SIGNAL_STARTED id=25\r\n", env.debug_strings)

        key = r"hardware\devicemap\touch"
        self.assertIn((key, "calibrationdata"), env.reg_writes)
        dw_type, raw_val = env.reg_writes[(key, "calibrationdata")]
        self.assertEqual(dw_type, 1)  # REG_SZ
        self.assertEqual(raw_val, (REAL_CAR_CALIB_TEXT + "\x00").encode("utf-16le"))

        self.assertIn((key, "calibcheck"), env.reg_writes)
        chk_type, chk_val = env.reg_writes[(key, "calibcheck")]
        self.assertEqual(chk_type, 4)  # REG_DWORD
        self.assertEqual(chk_val, struct.pack("<I", 0))

    def test_04_calib_bak_takes_priority_over_calib_cgf_and_creates_key(self):
        bak_str = "500,500 200,200 200,800 800,800 800,200 "
        cgf_str = REAL_CAR_CALIB_TEXT
        env = MockFastSysInitEnv(
            cmdline="25",
            files={
                r"\DiskA3\System\calib.bak": make_stock_calib_blob(bak_str),
                r"\DiskA3\System\calib.cgf": make_stock_calib_blob(cgf_str),
            },
            reg_key_exists=False,  # Forces RegCreateKeyExW fallback path
        )
        env.run(self.exe_bytes)

        self.assertEqual(env.opened_files, [r"\DiskA3\System\calib.bak"])  # Short-circuits on calib.bak
        self.assertEqual(env.reg_created_keys, [r"HARDWARE\DEVICEMAP\TOUCH"])
        key = r"hardware\devicemap\touch"
        _, raw_val = env.reg_writes[(key, "calibrationdata")]
        self.assertEqual(raw_val, (bak_str + "\x00").encode("utf-16le"))
        self.assertEqual(env.signal_started_ids, [25])

    def test_05_plain_ascii_calib_restored_as_utf16le(self):
        ascii_str = "421,405 180,210 185,790 810,795 812,205\r\n"
        env = MockFastSysInitEnv(
            cmdline="25",
            files={r"\DiskA3\System\calib.bak": ascii_str.encode("ascii")},
        )
        env.run(self.exe_bytes)

        key = r"hardware\devicemap\touch"
        dw_type, raw_val = env.reg_writes[(key, "calibrationdata")]
        self.assertEqual(dw_type, 1)
        self.assertEqual(raw_val, ("421,405 180,210 185,790 810,795 812,205\x00").encode("utf-16le"))
        self.assertEqual(env.reg_writes[(key, "calibcheck")], (4, struct.pack("<I", 0)))
        self.assertEqual(env.signal_started_ids, [25])

    def test_06_corrupt_calib_rejected_and_empty_cmdline_defaults_to_25(self):
        env = MockFastSysInitEnv(
            cmdline="",
            files={
                r"\DiskA3\System\calib.bak": b"NOT_A_VALID_CALIBRATION_STRING!!",
                r"\DiskA3\System\calib.cgf": b"\x04\x00\x00\x00bad",
            },
        )
        env.run(self.exe_bytes)

        self.assertEqual(env.reg_writes, {})
        self.assertEqual(env.signal_started_ids, [25])
        self.assertIn("[AZERA-FAST-SYSINIT] CALIB_DEFAULT_HV\r\n", env.debug_strings)
        self.assertIn("[AZERA-FAST-SYSINIT] SIGNAL_STARTED id=25\r\n", env.debug_strings)

    def test_07_custom_launch_id_parsed_from_cmdline(self):
        env = MockFastSysInitEnv(cmdline="30", files={})
        env.run(self.exe_bytes)

        self.assertEqual(env.signal_started_ids, [30])
        self.assertIn("[AZERA-FAST-SYSINIT] SIGNAL_STARTED id=30\r\n", env.debug_strings)


if __name__ == "__main__":
    unittest.main(verbosity=2)
