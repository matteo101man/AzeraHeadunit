"""Comprehensive automated test suite for AzeraFlasher.exe.

1. Validates PE header, section alignment, forbidden-tag absence, and 100%
   coredll-exports.json import compliance.
2. Executes the ACTUAL compiled ARM AzeraFlasher.exe inside Unicorn ARM32
   emulation against a faithful 64 MiB sparse-sector simulated DSK1:
   moviDisk.dll IOCTL 0xBBD device (modeled 1:1 from disassembled moviDisk.dll
   0x1000ea10 / 0x1000e3c0).

Never invokes cerf.exe. Never modifies any original backup or reference file.
"""
from pathlib import Path
import hashlib
import json
import struct
import sys
import time
import zlib

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(ROOT / "analysis" / "collector-tools"))
sys.path.insert(0, str(HERE))

import pefile
import sign_firmware
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_ARM, UC_HOOK_CODE, UC_PROT_ALL
from unicorn.arm_const import (
    UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3,
    UC_ARM_REG_SP, UC_ARM_REG_LR, UC_ARM_REG_PC,
)

EXE_PATH = HERE / "AzeraFlasher.exe"
COREDLL_EXPORTS_PATH = ROOT / "analysis" / "firmware" / "coredll-exports.json"
REAL_MOVIDISK_PATH = ROOT / "Azera-platform-backup" / "Run00000001" / "Windows" / "moviDisk.dll"
REAL_STOCK_CFG_PATH = ROOT / "analysis" / "firmware" / "original-config.bin"
REAL_STOCK_OS_PATH = ROOT / "analysis" / "firmware" / "original-os.nb0"
REAL_STOCK_LOGO_PATH = ROOT / "analysis" / "firmware" / "original-boot-logo.bmp"

SECTOR_SIZE = 512
DISK_PREFIX_SECTORS = 0x20000  # 64 MiB sparse backing (131,072 sectors)


def build_valid_custom_image(span: int = 0x40000, seed_byte: int = 0x5A) -> tuple[bytes, bytes]:
    """Build a synthetic valid WinCE OS NB0 image + matching 512-byte GFCB."""
    assert 0x1000 <= span <= 0x1A00000 and (span % 4) == 0
    os_img = bytearray(span)
    # Fill deterministic pattern
    for i in range(0, span, 4):
        struct.pack_into("<I", os_img, i, ((i * 2654435761) ^ (seed_byte * 0x01010101)) & 0xFFFFFFFF)
    # Put valid ECEC signature and ROMHDR offset/VA
    romhdr_off = span - 0x200
    romhdr_va = 0x84001000 + romhdr_off
    struct.pack_into("<III", os_img, 0x40, 0x43454345, romhdr_va, romhdr_off)
    # Compute 3-chunk 10,000,000-byte additive 32-bit word sums
    sums = [0, 0, 0]
    for idx, off in enumerate((0, 10_000_000, 20_000_000)):
        if off < span:
            chunk = os_img[off : min(span, off + 10_000_000)]
            n = len(chunk) // 4
            sums[idx] = sum(struct.unpack(f"<{n}I", chunk[: n * 4])) & 0xFFFFFFFF

    cfg = bytearray(512)
    struct.pack_into("<II", cfg, 0x04, 0x42434647, 1)  # GFCB, version 1
    struct.pack_into("<III", cfg, 0x4C, 0x80001000, span, 0x80001040)
    struct.pack_into("<III", cfg, 0x58, sums[0], sums[1], sums[2])
    # Set +0x00 additive checksum so 128-DWORD sum == 0
    s = sum(struct.unpack("<128I", cfg)) & 0xFFFFFFFF
    struct.pack_into("<I", cfg, 0x00, (-s) & 0xFFFFFFFF)
    assert (sum(struct.unpack("<128I", cfg)) & 0xFFFFFFFF) == 0
    return bytes(cfg), bytes(os_img)


def build_valid_bmp(total_size: int = 0x4020) -> bytes:
    """Build a valid BMP header + deterministic payload."""
    assert total_size >= 54
    bmp = bytearray(total_size)
    bmp[0:2] = b"BM"
    struct.pack_into("<III", bmp, 2, total_size, 0, 54)
    struct.pack_into("<IIIHH", bmp, 14, 40, 64, 64, 1, 16)
    for i in range(54, total_size):
        bmp[i] = (i * 37 + 13) & 0xFF
    return bytes(bmp)


class SimulatedMoviDisk:
    """Faithful 64 MiB sparse-sector model of moviDisk.dll IOCTL 0xBBD (0x1000e3c0)."""

    def __init__(self, corrupt_write_sector: int | None = None):
        # Sparse sector storage: sector_idx -> bytes(512)
        self.sectors: dict[int, bytearray] = {}
        self.state: int = 0
        self.cursor: int = 0
        self.written_sectors: set[int] = set()
        self.events: list[tuple] = []
        self.corrupt_write_sector = corrupt_write_sector
        self.forbidden_calls: list[str] = []

    def preload(self, start_sector: int, data: bytes):
        n_sec = (len(data) + SECTOR_SIZE - 1) // SECTOR_SIZE
        for s in range(n_sec):
            chunk = data[s * SECTOR_SIZE : (s + 1) * SECTOR_SIZE]
            buf = bytearray(SECTOR_SIZE)
            buf[: len(chunk)] = chunk
            self.sectors[start_sector + s] = buf

    def read_range(self, start_sector: int, byte_len: int) -> bytes:
        out = bytearray()
        n_sec = (byte_len + SECTOR_SIZE - 1) // SECTOR_SIZE
        for s in range(n_sec):
            out.extend(self.sectors.get(start_sector + s, bytes(SECTOR_SIZE)))
        return bytes(out[:byte_len])

    def handle_ioctl_bbd(self, mu: Uc, in_ptr: int, in_len: int, out_ptr: int, out_len: int) -> int:
        assert in_len == 36, f"Expected 36-byte BbdReq, got {in_len}"
        assert out_ptr != 0 and out_len >= 4, "Expected 4-byte pOutBuf"
        raw = bytes(mu.mem_read(in_ptr, 36))
        mode, op = raw[0], raw[1]
        tag = raw[8:12].decode("ascii", errors="replace")
        start_sec, length = struct.unpack_from("<II", raw, 0x14)
        buf_ptr = struct.unpack_from("<I", raw, 0x20)[0]

        if tag in ("DMPW", "BIPO", "BRAW"):
            self.forbidden_calls.append(tag)
            raise AssertionError(f"FORBIDDEN IOCTL 0xBBD TAG ISSUED: {tag}")

        if op == 2:  # Write Init (moviDisk.dll 0x1000e3e4..0x1000e5bc)
            self.state = 0
            if tag == "LOGO":
                self.state, self.cursor = 3, 0x300
            elif tag == "KERN":
                self.state, self.cursor = 2, 0xC00
            elif tag == "CONF":
                self.state, self.cursor = 6, 0xBFF
            else:
                raise AssertionError(f"Unexpected Write Init tag {tag!r}")
            self.events.append(("WRITE_INIT", tag, self.cursor, length))
            mu.mem_write(out_ptr, struct.pack("<I", 0))
            return 0  # Real moviDisk.dll DSK_IOControl ALWAYS returns 0 for 0xBBD!

        if op in (0, 5):  # Read Init (moviDisk.dll 0x1000e814..0x1000e8d4)
            if tag == "CONF":
                self.state, self.cursor = 6, 0xBFF
            elif tag == "DMPR":
                self.state, self.cursor = 7, start_sec
                # moviDisk.dll 0x1000e8b0 overwrites +0x18 with total sectors
                mu.mem_write(in_ptr + 0x18, struct.pack("<I", DISK_PREFIX_SECTORS))
            else:
                raise AssertionError(f"Unexpected Read Init tag {tag!r}")
            self.events.append(("READ_INIT", tag, self.cursor, length))
            mu.mem_write(out_ptr, struct.pack("<I", 0))
            return 0

        if op == 3:  # Write Transfer (moviDisk.dll 0x1000e5d0..0x1000e6e4)
            if length < SECTOR_SIZE:
                n_sec = 1
                payload = bytearray(SECTOR_SIZE)
                payload[:length] = mu.mem_read(buf_ptr, length)
            else:
                n_sec = length >> 9
                payload = bytearray(mu.mem_read(buf_ptr, n_sec * SECTOR_SIZE))

            end_sec = self.cursor + n_sec
            in_bounds = (
                (self.state == 3 and end_sec <= 0xC00)
                or (self.state == 2 and end_sec <= 0x18BF8)
                or (self.state == 6 and end_sec <= 0xC00)
            )
            if in_bounds:
                for i in range(n_sec):
                    sec_no = self.cursor + i
                    sec_data = bytearray(payload[i * SECTOR_SIZE : (i + 1) * SECTOR_SIZE])
                    if self.corrupt_write_sector is not None and sec_no == self.corrupt_write_sector:
                        sec_data[17] ^= 0xFF  # Silent single-byte flash corruption
                    self.sectors[sec_no] = sec_data
                    self.written_sectors.add(sec_no)
                self.events.append(("WRITE_XFER", self.state, self.cursor, n_sec))
                self.cursor += n_sec
            else:
                self.events.append(("WRITE_OOB_DROPPED", self.state, self.cursor, n_sec))
            # Note: real moviDisk.dll STILL writes 0 to *pOutBuf!
            mu.mem_write(out_ptr, struct.pack("<I", 0))
            return 0

        if op == 1:  # Read Transfer (moviDisk.dll 0x1000e6e8..0x1000e808)
            n_sec = 1 if length < SECTOR_SIZE else (length >> 9)
            end_sec = self.cursor + n_sec
            if (self.state == 6 and end_sec <= 0xC00) or (self.state == 7 and end_sec <= DISK_PREFIX_SECTORS):
                buf = bytearray()
                for i in range(n_sec):
                    buf.extend(self.sectors.get(self.cursor + i, bytes(SECTOR_SIZE)))
                to_copy = length if length < SECTOR_SIZE else n_sec * SECTOR_SIZE
                mu.mem_write(buf_ptr, bytes(buf[:to_copy]))
                self.events.append(("READ_XFER", self.state, self.cursor, n_sec))
                if self.state == 7:
                    self.cursor += n_sec
            mu.mem_write(out_ptr, struct.pack("<I", 0))
            return 0

        # Invalid op: do not touch *pOutBuf (matches moviDisk.dll 0x1000e6ec -> 0x1000e8d8)
        return 0


class WinCEHarness:
    """Minimal Unicorn ARM32 WinCE PE runner with VFS + SimulatedMoviDisk."""

    STUB_BASE = 0x70000000
    STACK_BASE = 0x08000000
    STACK_SIZE = 0x40000
    CMDLINE_ADDR = 0x09000000
    EXIT_SENTINEL = 0x7FFF0000

    def __init__(self, exe_bytes: bytes, vfs: dict[str, bytearray], disk: SimulatedMoviDisk, cmdline: str):
        self.exe_bytes = exe_bytes
        self.vfs = {k.lower(): bytearray(v) for k, v in vfs.items()}
        self.disk = disk
        self.cmdline = cmdline
        self.handles: dict[int, dict] = {}
        self.next_handle = 0x100
        self.last_error = 0
        self.exit_code: int | None = None
        self.disk_opens: list[int] = []
        self.stub_to_name: dict[int, str] = {}

    @staticmethod
    def _read_wstr(mu: Uc, ptr: int) -> str:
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

    @staticmethod
    def _stack_arg(mu: Uc, idx: int) -> int:
        sp = mu.reg_read(UC_ARM_REG_SP)
        return struct.unpack("<I", mu.mem_read(sp + idx * 4, 4))[0]

    def run(self) -> int:
        pe = pefile.PE(data=self.exe_bytes)
        base = pe.OPTIONAL_HEADER.ImageBase
        img_size = (pe.OPTIONAL_HEADER.SizeOfImage + 0xFFF) & ~0xFFF

        mu = Uc(UC_ARCH_ARM, UC_MODE_ARM)
        mu.mem_map(base, img_size, UC_PROT_ALL)
        mu.mem_write(base, self.exe_bytes[: pe.OPTIONAL_HEADER.SizeOfHeaders])
        for sec in pe.sections:
            vaddr = base + sec.VirtualAddress
            data = sec.get_data()
            mu.mem_write(vaddr, data)

        # Map API stub area + stack + cmdline + exit sentinel
        mu.mem_map(self.STUB_BASE, 0x10000, UC_PROT_ALL)
        mu.mem_map(self.STACK_BASE, self.STACK_SIZE, UC_PROT_ALL)
        mu.mem_map(self.CMDLINE_ADDR, 0x1000, UC_PROT_ALL)
        mu.mem_map(self.EXIT_SENTINEL, 0x1000, UC_PROT_ALL)

        # Populate IAT with stub addresses (each stub contains BX LR = 0xE12FFF1E)
        stub_addr = self.STUB_BASE
        for entry in pe.DIRECTORY_ENTRY_IMPORT:
            for imp in entry.imports:
                name = imp.name.decode()
                mu.mem_write(imp.address, struct.pack("<I", stub_addr))
                mu.mem_write(stub_addr, struct.pack("<I", 0xE12FFF1E))
                self.stub_to_name[stub_addr] = name
                stub_addr += 4

        mu.mem_write(self.CMDLINE_ADDR, (self.cmdline + "\0").encode("utf-16le"))
        mu.mem_write(self.EXIT_SENTINEL, struct.pack("<I", 0xE12FFF1E))

        def hook_stub(uc: Uc, address: int, size: int, user_data):
            if address == self.EXIT_SENTINEL:
                uc.emu_stop()
                return
            name = self.stub_to_name.get(address)
            if name is None:
                return
            ret = self._dispatch_api(uc, name)
            if self.exit_code is not None:
                uc.emu_stop()
                return
            uc.reg_write(UC_ARM_REG_R0, ret & 0xFFFFFFFF)
            uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

        mu.hook_add(UC_HOOK_CODE, hook_stub, begin=self.STUB_BASE, end=self.STUB_BASE + 0x1000)
        mu.hook_add(UC_HOOK_CODE, hook_stub, begin=self.EXIT_SENTINEL, end=self.EXIT_SENTINEL + 4)

        sp = self.STACK_BASE + self.STACK_SIZE - 0x1000
        mu.reg_write(UC_ARM_REG_SP, sp)
        mu.reg_write(UC_ARM_REG_R0, base)
        mu.reg_write(UC_ARM_REG_R1, 0)
        mu.reg_write(UC_ARM_REG_R2, self.CMDLINE_ADDR)
        mu.reg_write(UC_ARM_REG_R3, 5)
        mu.reg_write(UC_ARM_REG_LR, self.EXIT_SENTINEL)

        entry_va = base + pe.OPTIONAL_HEADER.AddressOfEntryPoint
        mu.emu_start(entry_va, self.EXIT_SENTINEL)
        assert self.exit_code is not None, "Process exited without calling ExitThread"
        return self.exit_code

    def _dispatch_api(self, mu: Uc, name: str) -> int:
        r0 = mu.reg_read(UC_ARM_REG_R0)
        r1 = mu.reg_read(UC_ARM_REG_R1)
        r2 = mu.reg_read(UC_ARM_REG_R2)
        r3 = mu.reg_read(UC_ARM_REG_R3)

        if name == "CreateFileW":
            path = self._read_wstr(mu, r0)
            access = r1
            disp = self._stack_arg(mu, 0)  # 5th arg
            key = path.lower()
            if key == "dsk1:":
                self.disk_opens.append(access)
                h = self.next_handle
                self.next_handle += 4
                self.handles[h] = {"type": "disk", "access": access}
                return h
            if disp == 3:  # OPEN_EXISTING
                if key not in self.vfs:
                    self.last_error = 2
                    return 0xFFFFFFFF
            elif disp == 2:  # CREATE_ALWAYS
                self.vfs[key] = bytearray()
            elif disp == 4:  # OPEN_ALWAYS
                if key not in self.vfs:
                    self.vfs[key] = bytearray()
            else:
                self.last_error = 87
                return 0xFFFFFFFF
            h = self.next_handle
            self.next_handle += 4
            self.handles[h] = {"type": "file", "key": key, "pos": 0, "access": access}
            return h

        if name == "ReadFile":
            h_obj = self.handles.get(r0)
            if not h_obj or h_obj["type"] != "file":
                self.last_error = 6
                return 0
            data = self.vfs[h_obj["key"]]
            pos = h_obj["pos"]
            chunk = bytes(data[pos : pos + r2])
            if chunk:
                mu.mem_write(r1, chunk)
            h_obj["pos"] += len(chunk)
            if r3:
                mu.mem_write(r3, struct.pack("<I", len(chunk)))
            return 1

        if name == "WriteFile":
            h_obj = self.handles.get(r0)
            if not h_obj or h_obj["type"] != "file":
                self.last_error = 6
                return 0
            data = self.vfs[h_obj["key"]]
            pos = h_obj["pos"]
            payload = bytes(mu.mem_read(r1, r2))
            if pos > len(data):
                data.extend(b"\x00" * (pos - len(data)))
            data[pos : pos + r2] = payload
            h_obj["pos"] += r2
            if r3:
                mu.mem_write(r3, struct.pack("<I", r2))
            return 1

        if name == "CloseHandle":
            self.handles.pop(r0, None)
            return 1

        if name == "FlushFileBuffers":
            return 1

        if name == "SetFilePointer":
            h_obj = self.handles.get(r0)
            if not h_obj or h_obj["type"] != "file":
                return 0xFFFFFFFF
            dist = struct.unpack("<i", struct.pack("<I", r1))[0]
            method = r3
            if method == 0:
                new_pos = dist
            elif method == 1:
                new_pos = h_obj["pos"] + dist
            elif method == 2:
                new_pos = len(self.vfs[h_obj["key"]]) + dist
            else:
                return 0xFFFFFFFF
            h_obj["pos"] = max(0, new_pos)
            return h_obj["pos"]

        if name == "GetFileSize":
            h_obj = self.handles.get(r0)
            if not h_obj or h_obj["type"] != "file":
                return 0xFFFFFFFF
            if r1:
                mu.mem_write(r1, struct.pack("<I", 0))
            return len(self.vfs[h_obj["key"]])

        if name == "GetFileAttributesW":
            key = self._read_wstr(mu, r0).lower()
            return 0x80 if key in self.vfs else 0xFFFFFFFF

        if name == "CreateDirectoryW":
            return 1

        if name == "DeviceIoControl":
            h_obj = self.handles.get(r0)
            assert h_obj and h_obj["type"] == "disk", f"DeviceIoControl on non-disk handle {r0:#x}"
            ioctl = r1
            in_ptr = r2
            in_len = r3
            out_ptr = self._stack_arg(mu, 0)
            out_len = self._stack_arg(mu, 1)
            ret_ptr = self._stack_arg(mu, 2)
            assert ioctl == 0xBBD, f"Unexpected IOCTL {ioctl:#x} (only 0xBBD allowed)"
            if ret_ptr:
                mu.mem_write(ret_ptr, struct.pack("<I", 0))
            return self.disk.handle_ioctl_bbd(mu, in_ptr, in_len, out_ptr, out_len)

        if name == "GetLastError":
            return self.last_error

        if name == "GetCommandLineW":
            return self.CMDLINE_ADDR

        if name == "GetModuleHandleW":
            return 0x10000

        if name == "ExitThread":
            self.exit_code = r0
            return 0

        raise AssertionError(f"Unexpected WinCE API call in CLI test: {name}")


def run_test_pe_and_imports():
    image = EXE_PATH.read_bytes()
    pe = pefile.PE(data=image)
    assert pe.FILE_HEADER.Machine == 0x1C2, f"Bad machine {pe.FILE_HEADER.Machine:#x}"
    assert pe.OPTIONAL_HEADER.Subsystem == 9, f"Bad subsystem {pe.OPTIONAL_HEADER.Subsystem}"
    assert pe.OPTIONAL_HEADER.SectionAlignment == 4096
    assert pe.OPTIONAL_HEADER.FileAlignment == 512
    assert not pe.get_warnings(), f"PE warnings: {pe.get_warnings()}"

    coredll_names = {e["name"] for e in json.loads(COREDLL_EXPORTS_PATH.read_text(encoding="utf-8"))}
    assert len(pe.DIRECTORY_ENTRY_IMPORT) == 1
    assert pe.DIRECTORY_ENTRY_IMPORT[0].dll.lower() == b"coredll.dll"
    imports = [imp.name.decode() for imp in pe.DIRECTORY_ENTRY_IMPORT[0].imports]
    missing = [n for n in imports if n not in coredll_names]
    assert not missing, f"Missing coredll exports: {missing}"
    for tag in (b"DMPW", b"BIPO", b"BRAW"):
        assert tag not in image, f"Forbidden tag {tag!r} present in binary!"
    return f"OK ({len(image)} B, {len(imports)}/{len(imports)} coredll exports matched, 0 forbidden tags)"


def make_base_vfs(movidisk: bytes, stock_cfg: bytes, stock_os: bytes) -> dict[str, bytes]:
    return {
        r"\Windows\moviDisk.dll": movidisk,
        r"\DiskB\AZERA-RESTORE\original-config.bin": stock_cfg,
        r"\DiskB\AZERA-RESTORE\original-os.nb0": stock_os,
    }


def main():
    exe_bytes = EXE_PATH.read_bytes()
    real_movidisk = REAL_MOVIDISK_PATH.read_bytes()
    stock_cfg = REAL_STOCK_CFG_PATH.read_bytes()
    stock_os = REAL_STOCK_OS_PATH.read_bytes()
    stock_logo = REAL_STOCK_LOGO_PATH.read_bytes()

    results = []

    def record(name: str, fn):
        t0 = time.perf_counter()
        detail = fn()
        dt = time.perf_counter() - t0
        results.append((name, True, f"{detail} [{dt:.2f}s]"))
        print(f"PASS  {name}: {detail} [{dt:.2f}s]")

    # ---- Test 0: PE & coredll import verification ----
    record("T0_PE_Header_And_Imports", run_test_pe_and_imports)

    def get_log(h: WinCEHarness) -> str:
        return h.vfs.get(r"\diskb\azeraflasher.log", b"").decode("ascii", errors="replace")

    # ---- Test 1: /verify dry-run passes with ZERO writes ----
    def t1_verify_dry_run():
        disk = SimulatedMoviDisk()
        disk.preload(0x000, b"XLOADER_SENTINEL" * 32)
        disk.preload(0x100, b"EBOOT_SENTINEL!!" * 32)
        disk.preload(0xBFF, stock_cfg)
        disk.preload(0xC00, stock_os[:0x2000])
        vfs = {
            r"\Windows\moviDisk.dll": real_movidisk,
            r"\DiskB\AZERA-FLASH\azera-config.bin": stock_cfg,
            r"\DiskB\AZERA-FLASH\azera-os.nb0": stock_os,
            r"\DiskB\AZERA-FLASH\azera-boot-logo.bmp": stock_logo,
        }
        h = WinCEHarness(exe_bytes, vfs, disk, "/verify")
        rc = h.run()
        assert rc == 0, f"Expected rc=0, got {rc}; log:\n{get_log(h)}"
        assert len(disk.written_sectors) == 0, f"Expected 0 writes, got {len(disk.written_sectors)}"
        assert h.disk_opens == [0x80000000], f"Expected read-only DSK1: open, got {h.disk_opens}"
        log = get_log(h)
        assert "[VERIFY] PASS" in log
        return f"rc=0, 0 writes, DSK1 opened read-only, real 21.9 MiB stock OS + 768 KiB BMP verified"

    record("T1_Verify_DryRun_ZeroWrites", t1_verify_dry_run)

    # ---- Test 2: All negative validation & safety gates refuse cleanly with ZERO writes ----
    def t2_negative_gates():
        cust_cfg, cust_os = build_valid_custom_image(span=0x20000, seed_byte=0x33)
        sub_passed = 0

        # 2a: Bad moviDisk.dll (1 bit flipped) -> FL_ERR_DRIVER_MISMATCH (11), 0 DSK1 opens
        bad_drv = bytearray(real_movidisk)
        bad_drv[12345] ^= 0x01
        disk = SimulatedMoviDisk()
        vfs = make_base_vfs(bytes(bad_drv), stock_cfg, stock_os)
        vfs[r"\DiskB\AZERA-FLASH\azera-config.bin"] = cust_cfg
        vfs[r"\DiskB\AZERA-FLASH\azera-os.nb0"] = cust_os
        h = WinCEHarness(exe_bytes, vfs, disk, "/flash")
        rc = h.run()
        assert rc == 11 and not disk.written_sectors and not h.disk_opens, (rc, disk.written_sectors, h.disk_opens)
        sub_passed += 1

        # 2b: Corrupt GFCB checksum -> FL_ERR_CFG_CHECKSUM (23), 0 writes
        bad_cfg = bytearray(cust_cfg)
        bad_cfg[0] ^= 0x01
        disk = SimulatedMoviDisk()
        vfs = make_base_vfs(real_movidisk, stock_cfg, stock_os)
        vfs[r"\DiskB\AZERA-FLASH\azera-config.bin"] = bytes(bad_cfg)
        vfs[r"\DiskB\AZERA-FLASH\azera-os.nb0"] = cust_os
        rc = WinCEHarness(exe_bytes, vfs, disk, "/flash").run()
        assert rc == 23 and not disk.written_sectors, rc
        sub_passed += 1

        # 2c: Corrupt OS ECEC signature -> FL_ERR_OS_ECEC (33), 0 writes
        bad_os = bytearray(cust_os)
        bad_os[0x40] ^= 0x01
        # Recompute GFCB sums so ONLY ECEC fails!
        n = len(bad_os) // 4
        s0 = sum(struct.unpack(f"<{n}I", bad_os)) & 0xFFFFFFFF
        cfg_c = bytearray(cust_cfg)
        struct.pack_into("<I", cfg_c, 0x58, s0)
        struct.pack_into("<I", cfg_c, 0x00, 0)
        struct.pack_into("<I", cfg_c, 0x00, (-sum(struct.unpack("<128I", cfg_c))) & 0xFFFFFFFF)
        disk = SimulatedMoviDisk()
        vfs = make_base_vfs(real_movidisk, stock_cfg, stock_os)
        vfs[r"\DiskB\AZERA-FLASH\azera-config.bin"] = bytes(cfg_c)
        vfs[r"\DiskB\AZERA-FLASH\azera-os.nb0"] = bytes(bad_os)
        rc = WinCEHarness(exe_bytes, vfs, disk, "/flash").run()
        assert rc == 33 and not disk.written_sectors, rc
        sub_passed += 1

        # 2d: Bad 3-chunk sum -> FL_ERR_OS_SUM_MISMATCH (35), 0 writes
        bad_os2 = bytearray(cust_os)
        bad_os2[0x1000] ^= 0x80
        disk = SimulatedMoviDisk()
        vfs = make_base_vfs(real_movidisk, stock_cfg, stock_os)
        vfs[r"\DiskB\AZERA-FLASH\azera-config.bin"] = cust_cfg
        vfs[r"\DiskB\AZERA-FLASH\azera-os.nb0"] = bytes(bad_os2)
        rc = WinCEHarness(exe_bytes, vfs, disk, "/flash").run()
        assert rc == 35 and not disk.written_sectors, rc
        sub_passed += 1

        # 2e: Oversized OS (> 26 MiB, span = 0x1A00200) -> FL_ERR_CFG_SPAN (25), 0 writes
        big_cfg = bytearray(cust_cfg)
        struct.pack_into("<I", big_cfg, 0x50, 0x1A00200)
        struct.pack_into("<I", big_cfg, 0x00, 0)
        struct.pack_into("<I", big_cfg, 0x00, (-sum(struct.unpack("<128I", big_cfg))) & 0xFFFFFFFF)
        disk = SimulatedMoviDisk()
        vfs = make_base_vfs(real_movidisk, stock_cfg, stock_os)
        vfs[r"\DiskB\AZERA-FLASH\azera-config.bin"] = bytes(big_cfg)
        vfs[r"\DiskB\AZERA-FLASH\azera-os.nb0"] = cust_os
        rc = WinCEHarness(exe_bytes, vfs, disk, "/flash").run()
        assert rc == 25 and not disk.written_sectors, rc
        sub_passed += 1

        # 2f: Oversized boot logo (> 0x11FE00, would overwrite CONF @ 0x17FE00) -> FL_ERR_LOGO_TOO_LARGE (42), 0 writes
        big_logo = build_valid_bmp(0x11FE04)
        disk = SimulatedMoviDisk()
        vfs = make_base_vfs(real_movidisk, stock_cfg, stock_os)
        vfs[r"\DiskB\AZERA-FLASH\azera-config.bin"] = cust_cfg
        vfs[r"\DiskB\AZERA-FLASH\azera-os.nb0"] = cust_os
        vfs[r"\DiskB\AZERA-FLASH\azera-boot-logo.bmp"] = big_logo
        rc = WinCEHarness(exe_bytes, vfs, disk, "/flash").run()
        assert rc == 42 and not disk.written_sectors, rc
        sub_passed += 1

        # 2g: Missing stock backup -> FL_ERR_NO_STOCK_BACKUP (60), 0 writes
        disk = SimulatedMoviDisk()
        vfs = {
            r"\Windows\moviDisk.dll": real_movidisk,
            r"\DiskB\AZERA-FLASH\azera-config.bin": cust_cfg,
            r"\DiskB\AZERA-FLASH\azera-os.nb0": cust_os,
        }
        rc = WinCEHarness(exe_bytes, vfs, disk, "/flash").run()
        assert rc == 60 and not disk.written_sectors, rc
        sub_passed += 1

        return f"all {sub_passed}/7 refusal gates passed with 0 writes (driver/gfcb/ecec/sum/oversize-os/oversize-logo/no-backup)"

    record("T2_Negative_Safety_Gates_ZeroWrites", t2_negative_gates)

    # ---- Test 3: Valid custom flash (KERN + CONF only, and KERN + CONF + LOGO) ----
    def t3_valid_custom_flash():
        cust_cfg, cust_os = build_valid_custom_image(span=0x41234, seed_byte=0x77)
        xldr_sentinel = b"TI_OMAP3530_XLDR" * 32
        eboot_sentinel = b"HYUNDAI_EBOOT!!!" * 32

        # 3a: KERN + CONF only (assert 0x000..0xBFE NEVER touched!)
        disk = SimulatedMoviDisk()
        disk.preload(0x000, xldr_sentinel)
        disk.preload(0x100, eboot_sentinel)
        disk.preload(0xBFF, stock_cfg)
        disk.preload(0xC00, stock_os[:0x2000])
        vfs = make_base_vfs(real_movidisk, stock_cfg, stock_os)
        vfs[r"\DiskB\AZERA-FLASH\azera-config.bin"] = cust_cfg
        vfs[r"\DiskB\AZERA-FLASH\azera-os.nb0"] = cust_os
        h = WinCEHarness(exe_bytes, vfs, disk, "/flash")
        rc = h.run()
        assert rc == 0, f"3a failed rc={rc}\n{get_log(h)}"
        assert not any(s < 0xBFF for s in disk.written_sectors), f"Touched sectors < 0xBFF: {[hex(s) for s in disk.written_sectors if s < 0xBFF]}"
        assert 0xBFF in disk.written_sectors
        assert disk.read_range(0xBFF, 512) == cust_cfg
        assert disk.read_range(0xC00, len(cust_os)) == cust_os
        assert disk.read_range(0x000, 512) == xldr_sentinel
        assert disk.read_range(0x100, 512) == eboot_sentinel
        # Check exact ordering: KERN readback completed BEFORE CONF write init!
        conf_write_idx = next(i for i, ev in enumerate(disk.events) if ev[0] == "WRITE_INIT" and ev[1] == "CONF")
        kern_read_idxs = [i for i, ev in enumerate(disk.events) if ev[0] == "READ_XFER" and ev[1] == 7 and ev[2] >= 0xC00]
        assert kern_read_idxs and max(kern_read_idxs) < conf_write_idx, "CONF written before KERN readback completed!"

        # 3b: KERN + CONF + optional LOGO (assert 0x000..0x2FF X-Loader/EBOOT NEVER touched!)
        cust_logo = build_valid_bmp(0x4320)
        disk2 = SimulatedMoviDisk()
        disk2.preload(0x000, xldr_sentinel)
        disk2.preload(0x100, eboot_sentinel)
        disk2.preload(0xBFF, stock_cfg)
        disk2.preload(0xC00, stock_os[:0x2000])
        vfs2 = make_base_vfs(real_movidisk, stock_cfg, stock_os)
        vfs2[r"\DiskB\AZERA-FLASH\azera-config.bin"] = cust_cfg
        vfs2[r"\DiskB\AZERA-FLASH\azera-os.nb0"] = cust_os
        vfs2[r"\DiskB\AZERA-FLASH\azera-boot-logo.bmp"] = cust_logo
        rc2 = WinCEHarness(exe_bytes, vfs2, disk2, "/flash").run()
        assert rc2 == 0, f"3b failed rc={rc2}"
        assert not any(s < 0x300 for s in disk2.written_sectors), "Touched X-Loader/EBOOT (< 0x300)!"
        assert disk2.read_range(0x300, len(cust_logo)) == cust_logo
        assert disk2.read_range(0xBFF, 512) == cust_cfg
        assert disk2.read_range(0xC00, len(cust_os)) == cust_os
        assert disk2.read_range(0x000, 512) == xldr_sentinel
        assert disk2.read_range(0x100, 512) == eboot_sentinel

        return f"3a (KERN+CONF, 0x000..0xBFE untouched, KERN verified before CONF) & 3b (+LOGO, 0x000..0x2FF untouched) PASS"

    record("T3_Valid_Custom_Flash_AtomicOrder", t3_valid_custom_flash)

    # ---- Test 4: Simulated KERN write corruption -> detected by DMPR -> ABORTS BEFORE CONF ----
    def t4_kern_corruption_aborts_before_conf():
        cust_cfg, cust_os = build_valid_custom_image(span=0x40000, seed_byte=0x99)
        disk = SimulatedMoviDisk(corrupt_write_sector=0xC15)
        disk.preload(0xBFF, stock_cfg)
        disk.preload(0xC00, stock_os[:0x2000])
        vfs = make_base_vfs(real_movidisk, stock_cfg, stock_os)
        vfs[r"\DiskB\AZERA-FLASH\azera-config.bin"] = cust_cfg
        vfs[r"\DiskB\AZERA-FLASH\azera-os.nb0"] = cust_os
        h = WinCEHarness(exe_bytes, vfs, disk, "/flash")
        rc = h.run()
        assert rc == 71, f"Expected FL_ERR_KERN_VERIFY_FAIL (71), got {rc}"
        assert 0xBFF not in disk.written_sectors, "CRITICAL: CONF (0xBFF) was written despite KERN corruption!"
        assert disk.read_range(0xBFF, 512) == stock_cfg, "CONF sector bytes modified!"
        log = h.vfs[r"\diskb\azeraflasher.log"].decode()
        assert "CRITICAL KERN READBACK MISMATCH" in log and "ABORTED BEFORE CONF WRITE" in log
        return "rc=71 (FL_ERR_KERN_VERIFY_FAIL), corruption at sector 0xC15 caught, CONF(0xBFF) untouched!"

    record("T4_Kern_Corruption_Aborts_Before_Conf", t4_kern_corruption_aborts_before_conf)

    # ---- Test 5: /restore writes real 21.9 MiB stock OS + 512 B config byte-for-byte ----
    def t5_stock_restore_real_firmware():
        cust_cfg, cust_os = build_valid_custom_image(span=0x20000, seed_byte=0x11)
        xldr_sentinel = b"TI_OMAP3530_XLDR" * 32
        eboot_sentinel = b"HYUNDAI_EBOOT!!!" * 32
        disk = SimulatedMoviDisk()
        disk.preload(0x000, xldr_sentinel)
        disk.preload(0x100, eboot_sentinel)
        disk.preload(0xBFF, cust_cfg)
        disk.preload(0xC00, cust_os)
        vfs = make_base_vfs(real_movidisk, stock_cfg, stock_os)
        h = WinCEHarness(exe_bytes, vfs, disk, "/restore")
        rc = h.run()
        assert rc == 0, f"Restore failed rc={rc}\n{get_log(h)}"
        assert not any(s < 0xBFF for s in disk.written_sectors), "Restore touched sectors < 0xBFF!"
        restored_cfg = disk.read_range(0xBFF, 512)
        restored_os = disk.read_range(0xC00, len(stock_os))
        assert restored_cfg == stock_cfg, "Restored CONF mismatch!"
        assert restored_os == stock_os, "Restored OS mismatch!"
        assert hashlib.sha256(restored_os).hexdigest() == "3e71b7a72255a7688926314886c76b232c0c39ebaf514cd7c09866d6f996497c"
        assert disk.read_range(0x000, 512) == xldr_sentinel
        assert disk.read_range(0x100, 512) == eboot_sentinel
        return f"rc=0, full {len(stock_os):,} B stock OS + 512 B GFCB restored & DMPR-verified byte-for-byte, 0x000..0xBFE untouched"

    record("T5_Stock_Restore_Real_21_9MiB", t5_stock_restore_real_firmware)

    # ---- Test 6: /backup double-read DMPR dump + backup-verified.chk gate ----
    def t6_backup_and_verified_record_gate():
        orig_cfg, orig_os = build_valid_custom_image(span=0x24000, seed_byte=0x22)
        new_cfg, new_os = build_valid_custom_image(span=0x28000, seed_byte=0x44)
        disk = SimulatedMoviDisk()
        disk.preload(0xBFF, orig_cfg)
        disk.preload(0xC00, orig_os)

        # Step 1: /backup dumps current device CONF+KERN with double-read verification
        vfs = {r"\Windows\moviDisk.dll": real_movidisk}
        h1 = WinCEHarness(exe_bytes, vfs, disk, "/backup")
        rc1 = h1.run()
        assert rc1 == 0, f"/backup failed rc={rc1}"
        assert len(disk.written_sectors) == 0, "/backup wrote to disk!"
        assert bytes(h1.vfs[r"\diskb\azera-restore\original-config.bin"]) == orig_cfg
        assert bytes(h1.vfs[r"\diskb\azera-restore\original-os.nb0"]) == orig_os
        assert r"\diskb\azera-restore\backup-verified.chk" in h1.vfs

        # Step 2: /flash using that freshly dumped backup passes Mandatory Stock Backup Gate!
        vfs2 = dict(h1.vfs)
        vfs2[r"\diskb\azera-flash\azera-config.bin"] = bytearray(new_cfg)
        vfs2[r"\diskb\azera-flash\azera-os.nb0"] = bytearray(new_os)
        h2 = WinCEHarness(exe_bytes, vfs2, disk, "/flash")
        rc2 = h2.run()
        assert rc2 == 0, f"/flash after /backup failed rc={rc2}"
        assert disk.read_range(0xBFF, 512) == new_cfg
        assert disk.read_range(0xC00, len(new_os)) == new_os
        return "double-read /backup (0 writes) created backup-verified.chk -> subsequent /flash passed gate & verified"

    record("T6_DoubleRead_Backup_And_Gate", t6_backup_and_verified_record_gate)

    # ---- Test 7: Valid Ed25519 signed .azfw bundle passes /verify-sig and /flash-bundle ----
    DEV_TEST_SEED = hashlib.sha256(b"AzeraFlasher-DevTest-Ed25519-Key-v1").digest()
    DEV_TEST_PUB = sign_firmware.ed25519_publickey(DEV_TEST_SEED)

    def t7_ed25519_signed_bundle_valid():
        sign_firmware.ed25519_selftest_rfc8032()
        hdr_pub = sign_firmware.parse_pubkey_header(HERE / "azfw_pubkey.h")
        assert hdr_pub == DEV_TEST_PUB, "azfw_pubkey.h does not match DEV_TEST_SEED!"

        cust_cfg, cust_os = build_valid_custom_image(span=0x31234, seed_byte=0xA1)
        cust_logo = build_valid_bmp(0x3420)
        bundle_with_logo = sign_firmware.build_azfw_bundle(cust_cfg, cust_os, DEV_TEST_SEED, logo_bytes=cust_logo)
        sign_firmware.verify_azfw_bundle_bytes(bundle_with_logo, DEV_TEST_PUB)

        # 7a: /verify-sig passes with rc=0, 0 disk opens, 0 writes
        disk0 = SimulatedMoviDisk()
        vfs0 = {r"\DiskB\AZERA-FLASH\update.azfw": bundle_with_logo}
        h0 = WinCEHarness(exe_bytes, vfs0, disk0, r"/verify-sig \DiskB\AZERA-FLASH\update.azfw")
        rc0 = h0.run()
        assert rc0 == 0, f"/verify-sig failed rc={rc0}\n{get_log(h0)}"
        assert len(h0.disk_opens) == 0, f"/verify-sig opened DSK1: {h0.disk_opens}"
        assert len(disk0.written_sectors) == 0, "/verify-sig wrote to disk!"
        log0 = get_log(h0)
        assert "[BUNDLE] PASS: Ed25519 signature verified." in log0
        assert "[VERIFY-SIG] PASS" in log0

        # 7b: /flash-bundle with logo flashes KERN -> verify -> CONF -> verify -> LOGO -> verify
        xldr_sentinel = b"TI_OMAP3530_XLDR" * 32
        eboot_sentinel = b"HYUNDAI_EBOOT!!!" * 32
        disk1 = SimulatedMoviDisk()
        disk1.preload(0x000, xldr_sentinel)
        disk1.preload(0x100, eboot_sentinel)
        disk1.preload(0xBFF, stock_cfg)
        disk1.preload(0xC00, stock_os[:0x2000])
        vfs1 = make_base_vfs(real_movidisk, stock_cfg, stock_os)
        vfs1[r"\DiskB\AZERA-FLASH\update.azfw"] = bundle_with_logo
        h1 = WinCEHarness(exe_bytes, vfs1, disk1, r"/flash-bundle \DiskB\AZERA-FLASH\update.azfw")
        rc1 = h1.run()
        assert rc1 == 0, f"/flash-bundle failed rc={rc1}\n{get_log(h1)}"
        assert not any(s < 0x300 for s in disk1.written_sectors), "Touched X-Loader/EBOOT (< 0x300)!"
        assert disk1.read_range(0x000, 512) == xldr_sentinel
        assert disk1.read_range(0x100, 512) == eboot_sentinel
        assert disk1.read_range(0x300, len(cust_logo)) == cust_logo
        assert disk1.read_range(0xBFF, 512) == cust_cfg
        assert disk1.read_range(0xC00, len(cust_os)) == cust_os
        conf_write_idx = next(i for i, ev in enumerate(disk1.events) if ev[0] == "WRITE_INIT" and ev[1] == "CONF")
        kern_read_idxs = [i for i, ev in enumerate(disk1.events) if ev[0] == "READ_XFER" and ev[1] == 7 and ev[2] >= 0xC00]
        assert kern_read_idxs and max(kern_read_idxs) < conf_write_idx, "CONF written before KERN readback!"
        assert "[FLASH-BUNDLE] COMPLETE" in get_log(h1)

        # 7c: /flash-bundle without logo leaves 0x000..0xBFE completely untouched
        cust_cfg2, cust_os2 = build_valid_custom_image(span=0x22000, seed_byte=0xB2)
        bundle_no_logo = sign_firmware.build_azfw_bundle(cust_cfg2, cust_os2, DEV_TEST_SEED)
        disk2 = SimulatedMoviDisk()
        disk2.preload(0x000, xldr_sentinel)
        disk2.preload(0x100, eboot_sentinel)
        disk2.preload(0xBFF, stock_cfg)
        disk2.preload(0xC00, stock_os[:0x2000])
        vfs2 = make_base_vfs(real_movidisk, stock_cfg, stock_os)
        vfs2[r"\DiskB\AZERA-FLASH\nologo.azfw"] = bundle_no_logo
        h2 = WinCEHarness(exe_bytes, vfs2, disk2, r"/flash-bundle \DiskB\AZERA-FLASH\nologo.azfw")
        rc2 = h2.run()
        assert rc2 == 0, f"/flash-bundle (no logo) failed rc={rc2}\n{get_log(h2)}"
        assert not any(s < 0xBFF for s in disk2.written_sectors), "No-logo bundle touched sectors < 0xBFF!"
        assert disk2.read_range(0xBFF, 512) == cust_cfg2
        assert disk2.read_range(0xC00, len(cust_os2)) == cust_os2

        return "/verify-sig (rc=0, 0 disk opens, 0 writes) & /flash-bundle (with & without logo, rc=0, readback verified)"

    record("T7_Ed25519_Signed_Bundle_Valid", t7_ed25519_signed_bundle_valid)

    # ---- Test 8: Invalid / tampered / wrong-key .azfw bundles refused with 0 disk opens & 0 writes ----
    def t8_ed25519_invalid_rejected():
        cust_cfg, cust_os = build_valid_custom_image(span=0x20000, seed_byte=0xC3)
        good_bundle = sign_firmware.build_azfw_bundle(cust_cfg, cust_os, DEV_TEST_SEED)
        other_seed = hashlib.sha256(b"AzeraFlasher-WrongKey-Ed25519-v1").digest()

        # 8a: Modified OS payload byte -> FL_ERR_BUNDLE_SIG_INVALID (93)
        bad_os_payload = bytearray(good_bundle)
        bad_os_payload[64 + 512 + 0x1234] ^= 0x01

        # 8b: Modified config payload byte -> FL_ERR_BUNDLE_SIG_INVALID (93)
        bad_cfg_payload = bytearray(good_bundle)
        bad_cfg_payload[64 + 0x10] ^= 0x80

        # 8c: Modified signature byte -> FL_ERR_BUNDLE_SIG_INVALID (93)
        bad_sig = bytearray(good_bundle)
        bad_sig[-17] ^= 0x04

        # 8d: Signed with different key (wrong key_fp) -> FL_ERR_BUNDLE_KEY_MISMATCH (92)
        wrong_key_bundle = sign_firmware.build_azfw_bundle(cust_cfg, cust_os, other_seed)

        # 8e: Signed with different key but spoofed embedded key_fp -> FL_ERR_BUNDLE_SIG_INVALID (93)
        spoofed_fp_bundle = sign_firmware.build_azfw_bundle(
            cust_cfg, cust_os, other_seed,
            key_fp_override=sign_firmware.key_fingerprint(DEV_TEST_PUB),
        )

        cases = [
            ("tampered-os-byte", bytes(bad_os_payload), 93),
            ("tampered-cfg-byte", bytes(bad_cfg_payload), 93),
            ("tampered-sig-byte", bytes(bad_sig), 93),
            ("mismatched-key-fp", wrong_key_bundle, 92),
            ("mismatched-key-spoofed-fp", spoofed_fp_bundle, 93),
        ]

        checks = 0
        for label, blob, expected_rc in cases:
            for mode_flag in ("/verify-sig", "/flash-bundle"):
                disk = SimulatedMoviDisk()
                vfs = make_base_vfs(real_movidisk, stock_cfg, stock_os)
                vfs[r"\DiskB\AZERA-FLASH\bad.azfw"] = blob
                h = WinCEHarness(exe_bytes, vfs, disk, f"{mode_flag} \\DiskB\\AZERA-FLASH\\bad.azfw")
                rc = h.run()
                assert rc == expected_rc, (
                    f"{label} ({mode_flag}): expected rc={expected_rc}, got {rc}\n{get_log(h)}"
                )
                assert len(h.disk_opens) == 0, f"{label} ({mode_flag}): opened DSK1: {h.disk_opens}"
                assert len(disk.written_sectors) == 0, f"{label} ({mode_flag}): wrote to disk!"
                checks += 1

        return f"all {checks}/10 invalid-bundle checks (5 failure modes x /verify-sig & /flash-bundle) refused with 0 disk opens & 0 writes"

    record("T8_Ed25519_Invalid_Rejected", t8_ed25519_invalid_rejected)

    print(f"\nSUMMARY: {len(results)}/{len(results)} test groups PASSED.")


if __name__ == "__main__":
    main()
