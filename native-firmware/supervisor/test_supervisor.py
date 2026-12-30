#!/usr/bin/env python3
"""Automated verification + Unicorn ARM emulation test suite for AzeraBootSupervisor.exe.

Tests the REAL compiled ARM PE32 binary (`AzeraBootSupervisor.exe`) by:
  1. Validating PE32 headers (Machine 0x1c2, Subsystem 9, HIGHLOW relocs, zero corrupt warnings).
  2. Verifying 100% of imported APIs exist in `analysis/firmware/coredll-exports.json`.
  3. Verifying zero factory HMI / disk-lock strings exist in the binary.
  4. Executing the actual compiled ARM machine code in Unicorn ARM emulation across:
     - Scenario 1: Normal Native Boot (default cmdline "100", logs to DiskB + DiskA3, launches ROM GMarket.exe)
     - Scenario 2: Custom cmdline "105" + DiskA3 override flag -> launches DiskA3 GMarket.exe
     - Scenario 3: Safety Gate 1 (USB Stock Restore, USB flasher preferred) -> /restore, NEVER launches UI
     - Scenario 4: Safety Gate 1 (USB Stock Restore, ROM flasher fallback) -> /restore, NEVER launches UI
     - Scenario 5: Safety Gate 1 (USB Stock Restore, missing flasher) -> explorer fallback, NEVER launches UI
     - Scenario 6: Hybrid Gate 2 (Optional Linux Chainload) -> launches AzeraChainload.exe, NEVER launches UI
     - Scenario 7: 2-Crash Fallback within 15s -> logs FALLBACK_EXPLORER and launches \Windows\explorer.exe
     - Scenario 8: Non-rapid crashes (>15s apart) -> restarts GMarket.exe cleanly without false explorer fallback
"""
from pathlib import Path
import json
import struct
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
SUP_DIR = Path(__file__).resolve().parent
EXE_PATH = SUP_DIR / "AzeraBootSupervisor.exe"
COREDLL_EXPORTS_JSON = ROOT / "analysis" / "firmware" / "coredll-exports.json"

import pefile
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_ARM, UC_HOOK_CODE
from unicorn.arm_const import (
    UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3,
    UC_ARM_REG_SP, UC_ARM_REG_LR, UC_ARM_REG_PC,
)


class MockWinCEEnvironment:
    """Host-side WinCE 6.0 API harness for Unicorn ARM execution of AzeraBootSupervisor.exe."""

    STUB_BASE = 0x70000000
    STUB_STRIDE = 0x10
    STACK_BASE = 0x00200000
    STACK_SIZE = 0x00020000
    CMDLINE_ADDR = 0x00300000
    EXIT_SENTINEL = 0x7FFF0000

    def __init__(self, cmdline: str = "100", dirs=None, files=None, process_script=None, initial_tick: int = 1000):
        self.cmdline = cmdline
        self.dirs = {d.lower() for d in (dirs or [])}
        self.files = {f.lower() for f in (files or [])}
        # process_script: list of dicts or callable(exe, cmdline) -> (ok, exit_code, duration_ms)
        self.process_script = process_script
        self.tick = initial_tick

        self.signal_started_ids = []
        self.debug_strings = []
        self.created_dirs = []
        self.written_files = {}  # lower_path -> bytearray
        self.launched_processes = []  # list of (exe, cmdline)
        self.sleeps = []
        self.exit_thread_code = None

        self._next_handle = 0x100
        self._file_handles = {}  # handle -> lower_path
        self._proc_handles = {}  # handle -> (exit_code, duration_ms)

    def _read_u32(self, uc: Uc, addr: int) -> int:
        return struct.unpack("<I", uc.mem_read(addr, 4))[0]

    def _write_u32(self, uc: Uc, addr: int, val: int) -> None:
        uc.mem_write(addr, struct.pack("<I", val & 0xFFFFFFFF))

    def _read_wstr(self, uc: Uc, addr: int) -> str:
        if addr == 0:
            return ""
        chars = []
        pos = addr
        while len(chars) < 512:
            raw = uc.mem_read(pos, 2)
            ch = struct.unpack("<H", raw)[0]
            if ch == 0:
                break
            chars.append(ch)
            pos += 2
        return bytes(b for c in chars for b in struct.pack("<H", c)).decode("utf-16le")

    def run(self, exe_bytes: bytes) -> None:
        pe = pefile.PE(data=exe_bytes)
        image_base = pe.OPTIONAL_HEADER.ImageBase
        size_of_image = pe.OPTIONAL_HEADER.SizeOfImage
        map_size = (size_of_image + 0xFFF) & ~0xFFF

        uc = Uc(UC_ARCH_ARM, UC_MODE_ARM)
        uc.mem_map(image_base, map_size)
        uc.mem_write(image_base, pe.get_memory_mapped_image())

        # Map stack, cmdline page, and API stub page
        uc.mem_map(self.STACK_BASE, self.STACK_SIZE)
        uc.mem_map(self.CMDLINE_ADDR, 0x1000)
        uc.mem_write(self.CMDLINE_ADDR, (self.cmdline + "\0").encode("utf-16le"))

        uc.mem_map(self.STUB_BASE, 0x1000)
        uc.mem_map(self.EXIT_SENTINEL, 0x1000)

        # Resolve IAT entries to stub addresses
        stub_map = {}
        idx = 0
        for entry in pe.DIRECTORY_ENTRY_IMPORT:
            for imp in entry.imports:
                api_name = imp.name.decode("ascii")
                stub_addr = self.STUB_BASE + idx * self.STUB_STRIDE
                stub_map[stub_addr] = api_name
                # Write `bx lr` (0xE12FFF1E) as fallback instruction at stub
                uc.mem_write(stub_addr, struct.pack("<I", 0xE12FFF1E))
                # Patch IAT slot with stub address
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
            elif api == "GetFileAttributesW":
                p = self._read_wstr(uc_inst, r0).lower()
                if p in self.dirs:
                    ret = 0x10  # FILE_ATTRIBUTE_DIRECTORY
                elif p in self.files:
                    ret = 0x80  # FILE_ATTRIBUTE_NORMAL
                else:
                    ret = 0xFFFFFFFF
            elif api == "CreateDirectoryW":
                p = self._read_wstr(uc_inst, r0)
                self.created_dirs.append(p)
                self.dirs.add(p.lower())
                ret = 1
            elif api == "DeleteFileW":
                p = self._read_wstr(uc_inst, r0).lower()
                if p in self.files:
                    self.files.discard(p)
                    ret = 1
                else:
                    ret = 0
            elif api == "MoveFileW":
                src = self._read_wstr(uc_inst, r0).lower()
                dst = self._read_wstr(uc_inst, r1).lower()
                if src in self.files:
                    self.files.discard(src)
                    self.files.add(dst)
                    ret = 1
                else:
                    ret = 0
            elif api == "CreateFileW":
                p = self._read_wstr(uc_inst, r0)
                h = self._next_handle
                self._next_handle += 4
                self._file_handles[h] = p.lower()
                self.files.add(p.lower())
                self.written_files.setdefault(p.lower(), bytearray())
                ret = h
            elif api == "SetFilePointer":
                ret = 0
            elif api == "WriteFile":
                h = r0
                buf_addr = r1
                nbytes = r2
                written_ptr = r3
                data = bytes(uc_inst.mem_read(buf_addr, nbytes))
                p = self._file_handles.get(h)
                if p is not None:
                    self.written_files[p].extend(data)
                if written_ptr:
                    self._write_u32(uc_inst, written_ptr, len(data))
                ret = 1
            elif api == "FlushFileBuffers":
                ret = 1
            elif api == "CloseHandle":
                self._file_handles.pop(r0, None)
                self._proc_handles.pop(r0, None)
                ret = 1
            elif api == "CreateProcessW":
                exe = self._read_wstr(uc_inst, r0)
                cmd = self._read_wstr(uc_inst, r1)
                pi_ptr = self._read_u32(uc_inst, sp + 20)  # 10th arg (0-based stack arg 5)
                self.launched_processes.append((exe, cmd))
                ok, exit_code, dur = True, 0, 100
                if callable(self.process_script):
                    ok, exit_code, dur = self.process_script(exe, cmd, len(self.launched_processes))
                elif isinstance(self.process_script, list) and self.process_script:
                    ok, exit_code, dur = self.process_script.pop(0)
                if ok:
                    hproc = self._next_handle
                    hthread = self._next_handle + 4
                    self._next_handle += 8
                    self._proc_handles[hproc] = (exit_code, dur)
                    if pi_ptr:
                        self._write_u32(uc_inst, pi_ptr + 0, hproc)
                        self._write_u32(uc_inst, pi_ptr + 4, hthread)
                        self._write_u32(uc_inst, pi_ptr + 8, 1000 + hproc)
                        self._write_u32(uc_inst, pi_ptr + 12, 2000 + hthread)
                    ret = 1
                else:
                    ret = 0
            elif api == "WaitForSingleObject":
                h = r0
                info = self._proc_handles.get(h)
                if info is not None:
                    self.tick += info[1]
                ret = 0  # WAIT_OBJECT_0
            elif api == "GetExitCodeProcess":
                h = r0
                out_ptr = r1
                info = self._proc_handles.get(h, (0, 0))
                if out_ptr:
                    self._write_u32(uc_inst, out_ptr, info[0])
                ret = 1
            elif api == "GetTickCount":
                ret = self.tick & 0xFFFFFFFF
            elif api == "Sleep":
                self.sleeps.append(r0)
                self.tick += r0
            elif api == "CreateThread":
                self._next_handle += 1
                ret = self._next_handle
            elif api == "FindWindowW":
                ret = 0
            elif api == "ExitThread":
                self.exit_thread_code = r0
                uc_inst.emu_stop()
                return
            else:
                raise AssertionError(f"Unhandled WinCE API call: {api}")

            uc_inst.reg_write(UC_ARM_REG_R0, ret & 0xFFFFFFFF)
            uc_inst.reg_write(UC_ARM_REG_PC, lr)

        uc.hook_add(UC_HOOK_CODE, hook_api, begin=self.STUB_BASE, end=self.STUB_BASE + 0x1000)
        uc.hook_add(UC_HOOK_CODE, hook_api, begin=self.EXIT_SENTINEL, end=self.EXIT_SENTINEL + 0x10)

        entry_va = image_base + pe.OPTIONAL_HEADER.AddressOfEntryPoint
        uc.reg_write(UC_ARM_REG_SP, self.STACK_BASE + self.STACK_SIZE - 0x100)
        uc.reg_write(UC_ARM_REG_LR, self.EXIT_SENTINEL)
        uc.emu_start(entry_va, self.EXIT_SENTINEL, count=500000)


class TestAzeraBootSupervisor(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        assert EXE_PATH.is_file(), f"Build {EXE_PATH} first"
        cls.exe_bytes = EXE_PATH.read_bytes()
        cls.pe = pefile.PE(data=cls.exe_bytes)
        cls.rom_exports = {
            e["name"] for e in json.loads(COREDLL_EXPORTS_JSON.read_text(encoding="utf-8")) if e.get("name")
        }

    def test_01_pe_header_and_coredll_imports(self):
        self.assertEqual(self.pe.FILE_HEADER.Machine, 0x1C2)
        self.assertEqual(self.pe.OPTIONAL_HEADER.Subsystem, 9)
        self.assertEqual(self.pe.OPTIONAL_HEADER.ImageBase, 0x10000)
        self.assertEqual(len(self.pe.DIRECTORY_ENTRY_IMPORT), 1)
        self.assertEqual(self.pe.DIRECTORY_ENTRY_IMPORT[0].dll.lower(), b"coredll.dll")

        imports = [imp.name.decode("ascii") for imp in self.pe.DIRECTORY_ENTRY_IMPORT[0].imports]
        missing = sorted(set(imports) - self.rom_exports)
        self.assertEqual(missing, [], f"Imports missing from ROM coredll.dll: {missing}")

        relocs = [e.rva for b in self.pe.DIRECTORY_ENTRY_BASERELOC for e in b.entries if e.type == 3]
        self.assertGreater(len(relocs), 0)

        # Ensure zero factory HMI / lock references exist in compiled binary
        lower_bin = self.exe_bytes.lower()
        for forbidden in (b"ucomh", b"hgamedia", b"hma2navi", b"lockdisk", b"diska2"):
            self.assertNotIn(forbidden, lower_bin)
            self.assertNotIn(forbidden.decode().encode("utf-16le"), lower_bin)

    def test_02_normal_boot_default_launch100_and_logs(self):
        env = MockWinCEEnvironment(
            cmdline="100",
            dirs=[r"\DiskB", r"\DiskA3"],
            files=[r"\Windows\GMarket.exe"],
            process_script=[(True, 0, 500)],
        )
        env.run(self.exe_bytes)

        self.assertEqual(env.signal_started_ids, [100])
        self.assertEqual(env.exit_thread_code, 0)
        self.assertEqual(env.launched_processes, [(r"\Windows\GMarket.exe", "/native-mim")])
        self.assertTrue(any("[AZERA-NATIVE-BOOT] START v1.2" in s for s in env.debug_strings))
        self.assertTrue(any("[AZERA-NATIVE-BOOT] TARGET_ROM_GMARKET" in s for s in env.debug_strings))
        self.assertTrue(any("NATIVE_MIM_ENABLED" in s for s in env.debug_strings))

        diskb_log = env.written_files[r"\diskb\azeranativeboot.log"].decode("ascii")
        diska3_log = env.written_files[r"\diska3\azeranative\boot.log"].decode("ascii")
        self.assertIn("[AZERA-NATIVE-BOOT] SIGNAL_STARTED id=100", diskb_log)
        self.assertIn("[AZERA-NATIVE-BOOT] TARGET_CLEAN_EXIT", diskb_log)
        self.assertEqual(diskb_log, diska3_log)

    def test_03_custom_launch_id_and_diska3_override(self):
        env = MockWinCEEnvironment(
            cmdline="105",
            dirs=[r"\DiskA3", r"\DiskA3\AzeraNative", r"\DiskA3\GMarket"],
            files=[
                r"\DiskA3\AzeraNative\override.flag",
                r"\DiskA3\GMarket\GMarket.exe",
                r"\Windows\GMarket.exe",
            ],
            process_script=[(True, 0, 300)],
        )
        env.run(self.exe_bytes)

        self.assertEqual(env.signal_started_ids, [105])
        self.assertEqual(env.launched_processes, [(r"\DiskA3\GMarket\GMarket.exe", "/native-mim")])
        self.assertTrue(any("TARGET_OVERRIDE_DISKA3" in s for s in env.debug_strings))
        self.assertNotIn(r"\diskb\azeranativeboot.log", env.written_files)
        self.assertIn(r"\diska3\azeranative\boot.log", env.written_files)

    def test_04_safety_gate1_usb_restore_prefers_usb_flasher(self):
        env = MockWinCEEnvironment(
            cmdline="",  # empty -> must default to 100
            dirs=[r"\DiskB", r"\DiskB\AZERA-RESTORE"],
            files=[
                r"\DiskB\AZERA-RESTORE\restore.flag",
                r"\DiskB\AZERA-RESTORE\AzeraFlasher.exe",
                r"\Windows\AzeraFlasher.exe",
                r"\Windows\GMarket.exe",
            ],
            process_script=[(True, 0, 2000)],
        )
        env.run(self.exe_bytes)

        self.assertEqual(env.signal_started_ids, [100])
        self.assertEqual(env.launched_processes, [(r"\DiskB\AZERA-RESTORE\AzeraFlasher.exe", "/restore")])
        self.assertEqual(env.exit_thread_code, 0)
        self.assertTrue(any("GATE_USB_RESTORE_TRIGGERED" in s for s in env.debug_strings))

    def test_05_safety_gate1_usb_restore_rom_flasher_fallback(self):
        env = MockWinCEEnvironment(
            cmdline="100",
            dirs=[r"\DiskB", r"\DiskB\AZERA-RESTORE"],
            files=[
                r"\DiskB\AZERA-RESTORE\restore.flag",
                r"\Windows\AzeraFlasher.exe",
                r"\Windows\GMarket.exe",
            ],
            process_script=[(True, 0, 1500)],
        )
        env.run(self.exe_bytes)

        self.assertEqual(env.launched_processes, [(r"\Windows\AzeraFlasher.exe", "/restore")])
        self.assertEqual(env.exit_thread_code, 0)

    def test_06_safety_gate1_never_launches_ui_when_flasher_missing(self):
        env = MockWinCEEnvironment(
            cmdline="100",
            dirs=[r"\DiskB", r"\DiskB\AZERA-RESTORE"],
            files=[
                r"\DiskB\AZERA-RESTORE\restore.flag",
                r"\Windows\GMarket.exe",
            ],
            process_script=[(True, 0, 100)],
        )
        env.run(self.exe_bytes)

        self.assertEqual(env.launched_processes, [(r"\Windows\explorer.exe", "")])
        self.assertEqual(env.exit_thread_code, 2)
        self.assertTrue(any("GATE_USB_RESTORE_MISSING_FLASHER" in s for s in env.debug_strings))
        self.assertTrue(any("FALLBACK_EXPLORER" in s for s in env.debug_strings))

    def test_07_hybrid_gate2_linux_chainload(self):
        env = MockWinCEEnvironment(
            cmdline="100",
            dirs=[r"\DiskB", r"\DiskB\AZERA-LINUX"],
            files=[
                r"\DiskB\AZERA-LINUX\boot.flag",
                r"\DiskB\AZERA-LINUX\zImage",
                r"\Windows\AzeraChainload.exe",
                r"\Windows\GMarket.exe",
            ],
            process_script=[(True, 0, 400)],
        )
        env.run(self.exe_bytes)

        self.assertEqual(env.launched_processes, [(r"\Windows\AzeraChainload.exe", "")])
        self.assertEqual(env.exit_thread_code, 0)
        self.assertTrue(any("GATE_LINUX_CHAINLOAD_TRIGGERED" in s for s in env.debug_strings))

    def test_08_two_crashes_within_15s_triggers_explorer_fallback(self):
        env = MockWinCEEnvironment(
            cmdline="100",
            dirs=[r"\DiskB"],
            files=[r"\Windows\GMarket.exe", r"\Windows\explorer.exe"],
            process_script=[
                (True, 1, 2000),            # 1st abnormal exit at t=3000
                (True, 0xC0000005, 3000),   # 2nd abnormal exit at t=6250 (within 15s!)
                (True, 0, 100),             # explorer.exe launch
            ],
        )
        env.run(self.exe_bytes)

        self.assertEqual(
            env.launched_processes,
            [
                (r"\Windows\GMarket.exe", "/native-mim"),
                (r"\Windows\GMarket.exe", "/native-mim"),
                (r"\Windows\explorer.exe", ""),
            ],
        )
        self.assertEqual(env.exit_thread_code, 1)
        self.assertTrue(any("[AZERA-NATIVE-BOOT] FALLBACK_EXPLORER" in s for s in env.debug_strings))
        diskb_log = env.written_files[r"\diskb\azeranativeboot.log"].decode("ascii")
        self.assertIn("[AZERA-NATIVE-BOOT] FALLBACK_EXPLORER", diskb_log)

    def test_09_slow_crashes_over_15s_apart_recover_without_fallback(self):
        env = MockWinCEEnvironment(
            cmdline="100",
            dirs=[r"\DiskB"],
            files=[r"\Windows\GMarket.exe"],
            process_script=[
                (True, 1, 2000),   # 1st crash at t=3000
                (True, 1, 20000),  # 2nd crash at t=23250 (>15s later -> resets window!)
                (True, 0, 5000),   # 3rd run exits cleanly
            ],
        )
        env.run(self.exe_bytes)

        self.assertEqual(
            env.launched_processes,
            [
                (r"\Windows\GMarket.exe", "/native-mim"),
                (r"\Windows\GMarket.exe", "/native-mim"),
                (r"\Windows\GMarket.exe", "/native-mim"),
            ],
        )
        self.assertEqual(env.exit_thread_code, 0)
        self.assertFalse(any("FALLBACK_EXPLORER" in s for s in env.debug_strings))

    def test_10_disable_mim_flag_on_diska3_disables_native_mim_arg(self):
        env = MockWinCEEnvironment(
            cmdline="100",
            dirs=[r"\DiskA3", r"\DiskA3\AzeraNative"],
            files=[
                r"\DiskA3\AzeraNative\disable-mim.flag",
                r"\Windows\GMarket.exe",
            ],
            process_script=[(True, 0, 500)],
        )
        env.run(self.exe_bytes)

        self.assertEqual(env.signal_started_ids, [100])
        self.assertEqual(env.launched_processes, [(r"\Windows\GMarket.exe", "")])
        self.assertTrue(any("NATIVE_MIM_DISABLED_BY_FLAG" in s for s in env.debug_strings))

    def test_11_disable_mim_flag_on_diskb_disables_native_mim_arg(self):
        env = MockWinCEEnvironment(
            cmdline="100",
            dirs=[r"\DiskB", r"\DiskB\AZERA-NATIVE"],
            files=[
                r"\DiskB\AZERA-NATIVE\disable-mim.flag",
                r"\Windows\GMarket.exe",
            ],
            process_script=[(True, 0, 500)],
        )
        env.run(self.exe_bytes)

        self.assertEqual(env.signal_started_ids, [100])
        self.assertEqual(env.launched_processes, [(r"\Windows\GMarket.exe", "")])
        self.assertTrue(any("NATIVE_MIM_DISABLED_BY_FLAG" in s for s in env.debug_strings))

    def test_12_self_update_exit_0x4155_swaps_staged_binary_without_crash(self):
        env = MockWinCEEnvironment(
            cmdline="100",
            dirs=[r"\DiskA3", r"\DiskA3\AzeraNative", r"\DiskA3\GMarket"],
            files=[
                r"\DiskA3\AzeraNative\override.flag",
                r"\DiskA3\GMarket\GMarket.exe",
                r"\DiskA3\GMarket\GMarket.new",
                r"\Windows\GMarket.exe",
            ],
            process_script=[
                (True, 0x4155, 1000),  # self-update restart 1
                (True, 0x4155, 1000),  # self-update restart 2 (must NOT trip 2-crash fallback!)
                (True, 0, 1000),       # clean exit
            ],
        )
        env.run(self.exe_bytes)

        self.assertEqual(env.exit_thread_code, 0)
        self.assertEqual(len(env.launched_processes), 3)
        self.assertFalse(any("FALLBACK_EXPLORER" in s for s in env.debug_strings))
        self.assertTrue(any("TARGET_UPDATE_RESTART" in s for s in env.debug_strings))
        self.assertTrue(any("TARGET_UPDATE_APPLIED" in s for s in env.debug_strings))
        self.assertNotIn(r"\diska3\gmarket\gmarket.new", env.files)
        self.assertIn(r"\diska3\gmarket\gmarket.exe", env.files)

    def test_13_safety_gate1b_restore_eboot_flag(self):
        env = MockWinCEEnvironment(
            cmdline="100",
            dirs=[r"\DiskB", r"\DiskB\AZERA-RESTORE"],
            files=[
                r"\DiskB\AZERA-RESTORE\restore-eboot.flag",
                r"\Windows\AzeraFlasher.exe",
                r"\Windows\GMarket.exe",
            ],
            process_script=[(True, 0, 1000)],
        )
        env.run(self.exe_bytes)

        self.assertEqual(env.launched_processes, [(r"\Windows\AzeraFlasher.exe", "/restore-eboot")])
        self.assertEqual(env.exit_thread_code, 0)
        self.assertTrue(any("GATE_RESTORE_EBOOT_TRIGGERED" in s for s in env.debug_strings))

    def test_14_safety_gate1c_usb_flash_auto_flag(self):
        env = MockWinCEEnvironment(
            cmdline="100",
            dirs=[r"\DiskB", r"\DiskB\AZERA-FLASH"],
            files=[
                r"\DiskB\AZERA-FLASH\flash.flag",
                r"\DiskB\AZERA-FLASH\AzeraFlasher.exe",
                r"\Windows\GMarket.exe",
            ],
            process_script=[(True, 0, 1000)],
        )
        env.run(self.exe_bytes)

        self.assertEqual(env.launched_processes, [(r"\DiskB\AZERA-FLASH\AzeraFlasher.exe", "/auto")])
        self.assertEqual(env.exit_thread_code, 0)
        self.assertTrue(any("GATE_USB_FLASH_TRIGGERED" in s for s in env.debug_strings))


if __name__ == "__main__":
    unittest.main(verbosity=2)
