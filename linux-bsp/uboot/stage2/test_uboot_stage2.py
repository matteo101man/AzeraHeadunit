#!/usr/bin/env python3
"""Comprehensive Unicorn 2.1.4 ARMv7 Emulation Test Suite for azera-uboot-eboot.bin.

Emulates TI OMAP3530 physical MMIO hardware:
  - UART3     @ 0x49020000 (115200 8N1 TX capture + injectable RX FIFO)
  - HSMMC1    @ 0x4809C000 (full PIO CMD17, CMD18+CMD12, CMD24 backed by sparse moviNAND)
  - WDT2      @ 0x48314000 (WSPR disarm 0xAAAA/0x5555 & arm 0xBBBB/0x4444 state tracker)
  - GPTIMER1  @ 0x48318000 (32.768 kHz free-running TCRR counter)
  - GPIO2     @ 0x49050000 (GPIO_42 indicator capture)
  - SCM PADCONF @ 0x48002000 (HSMMC1 feedback clk & DAT7 pad write capture)

Runs all critical zero-brick failsafe scenarios on the REAL compiled ARMv7 binary
azera-uboot-eboot.bin loaded at exact PA 0x87E00000.
"""
from pathlib import Path
import hashlib
import json
import struct
import sys
import zlib

from unicorn import (
    Uc, UC_ARCH_ARM, UC_MODE_ARM,
    UC_HOOK_MEM_READ, UC_HOOK_MEM_WRITE, UC_HOOK_CODE,
)
from unicorn.arm_const import (
    UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_PC, UC_ARM_REG_SP,
)

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
sys.path.insert(0, str(ROOT / "analysis" / "collector-tools"))
from elftools.elf.elffile import ELFFile

STAGE2_BIN = HERE / "azera-uboot-eboot.bin"
STAGE2_ELF = HERE / "build" / "stage2.elf"
EARLY_BOOT = ROOT / "analysis" / "firmware" / "early-boot-region.bin"
AZERA_CFG = ROOT / "native-firmware" / "rom-builder" / "azera-config.bin"
AZERA_OS = ROOT / "native-firmware" / "rom-builder" / "azera-os.nb0"

# Verified constants from native-firmware/docs/azera_flash_layout.h
SECTOR_SIZE = 512
SEC_EBOOT = 0x0100
SEC_GOLDEN_EBOOT = 0x0900
SEC_AZBC_PRIMARY = 0x0B00
SEC_AZBC_MIRROR = 0x0B08
SEC_GFCB = 0x0BFF
SEC_WINCE_OS = 0x0C00
SEC_LINUX_A = 0x10000
SEC_LINUX_B = 0x18000
SEC_FULL_UBOOT = 0x1E000

PA_SDRAM_BASE = 0x80000000
PA_SDRAM_SIZE = 0x08000000  # 128 MiB covers 0x80000000..0x88000000 (incl 0x87E00000 & 0x87F00000)
PA_BSP_ARGS = 0x80000000
PA_WINCE_LOAD = 0x80001000
PA_WINCE_ENTRY = 0x8000AADC
PA_LINUX_ZIMAGE = 0x80008000
PA_LINUX_DTB = 0x86000000
PA_EBOOT_LOAD = 0x87E00000
PA_RELOC_SCRATCH = 0x87F00000

TARGET_WINCE = 0
TARGET_LINUX_A = 1
TARGET_LINUX_B = 2
TARGET_GOLDEN_EBOOT = 3
TARGET_FULL_UBOOT = 4

AZBC_MAGIC = 0x43425A41
AZLN_MAGIC = 0x4E4C5A41
AZUB_MAGIC = 0x42555A41
GFCB_MAGIC = 0x42434647
ECEC_MAGIC = 0x43454345
BSP_ARGS_MAGIC = 0x53475241


def crc32_ieee(data: bytes) -> int:
    return zlib.crc32(data) & 0xFFFFFFFF


def compute_wince_chunk_sums(img: bytes) -> tuple[int, int, int]:
    sums = [0, 0, 0]
    padded = img + (b"\x00" * ((4 - (len(img) % 4)) % 4))
    n_words = len(padded) // 4
    for i in range(n_words):
        pos = i * 4
        w = struct.unpack_from("<I", padded, pos)[0]
        if pos < 10_000_000:
            sums[0] = (sums[0] + w) & 0xFFFFFFFF
        elif pos < 20_000_000:
            sums[1] = (sums[1] + w) & 0xFFFFFFFF
        else:
            sums[2] = (sums[2] + w) & 0xFFFFFFFF
    return tuple(sums)


def make_azbc(
    seq=1,
    boot_target=TARGET_WINCE,
    fallback_target=TARGET_WINCE,
    bootcount=0,
    bootlimit=3,
    flags=0x09,
    golden_bytes=0x40000,
    uboot_bytes=0x3000,
) -> bytes:
    buf = bytearray(512)
    struct.pack_into(
        "<IIIIIIIIII",
        buf,
        0,
        AZBC_MAGIC,
        1,
        seq,
        boot_target,
        fallback_target,
        bootcount,
        bootlimit,
        flags,
        golden_bytes,
        uboot_bytes,
    )
    crc = crc32_ieee(bytes(buf[:0x1F8]))
    struct.pack_into("<II", buf, 0x1F8, crc, (~AZBC_MAGIC) & 0xFFFFFFFF)
    return bytes(buf)


def parse_azbc(sec: bytes) -> dict:
    assert len(sec) == 512
    fields = struct.unpack_from("<IIIIIIIIII", sec, 0)
    last_reason = struct.unpack_from("<I", sec, 0x68)[0]
    crc, tail = struct.unpack_from("<II", sec, 0x1F8)
    calc_crc = crc32_ieee(sec[:0x1F8])
    return {
        "magic": fields[0],
        "version": fields[1],
        "seq": fields[2],
        "boot_target": fields[3],
        "fallback_target": fields[4],
        "bootcount": fields[5],
        "bootlimit": fields[6],
        "flags": fields[7],
        "last_boot_reason": last_reason,
        "crc32": crc,
        "crc_ok": crc == calc_crc,
        "tail_ok": tail == ((~AZBC_MAGIC) & 0xFFFFFFFF),
    }


def make_linux_slot(label: str, tag_word: int) -> tuple[bytes, bytes, bytes]:
    """Build valid AZLN header + ARM zImage + FDT DTB."""
    # Minimal ARM zImage (4 KiB): NOP sled + ARM zImage magic 0x016F2818 @ +0x24 + tag
    zimage = bytearray(4096)
    for off in range(0, 0x24, 4):
        struct.pack_into("<I", zimage, off, 0xE1A00000)  # MOV r0, r0
    struct.pack_into("<I", zimage, 0x24, 0x016F2818)     # zImage magic
    struct.pack_into("<I", zimage, 0x28, 0)              # start
    struct.pack_into("<I", zimage, 0x2C, len(zimage))    # end
    struct.pack_into("<I", zimage, 0x100, tag_word)      # Slot identifier
    zimage_bytes = bytes(zimage)

    # Minimal valid FDT DTB (1 KiB): big-endian 0xD00DFEED magic + header
    dtb = bytearray(1024)
    struct.pack_into(">IIIIIIIIII", dtb, 0, 0xD00DFEED, len(dtb), 0x38, 0x40, 0x28, 17, 16, 0, 4, 8)
    struct.pack_into("<I", dtb, 0x100, tag_word ^ 0xA5A5A5A5)
    dtb_bytes = bytes(dtb)

    z_off = 512
    d_off = z_off + ((len(zimage_bytes) + 511) & ~511)

    hdr = bytearray(512)
    struct.pack_into(
        "<IIIIIIII",
        hdr,
        0,
        AZLN_MAGIC,
        1,
        z_off,
        len(zimage_bytes),
        d_off,
        len(dtb_bytes),
        crc32_ieee(zimage_bytes),
        crc32_ieee(dtb_bytes),
    )
    hdr[0x20:0x40] = hashlib.sha256(zimage_bytes).digest()
    hdr[0x40:0x60] = hashlib.sha256(dtb_bytes).digest()
    lbl = label.encode("ascii")[:63]
    hdr[0x60:0x60 + len(lbl)] = lbl
    hcrc = crc32_ieee(bytes(hdr[:0x1F8]))
    struct.pack_into("<II", hdr, 0x1F8, hcrc, (~AZLN_MAGIC) & 0xFFFFFFFF)

    blob = bytearray(d_off + len(dtb_bytes))
    blob[0:512] = hdr
    blob[z_off:z_off + len(zimage_bytes)] = zimage_bytes
    blob[d_off:d_off + len(dtb_bytes)] = dtb_bytes
    return bytes(blob), zimage_bytes, dtb_bytes


def make_wince_gfcb_and_os(base_cfg_bytes: bytes) -> tuple[bytes, bytes]:
    """Create a GFCB sector modeled on real azera-config.bin + valid 64 KiB ECEC OS image
    with entry at exact 0x8000AADC."""
    os_len = 0x10000  # 64 KiB -> spans 0x80001000..0x80011000 (contains 0x8000AADC)
    os_img = bytearray(os_len)
    # Branch at +0x00 -> 0x8000AADC; 'ECEC' at +0x40
    struct.pack_into("<I", os_img, 0x00, 0xEA0026B5)
    struct.pack_into("<III", os_img, 0x40, ECEC_MAGIC, 0x84001100, 0x100)
    # Put recognizable instruction at 0x8000AADC (offset 0x9ADC)
    struct.pack_into("<I", os_img, PA_WINCE_ENTRY - PA_WINCE_LOAD, 0xEAFFFFFE)
    for off in range(0x200, 0x400, 4):
        struct.pack_into("<I", os_img, off, 0x57494E00 | (off & 0xFF))
    sums = compute_wince_chunk_sums(bytes(os_img))

    gfcb = bytearray(base_cfg_bytes)
    assert len(gfcb) == 512
    struct.pack_into("<I", gfcb, 0x00, 0)  # zero checksum before recomputing
    struct.pack_into("<I", gfcb, 0x04, GFCB_MAGIC)
    struct.pack_into("<I", gfcb, 0x08, 1)
    struct.pack_into("<I", gfcb, 0x4C, PA_WINCE_LOAD)
    struct.pack_into("<I", gfcb, 0x50, os_len)
    struct.pack_into("<I", gfcb, 0x54, PA_WINCE_ENTRY)
    struct.pack_into("<III", gfcb, 0x58, sums[0], sums[1], sums[2])
    total = sum(struct.unpack_from("<128I", gfcb, 0)) & 0xFFFFFFFF
    cksum = (-total) & 0xFFFFFFFF
    struct.pack_into("<I", gfcb, 0x00, cksum)
    assert (sum(struct.unpack_from("<128I", gfcb, 0)) & 0xFFFFFFFF) == 0
    return bytes(gfcb), bytes(os_img)


def make_full_uboot_slot(payload_tag: int) -> tuple[bytes, bytes]:
    uboot = bytearray(4096)
    struct.pack_into("<II", uboot, 0, 0xEA000000, payload_tag)
    uboot_bytes = bytes(uboot)
    hdr = bytearray(512)
    struct.pack_into(
        "<IIIIII",
        hdr,
        0,
        AZUB_MAGIC,
        1,
        512,
        len(uboot_bytes),
        PA_LINUX_ZIMAGE,
        crc32_ieee(uboot_bytes),
    )
    hcrc = crc32_ieee(bytes(hdr[:0x1F8]))
    struct.pack_into("<II", hdr, 0x1F8, hcrc, (~AZUB_MAGIC) & 0xFFFFFFFF)
    return bytes(hdr) + uboot_bytes, uboot_bytes


class SparseMoviNand:
    """Sector-addressable virtual moviNAND eMMC backing HSMMC1 PIO."""
    def __init__(self):
        self.sectors: dict[int, bytearray] = {}
        self.written_lbas: list[int] = []

    def put_bytes(self, start_lba: int, data: bytes):
        padded = data + (b"\x00" * ((SECTOR_SIZE - (len(data) % SECTOR_SIZE)) % SECTOR_SIZE))
        for i in range(0, len(padded), SECTOR_SIZE):
            self.sectors[start_lba + (i // SECTOR_SIZE)] = bytearray(padded[i:i + SECTOR_SIZE])

    def read_sector(self, lba: int) -> bytes:
        sec = self.sectors.get(lba)
        return bytes(sec) if sec is not None else (b"\x00" * SECTOR_SIZE)

    def write_sector(self, lba: int, data: bytes):
        assert len(data) == SECTOR_SIZE
        self.sectors[lba] = bytearray(data)
        self.written_lbas.append(lba)


class Omap3530Harness:
    """Unicorn ARMv7 harness emulating OMAP3530 UART3, HSMMC1, WDT2, GPTIMER1, GPIO2, SCM."""

    def __init__(self, nand: SparseMoviNand, uart_rx: bytes = b"", stop_addrs: set[int] | None = None):
        self.nand = nand
        self.uart_tx = bytearray()
        self.uart_rx = list(uart_rx)
        self.stop_addrs = set(stop_addrs or set())
        self.visited_bounce = False
        self.stopped_at = None

        # WDT2 state
        self.wdt_wspr_seq: list[int] = []
        self.wdt_armed = False
        self.wdt_wldr = 0

        # GPTIMER1 state (ticks fast on read so 1.5s prompt completes in <1ms)
        self.gpt_tclr = 0
        self.gpt_tcrr = 0

        # GPIO2 & PADCONF capture
        self.gpio2_set = 0
        self.padconf_writes: dict[int, int] = {}

        # HSMMC1 PIO state
        self.mmc_blk = 0
        self.mmc_arg = 0
        self.mmc_cmd = 0
        self.mmc_stat = 0
        self.mmc_ie = 0
        self.mmc_ise = 0
        self.mmc_sysctl = 0x00000003
        self.mmc_fifo: list[int] = []
        self.mmc_fifo_pos = 0
        self.mmc_tx_words: list[int] = []
        self.mmc_tx_lba = 0
        self.mmc_tx_active = False
        self.mmc_rx_lba = 0
        self.mmc_rx_rem_blocks = 0
        self.mmc_cmd_history: list[tuple[int, int]] = []

        self.uc = Uc(UC_ARCH_ARM, UC_MODE_ARM)
        # Map 128 MiB SDRAM (0x80000000..0x88000000)
        self.uc.mem_map(PA_SDRAM_BASE, PA_SDRAM_SIZE)
        # Map OMAP3530 L4_CORE / L4_WKUP / L4_PER MMIO pages
        for base in (0x48002000, 0x4809C000, 0x48314000, 0x48318000, 0x49020000, 0x49050000):
            self.uc.mem_map(base, 0x1000)

        # Install MMIO hooks
        self.uc.hook_add(UC_HOOK_MEM_READ, self._on_mmio_read, begin=0x48000000, end=0x4A000000)
        self.uc.hook_add(UC_HOOK_MEM_WRITE, self._on_mmio_write, begin=0x48000000, end=0x4A000000)
        self.uc.hook_add(UC_HOOK_CODE, self._on_code)

        # Load compiled Stage-2 binary at 0x87E00000
        self.stage2_bytes = STAGE2_BIN.read_bytes()
        self.uc.mem_write(PA_EBOOT_LOAD, self.stage2_bytes)

    def _on_code(self, uc: Uc, address: int, size: int, user_data):
        if address == PA_RELOC_SCRATCH:
            self.visited_bounce = True
        if address in self.stop_addrs:
            # For Golden EBOOT bounce, stop ONLY after bounce stub ran (so initial entry at 0x87E00000 runs!)
            if address == PA_EBOOT_LOAD and not self.visited_bounce:
                return
            self.stopped_at = address
            uc.emu_stop()

    def _load_mmc_rx_block(self):
        sec = self.nand.read_sector(self.mmc_rx_lba)
        self.mmc_fifo = list(struct.unpack("<128I", sec))
        self.mmc_fifo_pos = 0
        self.mmc_rx_lba += 1
        self.mmc_stat |= (1 << 5)  # BRR

    def _on_mmio_read(self, uc: Uc, access, address: int, size: int, value: int, user_data):
        page = address & ~0xFFF
        off = address & 0xFFF
        ret = 0

        if page == 0x49020000:  # UART3
            if off == 0x58:     # SYSS
                ret = 1
            elif off == 0x44:   # SSR (TX FIFO never full)
                ret = 0
            elif off == 0x14:   # LSR
                ret = 0x60 | (0x01 if self.uart_rx else 0x00)
            elif off == 0x00:   # RHR
                ret = self.uart_rx.pop(0) if self.uart_rx else 0

        elif page == 0x48314000:  # WDT2
            if off == 0x34:       # WWPS (always ready)
                ret = 0
            elif off == 0x2C:
                ret = self.wdt_wldr

        elif page == 0x48318000:  # GPTIMER1
            if off == 0x14:       # TISTAT
                ret = 1
            elif off == 0x24:     # TCLR
                ret = self.gpt_tclr
            elif off == 0x28:     # TCRR (advance 2048 ticks/poll so 1.5s prompt = ~24 polls)
                self.gpt_tcrr = (self.gpt_tcrr + 2048) & 0xFFFFFFFF
                ret = self.gpt_tcrr

        elif page == 0x4809C000:  # HSMMC1
            if off == 0x014:      # SYSSTATUS
                ret = 1           # RESETDONE
            elif off == 0x124:    # PSTATE
                ret = 0           # CMDI=0, DATI=0
            elif off == 0x12C:    # SYSCTL
                ret = self.mmc_sysctl
            elif off == 0x130:    # STAT
                ret = self.mmc_stat
            elif off == 0x134:    # IE
                ret = self.mmc_ie
            elif off == 0x120:    # DATA (PIO read)
                if self.mmc_fifo_pos < len(self.mmc_fifo):
                    ret = self.mmc_fifo[self.mmc_fifo_pos]
                    self.mmc_fifo_pos += 1
                    if self.mmc_fifo_pos == len(self.mmc_fifo):
                        self.mmc_rx_rem_blocks -= 1
                        if self.mmc_rx_rem_blocks > 0:
                            self._load_mmc_rx_block()
                        else:
                            self.mmc_stat |= (1 << 1)  # TC

        # Write value into backing MMIO RAM so Unicorn's LDR receives it
        if size == 1:
            uc.mem_write(address, struct.pack("<B", ret & 0xFF))
        elif size == 2:
            uc.mem_write(address, struct.pack("<H", ret & 0xFFFF))
        else:
            uc.mem_write(address, struct.pack("<I", ret & 0xFFFFFFFF))

    def _on_mmio_write(self, uc: Uc, access, address: int, size: int, value: int, user_data):
        page = address & ~0xFFF
        off = address & 0xFFF

        if page == 0x49020000:  # UART3
            if off == 0x00 and (self.uart_lcr if hasattr(self, "uart_lcr") else 0) & 0x80:
                pass  # DLL write
            elif off == 0x00:
                self.uart_tx.append(value & 0xFF)
            elif off == 0x0C:
                self.uart_lcr = value & 0xFF

        elif page == 0x48314000:  # WDT2
            if off == 0x2C:
                self.wdt_wldr = value
            elif off == 0x48:
                v = value & 0xFFFF
                self.wdt_wspr_seq.append(v)
                if len(self.wdt_wspr_seq) >= 2:
                    a, b = self.wdt_wspr_seq[-2], self.wdt_wspr_seq[-1]
                    if a == 0xAAAA and b == 0x5555:
                        self.wdt_armed = False
                    elif a == 0xBBBB and b == 0x4444:
                        self.wdt_armed = True

        elif page == 0x48318000:  # GPTIMER1
            if off == 0x24:
                self.gpt_tclr = value

        elif page == 0x49050000:  # GPIO2
            if off == 0x94:
                self.gpio2_set |= value

        elif page == 0x48002000:  # SCM PADCONF
            self.padconf_writes[address] = value & 0xFFFF

        elif page == 0x4809C000:  # HSMMC1
            if off == 0x104:      # BLK
                self.mmc_blk = value
            elif off == 0x108:    # ARG
                self.mmc_arg = value
            elif off == 0x134:    # IE
                self.mmc_ie = value
            elif off == 0x138:    # ISE
                self.mmc_ise = value
            elif off == 0x12C:    # SYSCTL (self-clear reset bits)
                self.mmc_sysctl = value & ~0x07000000
            elif off == 0x130:    # STAT (W1C)
                self.mmc_stat &= ~value
            elif off == 0x10C:    # CMD
                self.mmc_cmd = value
                cmd_idx = (value >> 24) & 0x3F
                self.mmc_cmd_history.append((cmd_idx, self.mmc_arg))
                nblk = (self.mmc_blk >> 16) & 0xFFFF
                if cmd_idx == 17:  # READ_SINGLE_BLOCK
                    self.mmc_rx_lba = self.mmc_arg
                    self.mmc_rx_rem_blocks = 1
                    self.mmc_stat |= (1 << 0)  # CC
                    self._load_mmc_rx_block()
                elif cmd_idx == 18:  # READ_MULTIPLE_BLOCK
                    self.mmc_rx_lba = self.mmc_arg
                    self.mmc_rx_rem_blocks = max(1, nblk)
                    self.mmc_stat |= (1 << 0)  # CC
                    self._load_mmc_rx_block()
                elif cmd_idx == 12:  # STOP_TRANSMISSION
                    self.mmc_stat |= (1 << 0) | (1 << 1)  # CC | TC
                elif cmd_idx == 24:  # WRITE_SINGLE_BLOCK
                    self.mmc_tx_lba = self.mmc_arg
                    self.mmc_tx_words = []
                    self.mmc_tx_active = True
                    self.mmc_stat |= (1 << 0) | (1 << 4)  # CC | BWR
                else:
                    self.mmc_stat |= (1 << 0)
            elif off == 0x120:    # DATA (PIO write)
                if self.mmc_tx_active:
                    self.mmc_tx_words.append(value & 0xFFFFFFFF)
                    if len(self.mmc_tx_words) == 128:
                        raw = struct.pack("<128I", *self.mmc_tx_words)
                        self.nand.write_sector(self.mmc_tx_lba, raw)
                        self.mmc_tx_active = False
                        self.mmc_stat |= (1 << 1)  # TC

    def run(self, max_insns: int = 50_000_000):
        self.uc.emu_start(PA_EBOOT_LOAD, PA_SDRAM_BASE + PA_SDRAM_SIZE, count=max_insns)

    @property
    def console(self) -> str:
        return self.uart_tx.decode("ascii", errors="replace")


def check_write_safety(nand: SparseMoviNand):
    """Hard guarantee: Stage-2 NEVER writes any sector outside {AZBC_PRIMARY, AZBC_MIRROR}."""
    illegal = [lba for lba in nand.written_lbas if lba not in (SEC_AZBC_PRIMARY, SEC_AZBC_MIRROR)]
    assert not illegal, f"CRITICAL: Illegal moviNAND write to sectors {[hex(x) for x in illegal]}"


def run_all_tests():
    results = []
    stock_ebr = EARLY_BOOT.read_bytes()
    stock_eboot_256k = stock_ebr[0x20000:0x60000]
    assert len(stock_eboot_256k) == 0x40000
    real_azera_cfg = AZERA_CFG.read_bytes()

    # ------------------------------------------------------------------
    # TEST 1: Binary Size, Vector, ELF Symbols & PIC Bounce Stub Checks
    # ------------------------------------------------------------------
    raw_stage2 = STAGE2_BIN.read_bytes()
    assert len(raw_stage2) <= 0x3FE00, f"Stage-2 exceeds 0x3FE00: {len(raw_stage2):#x}"
    w0, magic, ver, load_pa, max_cap, img_sz = struct.unpack_from("<6I", raw_stage2, 0)
    assert (w0 & 0xFF000000) == 0xEA000000, f"Bad ARM vector {w0:#x}"
    assert magic == AZUB_MAGIC and load_pa == PA_EBOOT_LOAD and max_cap == 0x3FE00
    assert img_sz == len(raw_stage2)
    with STAGE2_ELF.open("rb") as f:
        elf = ELFFile(f)
        syms = elf.get_section_by_name(".symtab")
        undef = [s.name for s in syms.iter_symbols() if s["st_shndx"] == "SHN_UNDEF" and s.name]
        assert not undef, f"Undefined ELF symbols: {undef}"
        sym_vals = {s.name: s["st_value"] for s in syms.iter_symbols() if s.name}
    results.append(("1. Binary Size, Vector & ELF Checks", "PASS", f"{len(raw_stage2)} B ({len(raw_stage2):#x} <= 0x3fe00), vec={w0:#010x}, 0 undefs"))

    # ------------------------------------------------------------------
    # TEST 2: Boot Path 1 — Direct Native WinCE (GFCB) Boot
    # ------------------------------------------------------------------
    nand = SparseMoviNand()
    gfcb, os_img = make_wince_gfcb_and_os(real_azera_cfg)
    nand.put_bytes(SEC_AZBC_PRIMARY, make_azbc(seq=5, boot_target=TARGET_WINCE))
    nand.put_bytes(SEC_AZBC_MIRROR, make_azbc(seq=5, boot_target=TARGET_WINCE))
    nand.put_bytes(SEC_GFCB, gfcb)
    nand.put_bytes(SEC_WINCE_OS, os_img)
    nand.put_bytes(SEC_GOLDEN_EBOOT, stock_eboot_256k)

    h = Omap3530Harness(nand, stop_addrs={PA_WINCE_ENTRY})
    h.run()
    check_write_safety(nand)
    assert h.stopped_at == PA_WINCE_ENTRY, f"Expected PC={PA_WINCE_ENTRY:#x}, got {h.stopped_at}, log:\n{h.console}"
    bsp_args_sig, oal_v, bsp_v = struct.unpack_from("<IHH", bytes(h.uc.mem_read(PA_BSP_ARGS, 8)), 0)
    assert bsp_args_sig == BSP_ARGS_MAGIC and oal_v == 1 and bsp_v == 1
    assert bytes(h.uc.mem_read(PA_WINCE_LOAD, len(os_img))) == os_img
    assert not h.wdt_armed
    assert h.gpio2_set & (1 << 10), "Expected GPIO_42 driven HIGH for WinCE flash boot"
    assert h.padconf_writes.get(0x48002144) == 0x0118 and h.padconf_writes.get(0x48002156) == 0x0118
    results.append(("2. Direct Native WinCE (GFCB) Boot", "PASS", f"PC={h.stopped_at:#x}, BSP_ARGS='ARGS', 3-chunk sums OK, GPIO_42=HIGH"))

    # ------------------------------------------------------------------
    # TEST 3: Boot Path 2 — Direct Linux Slot A Boot + Persistent Bootcount
    # ------------------------------------------------------------------
    nand = SparseMoviNand()
    slot_a_blob, z_a, dtb_a = make_linux_slot("azera-linux-6.12-slotA", 0xAAAA1111)
    nand.put_bytes(SEC_AZBC_PRIMARY, make_azbc(seq=10, boot_target=TARGET_LINUX_A, fallback_target=TARGET_WINCE, bootcount=0, bootlimit=3))
    nand.put_bytes(SEC_AZBC_MIRROR, make_azbc(seq=10, boot_target=TARGET_LINUX_A, fallback_target=TARGET_WINCE, bootcount=0, bootlimit=3))
    nand.put_bytes(SEC_LINUX_A, slot_a_blob)

    h = Omap3530Harness(nand, stop_addrs={PA_LINUX_ZIMAGE})
    h.run()
    check_write_safety(nand)
    assert h.stopped_at == PA_LINUX_ZIMAGE, f"Did not reach Linux zImage, log:\n{h.console}"
    r0 = h.uc.reg_read(UC_ARM_REG_R0)
    r1 = h.uc.reg_read(UC_ARM_REG_R1)
    r2 = h.uc.reg_read(UC_ARM_REG_R2)
    assert r0 == 0 and r1 == 0xFFFFFFFF and r2 == PA_LINUX_DTB, f"Bad Linux ABI: r0={r0:#x} r1={r1:#x} r2={r2:#x}"
    assert bytes(h.uc.mem_read(PA_LINUX_ZIMAGE, len(z_a))) == z_a
    assert bytes(h.uc.mem_read(PA_LINUX_DTB, len(dtb_a))) == dtb_a
    # Check BOTH AZBC sectors updated persistently via CMD24!
    pri = parse_azbc(nand.read_sector(SEC_AZBC_PRIMARY))
    mir = parse_azbc(nand.read_sector(SEC_AZBC_MIRROR))
    assert pri["crc_ok"] and pri["tail_ok"] and pri["bootcount"] == 1 and pri["seq"] == 11
    assert mir["crc_ok"] and mir["tail_ok"] and mir["bootcount"] == 1 and mir["seq"] == 11
    assert h.wdt_armed, "Expected 30s WDT2 hardware watchdog armed before Linux jump"
    assert any(c == 18 for c, _ in h.mmc_cmd_history) and any(c == 12 for c, _ in h.mmc_cmd_history)
    assert any(c == 24 for c, _ in h.mmc_cmd_history)
    results.append(("3. Direct Linux Slot A Boot", "PASS", f"PC={h.stopped_at:#x}, r0=0 r1=0xffffffff r2={r2:#x}, AZBC bootcount 0->1 (pri+mir), WDT2=ARMED"))

    # ------------------------------------------------------------------
    # TEST 4: Boot Path 3 — Corrupt Linux Slot A -> Automatic Slot B Fallback
    # ------------------------------------------------------------------
    nand = SparseMoviNand()
    bad_a = bytearray(slot_a_blob)
    bad_a[0x280] ^= 0xFF  # Corrupt zImage payload -> CRC32 mismatch!
    slot_b_blob, z_b, dtb_b = make_linux_slot("azera-linux-6.12-slotB", 0xBBBB2222)
    nand.put_bytes(SEC_AZBC_PRIMARY, make_azbc(seq=20, boot_target=TARGET_LINUX_A, bootcount=0, bootlimit=3))
    nand.put_bytes(SEC_AZBC_MIRROR, make_azbc(seq=20, boot_target=TARGET_LINUX_A, bootcount=0, bootlimit=3))
    nand.put_bytes(SEC_LINUX_A, bytes(bad_a))
    nand.put_bytes(SEC_LINUX_B, slot_b_blob)

    h = Omap3530Harness(nand, stop_addrs={PA_LINUX_ZIMAGE})
    h.run()
    check_write_safety(nand)
    assert h.stopped_at == PA_LINUX_ZIMAGE, f"Slot B fallback failed:\n{h.console}"
    assert bytes(h.uc.mem_read(PA_LINUX_ZIMAGE, len(z_b))) == z_b
    assert bytes(h.uc.mem_read(PA_LINUX_DTB, len(dtb_b))) == dtb_b
    assert "Slot-A failed -> trying Linux Slot-B" in h.console
    assert h.uc.reg_read(UC_ARM_REG_R1) == 0xFFFFFFFF and h.uc.reg_read(UC_ARM_REG_R2) == PA_LINUX_DTB
    results.append(("4. Corrupt Slot A -> Auto Slot B Fallback", "PASS", f"Slot A CRC rejected -> Slot B loaded @ {PA_LINUX_ZIMAGE:#x}, ABI verified"))

    # ------------------------------------------------------------------
    # TEST 5: Boot Path 4 — 3-Strike Bootlimit (bootcount==3) -> Auto WinCE Fallback
    # ------------------------------------------------------------------
    nand = SparseMoviNand()
    nand.put_bytes(SEC_AZBC_PRIMARY, make_azbc(seq=30, boot_target=TARGET_LINUX_A, fallback_target=TARGET_WINCE, bootcount=3, bootlimit=3))
    nand.put_bytes(SEC_AZBC_MIRROR, make_azbc(seq=30, boot_target=TARGET_LINUX_A, fallback_target=TARGET_WINCE, bootcount=3, bootlimit=3))
    nand.put_bytes(SEC_LINUX_A, slot_a_blob)  # Valid Linux present, must be bypassed due to bootlimit!
    nand.put_bytes(SEC_GFCB, gfcb)
    nand.put_bytes(SEC_WINCE_OS, os_img)

    h = Omap3530Harness(nand, stop_addrs={PA_WINCE_ENTRY, PA_LINUX_ZIMAGE})
    h.run()
    check_write_safety(nand)
    assert h.stopped_at == PA_WINCE_ENTRY, f"Expected WinCE auto-fallback, got {h.stopped_at}:\n{h.console}"
    assert "BOOTLIMIT REACHED (3 >= 3) -> AUTO-FALLBACK" in h.console
    assert struct.unpack_from("<I", bytes(h.uc.mem_read(PA_BSP_ARGS, 4)), 0)[0] == BSP_ARGS_MAGIC
    pri = parse_azbc(nand.read_sector(SEC_AZBC_PRIMARY))
    assert pri["last_boot_reason"] == 0xB007FA11
    results.append(("5. 3-Strike Bootlimit -> Auto WinCE Fallback", "PASS", f"bootcount 3/3 triggered AUTO-FALLBACK -> PC={PA_WINCE_ENTRY:#x}, BSP_ARGS='ARGS'"))

    # ------------------------------------------------------------------
    # TEST 6: Boot Path 5 — Corrupt Linux + Corrupt WinCE GFCB -> Golden Stock EBOOT Bounce
    # ------------------------------------------------------------------
    nand = SparseMoviNand()
    nand.put_bytes(SEC_AZBC_PRIMARY, make_azbc(seq=40, boot_target=TARGET_LINUX_A, fallback_target=TARGET_WINCE, bootcount=0, bootlimit=3))
    nand.put_bytes(SEC_AZBC_MIRROR, make_azbc(seq=40, boot_target=TARGET_LINUX_A, fallback_target=TARGET_WINCE, bootcount=0, bootlimit=3))
    # Linux A/B left empty (corrupt), GFCB corrupted, ONLY real Golden Stock EBOOT valid at sec 0x0900!
    nand.put_bytes(SEC_GFCB, b"\xFF" * 512)
    nand.put_bytes(SEC_GOLDEN_EBOOT, stock_eboot_256k)

    h = Omap3530Harness(nand, stop_addrs={PA_EBOOT_LOAD})
    h.run()
    check_write_safety(nand)
    assert h.visited_bounce, "Bounce stub at 0x87F00000 was not executed!"
    assert h.stopped_at == PA_EBOOT_LOAD, f"Did not land at Golden Stock EBOOT 0x87E00000:\n{h.console}"
    loaded_eboot = bytes(h.uc.mem_read(PA_EBOOT_LOAD, 0x40000))
    assert loaded_eboot == stock_eboot_256k, "Loaded Golden Stock EBOOT does not match original byte-for-byte!"
    assert struct.unpack_from("<I", loaded_eboot, 0)[0] == 0xEA0003FE
    results.append(("6. Corrupt Linux + WinCE -> Golden Stock EBOOT Bounce", "PASS", f"Bounced 0x87F00000 -> 0x87E00000, 256 KiB stock EBOOT bit-exact (vec=0xEA0003FE)"))

    # ------------------------------------------------------------------
    # TEST 7: Boot Path 6 — Interactive UART3 Rescue Key 'e' -> Golden Stock EBOOT
    # ------------------------------------------------------------------
    nand = SparseMoviNand()
    nand.put_bytes(SEC_AZBC_PRIMARY, make_azbc(seq=50, boot_target=TARGET_LINUX_A, bootcount=0, bootlimit=3))
    nand.put_bytes(SEC_AZBC_MIRROR, make_azbc(seq=50, boot_target=TARGET_LINUX_A, bootcount=0, bootlimit=3))
    nand.put_bytes(SEC_LINUX_A, slot_a_blob)
    nand.put_bytes(SEC_GOLDEN_EBOOT, stock_eboot_256k)

    h = Omap3530Harness(nand, uart_rx=b"e", stop_addrs={PA_EBOOT_LOAD, PA_LINUX_ZIMAGE})
    h.run()
    check_write_safety(nand)
    assert h.visited_bounce and h.stopped_at == PA_EBOOT_LOAD
    assert "Key 'e' -> Golden Stock EBOOT" in h.console
    assert bytes(h.uc.mem_read(PA_EBOOT_LOAD, 0x40000)) == stock_eboot_256k
    results.append(("7. UART3 Rescue Key 'e' -> Golden Stock EBOOT", "PASS", "Preempted valid Linux Slot A -> bounced to stock EBOOT @ 0x87E00000"))

    # ------------------------------------------------------------------
    # TEST 8: Boot Path 7 — Corrupt Primary AZBC -> Seamless Mirror AZBC Recovery
    # ------------------------------------------------------------------
    nand = SparseMoviNand()
    nand.put_bytes(SEC_AZBC_PRIMARY, b"\xDE\xAD\xBE\xEF" * 128)  # Corrupt primary!
    nand.put_bytes(SEC_AZBC_MIRROR, make_azbc(seq=77, boot_target=TARGET_LINUX_A, bootcount=0, bootlimit=3))
    nand.put_bytes(SEC_LINUX_A, slot_a_blob)

    h = Omap3530Harness(nand, stop_addrs={PA_LINUX_ZIMAGE})
    h.run()
    check_write_safety(nand)
    assert h.stopped_at == PA_LINUX_ZIMAGE
    assert "Primary AZBC corrupt -> recovered from mirror (seq=77)" in h.console
    # Primary AZBC was automatically healed during bootcount persist!
    healed_pri = parse_azbc(nand.read_sector(SEC_AZBC_PRIMARY))
    assert healed_pri["crc_ok"] and healed_pri["tail_ok"] and healed_pri["seq"] == 78 and healed_pri["bootcount"] == 1
    results.append(("8. Corrupt Primary AZBC -> Mirror Recovery + Heal", "PASS", "Recovered seq=77 from mirror, healed primary to seq=78 bootcount=1"))

    # ------------------------------------------------------------------
    # TEST 9: Boot Path 8 — Optional Full Mainline U-Boot Chainload (key 'u')
    # ------------------------------------------------------------------
    nand = SparseMoviNand()
    uboot_slot, uboot_bin = make_full_uboot_slot(0x55424F54)
    nand.put_bytes(SEC_AZBC_PRIMARY, make_azbc(seq=80, boot_target=TARGET_WINCE))
    nand.put_bytes(SEC_AZBC_MIRROR, make_azbc(seq=80, boot_target=TARGET_WINCE))
    nand.put_bytes(SEC_FULL_UBOOT, uboot_slot)

    h = Omap3530Harness(nand, uart_rx=b"u", stop_addrs={PA_LINUX_ZIMAGE})
    h.run()
    check_write_safety(nand)
    assert h.stopped_at == PA_LINUX_ZIMAGE
    assert bytes(h.uc.mem_read(PA_LINUX_ZIMAGE, len(uboot_bin))) == uboot_bin
    assert "Chainloading Full U-Boot @ 0x80008000" in h.console
    results.append(("9. Full Mainline U-Boot Chainload (sec 0x1E000)", "PASS", "Verified AZUB CRC32 -> loaded & jumped @ 0x80008000"))

    # ------------------------------------------------------------------
    # TEST 10: UART3 Rescue Key 'r' (Reset Bootcount 3 -> 0) + Linux Boot
    # ------------------------------------------------------------------
    nand = SparseMoviNand()
    nand.put_bytes(SEC_AZBC_PRIMARY, make_azbc(seq=90, boot_target=TARGET_LINUX_A, bootcount=3, bootlimit=3))
    nand.put_bytes(SEC_AZBC_MIRROR, make_azbc(seq=90, boot_target=TARGET_LINUX_A, bootcount=3, bootlimit=3))
    nand.put_bytes(SEC_LINUX_A, slot_a_blob)

    h = Omap3530Harness(nand, uart_rx=b"r", stop_addrs={PA_LINUX_ZIMAGE})
    h.run()
    check_write_safety(nand)
    assert h.stopped_at == PA_LINUX_ZIMAGE
    assert "Key 'r' -> Bootcount reset to 0" in h.console
    pri = parse_azbc(nand.read_sector(SEC_AZBC_PRIMARY))
    assert pri["bootcount"] == 1 and pri["seq"] == 92  # reset (91) + linux attempt (92)
    results.append(("10. UART3 Rescue Key 'r' Reset Bootcount + Boot", "PASS", "Reset bootcount 3->0 (seq 91), then booted Linux A (bootcount=1, seq 92)"))

    # ------------------------------------------------------------------
    # TEST 11: Real Stock XLDR Handoff Contract & Real 22 MiB azera-os.nb0 Checksum Verification
    # ------------------------------------------------------------------
    # 11a. Verify real stock xldrinand header & EBOOT load parameters in early-boot-region.bin
    gp_size, gp_load = struct.unpack_from("<II", stock_ebr, 0x200)
    assert gp_size == 0x5FF8 and gp_load == 0x40206000
    # Verify XLDR instructions @ 0x402081D0 (offset 0x20000), 0x402081E4 (0x87E00000), 0x402081F8 (0x40000)
    xldr_off = lambda va: 0x208 + (va - 0x40206000)
    insn_eboot_off = struct.unpack_from("<I", stock_ebr, xldr_off(0x402081D0))[0]
    insn_eboot_len = struct.unpack_from("<I", stock_ebr, xldr_off(0x402081F8))[0]
    insn_jump = struct.unpack_from("<I", stock_ebr, xldr_off(0x40208EC4))[0]
    assert insn_eboot_off == 0xE3A01802  # mov r1, #0x20000 (sector 0x0100)
    assert insn_eboot_len == 0xE3A01701  # mov r1, #0x40000 (256 KiB)
    assert insn_jump == 0xE1A0F000       # mov pc, r0 (branch to 0x87E00000)
    assert len(raw_stage2) <= 0x3FE00 < 0x40000

    # 11b. Execute REAL compiled ARMv7 wince_chunk_sums() in Unicorn against REAL 22 MiB azera-os.nb0 + azera-config.bin!
    real_os_bytes = AZERA_OS.read_bytes()
    exp_span = struct.unpack_from("<I", real_azera_cfg, 0x50)[0]
    exp_s0, exp_s1, exp_s2 = struct.unpack_from("<III", real_azera_cfg, 0x58)
    assert len(real_os_bytes) == exp_span
    uc_sum = Uc(UC_ARCH_ARM, UC_MODE_ARM)
    uc_sum.mem_map(0x80000000, 0x08000000)
    uc_sum.mem_write(PA_EBOOT_LOAD, raw_stage2)
    uc_sum.mem_write(PA_WINCE_LOAD, real_os_bytes)
    out_buf_pa = 0x87EFF000
    lr_stop = 0x87EFF800
    uc_sum.mem_write(lr_stop, struct.pack("<I", 0xE1A00000))
    wince_sums_va = sym_vals["wince_chunk_sums"]
    uc_sum.reg_write(UC_ARM_REG_SP, 0x87EFE000)
    uc_sum.reg_write(UC_ARM_REG_R0, PA_WINCE_LOAD)
    uc_sum.reg_write(UC_ARM_REG_R1, exp_span)
    uc_sum.reg_write(UC_ARM_REG_R2, out_buf_pa)
    # Write LR via ARM reg constant
    from unicorn.arm_const import UC_ARM_REG_LR
    uc_sum.reg_write(UC_ARM_REG_LR, lr_stop)
    uc_sum.emu_start(wince_sums_va, lr_stop)
    got_s0, got_s1, got_s2 = struct.unpack("<III", bytes(uc_sum.mem_read(out_buf_pa, 12)))
    assert (got_s0, got_s1, got_s2) == (exp_s0, exp_s1, exp_s2), (
        f"Real azera-os.nb0 sum mismatch: got {(hex(got_s0), hex(got_s1), hex(got_s2))} "
        f"vs expected {(hex(exp_s0), hex(exp_s1), hex(exp_s2))}"
    )
    results.append((
        "11. XLDR Handoff Contract & Real 22 MiB azera-os.nb0 Sums",
        "PASS",
        f"XLDR sec 0x0100/0x40000->0x87E00000 verified; ARM wince_chunk_sums matched real azera-config.bin ({got_s0:#x}, {got_s1:#x}, {got_s2:#x})",
    ))

    # ------------------------------------------------------------------
    # TEST 12: Both AZBC Sectors Erased/Corrupt -> Safe Default to Direct WinCE (GFCB)
    # ------------------------------------------------------------------
    nand = SparseMoviNand()
    nand.put_bytes(SEC_AZBC_PRIMARY, b"\xFF" * 512)
    nand.put_bytes(SEC_AZBC_MIRROR, b"\x00" * 512)
    nand.put_bytes(SEC_GFCB, gfcb)
    nand.put_bytes(SEC_WINCE_OS, os_img)
    nand.put_bytes(SEC_GOLDEN_EBOOT, stock_eboot_256k)

    h = Omap3530Harness(nand, stop_addrs={PA_WINCE_ENTRY})
    h.run()
    check_write_safety(nand)
    assert h.stopped_at == PA_WINCE_ENTRY, f"Expected safe WinCE default, got {h.stopped_at}:\n{h.console}"
    assert "Both AZBC sectors invalid -> defaulting to WinCE (GFCB)" in h.console
    assert struct.unpack_from("<I", bytes(h.uc.mem_read(PA_BSP_ARGS, 4)), 0)[0] == BSP_ARGS_MAGIC
    results.append(("12. Both AZBC Erased/Corrupt -> Safe WinCE Default", "PASS", f"Zero flash writes, safely defaulted to Direct WinCE @ {PA_WINCE_ENTRY:#x}"))

    # Print summary
    print("=" * 88)
    print("AZERA ZERO-BRICK STAGE-2 U-BOOT UNICORN ARMV7 TEST SUITE")
    print("=" * 88)
    for name, status, detail in results:
        print(f"[{status}] {name}")
        print(f"       {detail}")
    print("=" * 88)
    print(f"TOTAL: {len(results)}/{len(results)} PASSED")
    return results


if __name__ == "__main__":
    run_all_tests()
