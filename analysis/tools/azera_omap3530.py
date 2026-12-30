"""TI OMAP3530 / Hyundai Azera HG (HACO Gen2.0) hardware knowledge base.

Authoritative physical memory map, Azera OEMAddressTable KVA<->PA mapping
(verified from original-os.nb0 @ 0x9B7C), and OMAP3530 peripheral anchors for
integration with DatanoiseTV/revenant and AZGDO/flex.
"""

from __future__ import annotations

from dataclasses import dataclass
from pathlib import Path


@dataclass(frozen=True)
class OmapAnchor:
    addr: int
    vendor: str
    family: str
    peripheral: str
    kind: str
    weight: float = 1.0


# Exact 13-entry Azera OEMAddressTable dumped from original-os.nb0 @ 0x9B7C.
# Each tuple: (kva_cached, pa, size_bytes, label)
AZERA_OEM_ADDRESS_TABLE: tuple[tuple[int, int, int, str], ...] = (
    (0x8400_0000, 0x8000_0000, 256 * 1024 * 1024, "SDRAM (256 MiB contiguous)"),
    (0x9400_0000, 0x2000_0000,  16 * 1024 * 1024, "GPMC CS external window 0x20000000"),
    (0x9500_0000, 0x1800_0000,  16 * 1024 * 1024, "GPMC CS external 16550 UART4/5/6 (COM4/5/6)"),
    (0x9600_0000, 0x2800_0000,  16 * 1024 * 1024, "GPMC CS external window 0x28000000"),
    (0x9700_0000, 0x1500_0000,  16 * 1024 * 1024, "GPMC CS external window 0x15000000"),
    (0x9800_0000, 0x4800_0000,  16 * 1024 * 1024, "OMAP3530 L4_CORE + L4_WKUP"),
    (0x9900_0000, 0x4900_0000,   1 * 1024 * 1024, "OMAP3530 L4_PER"),
    (0x9A00_0000, 0x6800_0000,  16 * 1024 * 1024, "OMAP3530 L3_CFG / Control"),
    (0x9B00_0000, 0x6C00_0000,  16 * 1024 * 1024, "OMAP3530 SMS"),
    (0x9C00_0000, 0x6D00_0000,  16 * 1024 * 1024, "OMAP3530 SDRC"),
    (0x9D00_0000, 0x6E00_0000,  16 * 1024 * 1024, "OMAP3530 GPMC registers"),
    (0x9E00_0000, 0x4020_0000,   1 * 1024 * 1024, "OMAP3530 Internal SRAM (64 KB)"),
    (0x9F00_0000, 0x5C00_0000,  16 * 1024 * 1024, "OMAP3530 IVA2.2 DSP subsystem"),
)


def kva_to_pa(addr: int) -> tuple[int | None, str]:
    """Translate a WinCE cached (0x84..0x9F) or uncached (0xA4..0xBF) KVA to PA."""
    for kva_cached, pa, size, label in AZERA_OEM_ADDRESS_TABLE:
        if kva_cached <= addr < kva_cached + size:
            return pa + (addr - kva_cached), f"cached:{label}"
        kva_uncached = kva_cached + 0x2000_0000
        if kva_uncached <= addr < kva_uncached + size:
            return pa + (addr - kva_uncached), f"uncached:{label}"
    return None, ""


# Authoritative TI OMAP3530 + Hyundai Azera HG peripheral base addresses.
OMAP3530_ANCHORS: tuple[OmapAnchor, ...] = (
    # System Control / PRCM / Interrupts / Timers / DMA
    OmapAnchor(0x4800_2000, "Texas Instruments", "OMAP3530", "SCM / PADCONF", "misc", 1.0),
    OmapAnchor(0x4800_4000, "Texas Instruments", "OMAP3530", "CM (Clock Manager)", "rcc", 1.0),
    OmapAnchor(0x4830_6000, "Texas Instruments", "OMAP3530", "PRM (Power/Reset Manager)", "rcc", 1.0),
    OmapAnchor(0x4820_0000, "Texas Instruments", "OMAP3530", "INTCPS (Interrupt Controller)", "misc", 1.0),
    OmapAnchor(0x4805_6000, "Texas Instruments", "OMAP3530", "SDMA (System DMA)", "dma", 0.9),
    OmapAnchor(0x4831_4000, "Texas Instruments", "OMAP3530", "WDT2 (Watchdog Timer)", "timer", 0.8),
    OmapAnchor(0x4831_8000, "Texas Instruments", "OMAP3530", "GPTIMER1", "timer", 0.7),
    OmapAnchor(0x4832_0000, "Texas Instruments", "OMAP3530", "32K Sync Timer", "timer", 0.7),
    OmapAnchor(0x4903_2000, "Texas Instruments", "OMAP3530", "GPTIMER2", "timer", 0.6),
    OmapAnchor(0x4903_4000, "Texas Instruments", "OMAP3530", "GPTIMER3", "timer", 0.6),
    OmapAnchor(0x4903_6000, "Texas Instruments", "OMAP3530", "GPTIMER4", "timer", 0.6),
    OmapAnchor(0x4903_8000, "Texas Instruments", "OMAP3530", "GPTIMER5", "timer", 0.6),
    OmapAnchor(0x4903_A000, "Texas Instruments", "OMAP3530", "GPTIMER6", "timer", 0.6),
    OmapAnchor(0x4903_C000, "Texas Instruments", "OMAP3530", "GPTIMER7", "timer", 0.6),
    OmapAnchor(0x4903_E000, "Texas Instruments", "OMAP3530", "GPTIMER8", "timer", 0.6),
    OmapAnchor(0x4904_0000, "Texas Instruments", "OMAP3530", "GPTIMER9", "timer", 0.6),
    OmapAnchor(0x4808_6000, "Texas Instruments", "OMAP3530", "GPTIMER10", "timer", 0.6),
    OmapAnchor(0x4808_8000, "Texas Instruments", "OMAP3530", "GPTIMER11", "timer", 0.6),
    # Display / Video / Camera / Graphics
    OmapAnchor(0x4805_0000, "Texas Instruments", "OMAP3530", "DSS / DISPC / VENC", "display", 1.0),
    OmapAnchor(0x480B_C000, "Texas Instruments", "OMAP3530", "ISP (Camera Interface)", "misc", 0.9),
    OmapAnchor(0x5000_0000, "Texas Instruments", "OMAP3530", "SGX530 GPU", "display", 0.5),
    # GPIO banks 1..6
    OmapAnchor(0x4831_0000, "Texas Instruments", "OMAP3530", "GPIO1 (WKUP)", "gpio", 0.9),
    OmapAnchor(0x4905_0000, "Texas Instruments", "OMAP3530", "GPIO2", "gpio", 0.9),
    OmapAnchor(0x4905_2000, "Texas Instruments", "OMAP3530", "GPIO3", "gpio", 0.9),
    OmapAnchor(0x4905_4000, "Texas Instruments", "OMAP3530", "GPIO4", "gpio", 0.9),
    OmapAnchor(0x4905_6000, "Texas Instruments", "OMAP3530", "GPIO5", "gpio", 0.9),
    OmapAnchor(0x4905_8000, "Texas Instruments", "OMAP3530", "GPIO6", "gpio", 0.9),
    # UART 1..3 + Hyundai external GPMC 16550 UART4..6
    OmapAnchor(0x4806_A000, "Texas Instruments", "OMAP3530", "UART1", "uart", 0.8),
    OmapAnchor(0x4806_C000, "Texas Instruments", "OMAP3530", "UART2", "uart", 0.8),
    OmapAnchor(0x4902_0000, "Texas Instruments", "OMAP3530", "UART3 (Console/Debug)", "uart", 0.8),
    OmapAnchor(0x1800_0000, "Texas Instruments", "OMAP3530", "Azera Ext UART4 (Parrot CK5050P / COM4)", "uart", 0.9),
    OmapAnchor(0x1820_0000, "Texas Instruments", "OMAP3530", "Azera Ext UART5 (COM5)", "uart", 0.8),
    OmapAnchor(0x1840_0000, "Texas Instruments", "OMAP3530", "Azera Ext UART6 (COM6)", "uart", 0.8),
    # I2C 1..3 (I2C1 -> TWL4030/Triton II PMIC; others -> SAF7730/touch/tuner)
    OmapAnchor(0x4807_0000, "Texas Instruments", "OMAP3530", "I2C1 (TWL4030 PMIC)", "i2c", 0.9),
    OmapAnchor(0x4807_2000, "Texas Instruments", "OMAP3530", "I2C2", "i2c", 0.8),
    OmapAnchor(0x4806_0000, "Texas Instruments", "OMAP3530", "I2C3", "i2c", 0.8),
    # McSPI 1..4 (SPI3 -> LCD brightness/panel controller, etc.)
    OmapAnchor(0x4809_8000, "Texas Instruments", "OMAP3530", "McSPI1", "spi", 0.8),
    OmapAnchor(0x4809_A000, "Texas Instruments", "OMAP3530", "McSPI2", "spi", 0.8),
    OmapAnchor(0x480B_8000, "Texas Instruments", "OMAP3530", "McSPI3", "spi", 0.8),
    OmapAnchor(0x480B_A000, "Texas Instruments", "OMAP3530", "McSPI4", "spi", 0.8),
    # McBSP 1..5 (I2S/PCM audio -> SAF7730 DSP / TWL4030 / BT SCO)
    OmapAnchor(0x4807_4000, "Texas Instruments", "OMAP3530", "McBSP1", "i2s", 0.8),
    OmapAnchor(0x4902_2000, "Texas Instruments", "OMAP3530", "McBSP2", "i2s", 0.8),
    OmapAnchor(0x4902_4000, "Texas Instruments", "OMAP3530", "McBSP3", "i2s", 0.8),
    OmapAnchor(0x4902_6000, "Texas Instruments", "OMAP3530", "McBSP4", "i2s", 0.8),
    OmapAnchor(0x4809_6000, "Texas Instruments", "OMAP3530", "McBSP5", "i2s", 0.8),
    # HSMMC 1..3 (moviNAND eMMC internal flash + SD)
    OmapAnchor(0x4809_C000, "Texas Instruments", "OMAP3530", "HSMMC1 (moviNAND/SD)", "sdio", 0.9),
    OmapAnchor(0x480B_4000, "Texas Instruments", "OMAP3530", "HSMMC2 (moviNAND/eMMC)", "sdio", 0.9),
    OmapAnchor(0x480A_D000, "Texas Instruments", "OMAP3530", "HSMMC3", "sdio", 0.8),
    # USB (MUSB OTG + UHH/EHCI/OHCI + TLL)
    OmapAnchor(0x480A_B000, "Texas Instruments", "OMAP3530", "MUSBHSFC (USB OTG)", "usb", 0.9),
    OmapAnchor(0x4806_4000, "Texas Instruments", "OMAP3530", "UHH / EHCI / OHCI (USB Host)", "usb", 0.9),
    OmapAnchor(0x4806_2000, "Texas Instruments", "OMAP3530", "USBTLL", "usb", 0.8),
    # Memory / Bus controllers
    OmapAnchor(0x6E00_0000, "Texas Instruments", "OMAP3530", "GPMC (General Purpose Memory Ctrl)", "misc", 0.9),
    OmapAnchor(0x6D00_0000, "Texas Instruments", "OMAP3530", "SDRC (SDRAM Controller)", "misc", 0.9),
    OmapAnchor(0x6C00_0000, "Texas Instruments", "OMAP3530", "SMS (SDRAM Memory Scheduler)", "misc", 0.8),
    OmapAnchor(0x5C00_0000, "Texas Instruments", "OMAP3530", "IVA2.2 / C64x+ DSP", "misc", 0.7),
)


# Lookup by 4 KiB page for fast deterministic matching.
PAGE_TO_ANCHOR: dict[int, OmapAnchor] = {
    a.addr & ~0xFFF: a for a in OMAP3530_ANCHORS
}


def lookup_mmio_page(pa: int) -> OmapAnchor | None:
    """Match a physical address (or its 4 KiB page) to an OMAP3530/Azera anchor."""
    a = PAGE_TO_ANCHOR.get(pa & ~0xFFF)
    if a is not None:
        return a
    # Handle multi-page blocks (DSS 0x48050000..0x48051FFF, SCM 0x48002000..0x48002FFF, etc.)
    for base, span, anchor_base in (
        (0x4805_0000, 0x2000, 0x4805_0000),
        (0x4800_4000, 0x2000, 0x4800_4000),
        (0x4830_6000, 0x2000, 0x4830_6000),
        (0x4806_4000, 0x1000, 0x4806_4000),
        (0x480B_C000, 0x2000, 0x480B_C000),
        (0x1800_0000, 0x1000, 0x1800_0000),
        (0x1820_0000, 0x1000, 0x1820_0000),
        (0x1840_0000, 0x1000, 0x1840_0000),
    ):
        if base <= pa < base + span:
            return PAGE_TO_ANCHOR[anchor_base]
    return None


def patch_revenant_mcu_db(revenant_root: Path) -> bool:
    """Idempotently register OMAP3530 anchors in local revenant/tools/mcu_db.py."""
    mcu_db = revenant_root / "revenant" / "tools" / "mcu_db.py"
    if not mcu_db.is_file():
        return False
    text = mcu_db.read_text(encoding="utf-8")
    marker = "# --- Texas Instruments OMAP3530 (Hyundai Azera HG / EVM3530)"
    if marker in text:
        return True

    anchor_lines = [f"    {marker} ---"]
    for a in OMAP3530_ANCHORS:
        if a.addr >= 0x4800_0000 or a.addr == 0x1800_0000:
            anchor_lines.append(
                f'    Anchor(0x{a.addr:08X}, "{a.vendor}", "{a.family}", "{a.peripheral}", {a.weight}),'
            )
    anchor_block = "\n".join(anchor_lines) + "\n]\n"

    needle = '    Anchor(0x4100_8000, "Microchip", "SAMD51", "PORT", 0.7),\n]'
    if needle not in text:
        return False
    text = text.replace(
        needle,
        '    Anchor(0x4100_8000, "Microchip", "SAMD51", "PORT", 0.7),\n' + anchor_block,
        1,
    )
    ref_needle = '        "- Microchip SAMD21/SAMD51 (Arduino Zero/MKR): PORT 0x41004400/0x41008000, "'
    if ref_needle in text:
        omap_ref = (
            '        "- Texas Instruments OMAP3530 (Cortex-A8, EVM3530 / Hyundai Azera HG): "\n'
            '        "SCM/PADCONF 0x48002000, CM 0x48004000, PRM 0x48306000, DSS 0x48050000, "\n'
            '        "SDMA 0x48056000, INTCPS 0x48200000, GPIO1 0x48310000, GPIO2-6 0x49050000..0x49058000, "\n'
            '        "I2C1-3 0x48070000/0x48072000/0x48060000, McSPI1-4 0x48098000/0x4809A000/0x480B8000/0x480BA000, "\n'
            '        "McBSP1-5 0x48074000/0x49022000..0x48096000, HSMMC1-2 0x4809C000/0x480B4000, "\n'
            '        "MUSB 0x480AB000, UHH/EHCI 0x48064000, GPMC 0x6E000000, SDRAM 0x80000000.",\n'
        )
        text = text.replace(ref_needle, omap_ref + ref_needle, 1)

    mcu_db.write_text(text, encoding="utf-8", newline="\n")
    return True
