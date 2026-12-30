# Azera HG Hybrid Native Firmware & Software Replacement — Master Report

**Target Hardware:** 2013 Hyundai Azera HG (HACO Gen2.0) — TI OMAP3530 Cortex-A8 (600 MHz), 256 MiB SDRAM (`0x80000000`), Samsung moviNAND eMMC (`HSMMC1`), NXP SAF7730 Audio DSP, AKM AK5701 Stereo Mic ADC, Hyundai Micom (`UART1`), Digen 800×480 RGB666 LCD + Backlight/Touch Micom (`McSPI1 CS3` + `GPIO118`), Analog Devices ADV7180 Rearview Camera (`I2C2 0x21` → ISP BT.656), Parrot CK5050P Bluetooth (`GPMC COM4 0x18000000`, `GPIO28`/`GPIO92`).

---

## 1. Upgraded Toolchain (AZGDO/flex + DatanoiseTV/revenant)

| Component | Path | Purpose |
|---|---|---|
| **Flex v0.2.0 (CLI / TUI / MCP)** | `analysis/tools/flex/` + `.mcp.json` (`flex-mcp`) | Native Windows ARM32 PE32 (`0x01c2`) + raw firmware disassembly, Fear Mode lifting, 39 MCP tools, ARM32 micro-emulation, smart patching, structural BinDiff |
| **Revenant + OMAP3530 DB** | `analysis/tools/revenant/` + [`analysis/tools/azera_omap3530.py`](../analysis/tools/azera_omap3530.py) | Extended with TI OMAP3530 + Hyundai HG anchors & verified 13-entry `OEMAddressTable` KVA↔PA map |
| **Unified Pipeline** | [`analysis/tools/azera_re_pipeline.py`](../analysis/tools/azera_re_pipeline.py) | Extracts WinCE `.pdata` function bounds + `coredll.dll` ordinals into Flex `--symbols` TSVs (`2,602` functions across 20 core drivers) and runs Revenant MMIO/DTS/architecture scans (`48` OMAP3530 peripherals) |

---

## 2. Path A — Native Custom Windows CE 6.0 Firmware (No Sideloading)

Replaces the stock OS image in moviNAND `KERN` (`0x180000`), `GFCB` (`0x17FE00`), and boot splash (`0x060000`). Factory `UComH_New.exe`, `HGaMedia.exe`, and `HMA2Navi.exe` are completely bypassed at ROM boot (`AutoStartUp.exe` in ROM renamed in-place to `OrigStartUp.bak` with zero XIP shift; `AVNSysInit.exe` verified safe and kept untouched for touch calibration restore + `SignalStarted(25)`).

| Deliverable | Path | Size | SHA-256 | Verification |
|---|---|---:|---|---|
| **Custom Native OS ROM** | `native-firmware/rom-builder/azera-os.nb0` | 22,010,720 B | `dc66d793a2f26bad6c21d9265b6bc0faa10ebf210917d9bbe0a7117518f0b962` | `verify_rom.py` PASS (`extract_wince_rom.py` round-trip, 189 modules intact, 5 injected files SHA-256 exact) + **3/3 live serialized CERF cold boots PASS** |
| **Matching GFCB Config** | `native-firmware/rom-builder/azera-config.bin` | 512 B | `2363c60ceb0142a50b05b826ef6983984e5bf384a41f626e86043298dbd347a8` | Zero DWORD sum, exact 3-chunk 10M word sums (`0xB21C3921`, `0xA8208DBF`, `0x8F1A1E47`) |
| **Custom 800×480 Boot Logo** | `native-firmware/logo/azera-boot-logo.bmp` | 768,070 B | `60d26ddb6af75fdd649ee987e9cbf5e6c75b9bd1f2e920b22619743a222e0118` | Exact 70-byte RGB565 `BI_BITFIELDS` header match vs `original-boot-logo.bmp`, `test_boot_logo.py` 3/3 PASS |
| **Native Boot Supervisor (ROM `AutoStartUp.exe`)** | `native-firmware/supervisor/AzeraBootSupervisor.exe` | 7,680 B | `0a14d121d94184aba5e1b1a8a95f7759cfb3f24c60ed7e007e4a9dc4bd09a445` | 16/16 verified `coredll.dll` imports, `test_supervisor.py` 9/9 Unicorn ARM PASS + live CERF WinCE 6.0 PASS |
| **Native G Market Shell (ROM `GMarket.exe`)** | `usb-sky-menu/GMarket-replacement-v1-candidate/GMarket.exe` | 1,947,648 B | `a1e1cc1d863d172a565b3045cf6e68d0664eef3fe4fd35167bc149058115f86a` | 135/135 verified `coredll.dll` imports + **live 800×480 CERF native boot screenshot verified** |
| **Safe Native Flasher (ROM + USB `AzeraFlasher.exe`)** | `native-firmware/flasher/AzeraFlasher.exe` | 32,768 B | `df25a6dd437836681737115546067756e2affc173dccb8f51de9bc4fd140c932` | 27/27 verified `coredll.dll` imports, 0 forbidden tags (`DMPW`/`BIPO`/`BRAW`), `test_flasher.py` 7/7 Unicorn ARM PASS + live CERF Gate 1 SHA-256 PASS |
| **WinCE→Linux Chainloader (ROM `AzeraChainload.exe`)** | `linux-bsp/chainloader/AzeraChainload.exe` | 6,656 B | `ed7f153da99040f73c32bd5d44bc4817f67f0afa0c9e8312958cc8c5b9d9726e` | 15/15 verified `coredll.dll` imports, 340 B PIC ARMv7 stub, `test_chainloader.py` 10/10 Unicorn ARM PASS + live CERF Gate 2 PASS |
| **Packaged USB Release Bundle** | `native-firmware/dist/Azera-Hybrid-Native-Firmware-v1.0.0/` | — | `SHA256SUMS.txt` + `release-manifest.json` | Assembled by `package_hybrid_release.py` |

### Live Serialized CERF Native ROM Boot Proofs (`hostAutorunCount: 0`)

1. **`normal-boot` (PASS):** Cold-booted `azera-os.nb0` with **zero host `autorun`**. WinCE `HKLM\Init` ran `AVNSysInit.exe` → our ROM-resident `AutoStartUp.exe` (`AzeraBootSupervisor.exe`, `SignalStarted(100)`) → our ROM-resident `\Windows\GMarket.exe`. Captured **72 rendered 800×480 frames** (visually verified clean full-screen G Market UI with zero font artifacts). Factory `UComH_New`, `HGaMedia`, `HMA2Navi` detected: **all `false`**.
2. **`usb-rescue-gate` (PASS):** Cold-booted `azera-os.nb0` with `\DiskB\AZERA-RESTORE\restore.flag` and zero host `autorun`. Supervisor triggered Safety Gate 1 before UI, launched ROM `\Windows\AzeraFlasher.exe /restore`, which computed live FIPS 180-4 SHA-256 of `\Windows\moviDisk.dll` (`36b3f76a...`, PASS) and safely refused restore due to absent stock backup (`rc=0x3C`, 0 writes).
3. **`linux-chainload-gate` (PASS):** Cold-booted `azera-os.nb0` with `\DiskB\AZERA-LINUX\boot.flag` + invalid `zImage` and zero host `autorun`. Supervisor triggered Hybrid Gate 2, launched ROM `\Windows\AzeraChainload.exe`, which cleanly rejected bad zImage magic (`rc=0x09`) without crashing the kernel.

---

## 3. Path B — Clean-Room Linux BSP & Non-Bricking Chainloader

All hardware specifications recovered directly from real binaries via Flex, Revenant, Capstone, and Unicorn execution of `xldrinand`/`ebootinand`/`nk.exe`:

- **Bootloader & Pinmux Specs:** [`docs/BOOTLOADER-AND-STARTUP-SPEC.md`](docs/BOOTLOADER-AND-STARTUP-SPEC.md), [`docs/eboot-analysis.json`](docs/eboot-analysis.json), [`docs/padconf-pinmux.json`](docs/padconf-pinmux.json) (**219/219 OMAP3530 PADCONF pads**).
- **Board Hardware Specs:** [`linux-bsp/specs/SAF7730-AUDIO-SPEC.md`](../linux-bsp/specs/SAF7730-AUDIO-SPEC.md), [`linux-bsp/specs/MICOM-MIM-SPEC.md`](../linux-bsp/specs/MICOM-MIM-SPEC.md), [`linux-bsp/specs/DISPLAY-TOUCH-CAMERA-UART-SPEC.md`](../linux-bsp/specs/DISPLAY-TOUCH-CAMERA-UART-SPEC.md).
- **Complete Device Tree:** [`linux-bsp/dts/omap3-hyundai-azera-hg.dts`](../linux-bsp/dts/omap3-hyundai-azera-hg.dts) (all 219 verified PADCONF entries merged + DSS 800×480 timings, McSPI1 CS0 AK5701, McSPI1 CS3 Digen LCD/Touch + GPIO118, I2C2 ADV7180 + ISP BT.656, GPMC 18.432 MHz UART4–6 + Parrot GPIO92, McBSP1/2 audio, UART1 38400 bps Micom, HSMMC1/2, MUSB OTG).
- **Clean-Room Linux Drivers:** [`azera_micom.c`](../linux-bsp/drivers/azera_micom.c), [`azera_saf7730.c`](../linux-bsp/drivers/azera_saf7730.c), [`azera_spi_backlight.c`](../linux-bsp/drivers/azera_spi_backlight.c), [`azera_digen_touch.c`](../linux-bsp/drivers/azera_digen_touch.c), plus [`linux-bsp/Kconfig`](../linux-bsp/Kconfig), [`linux-bsp/Makefile`](../linux-bsp/Makefile), and [`linux-bsp/README.md`](../linux-bsp/README.md).

---

## 4. Honest Scope & Physical Car Safety Checklist

Everything above is verified via static disassembly, Unicorn ARMv7 emulation, WinCE ROM extraction round-trips, and live CERF WinCE 6.0 cold boots. **No physical car flashing has been performed yet.** Before flashing the physical headunit:

1. **Read-Only Hardware Probe First:** Run `AzeraFlasher.exe /verify` from USB (`\DiskB`) and inspect `\DiskB\AzeraFlasher.log` to verify `moviDisk.dll` SHA-256 and `DMPR` readback on the live car (`0` writes).
2. **Place Stock Backup on USB:** Put your verified `original-os.nb0` + `original-config.bin` inside `\DiskB\AZERA-RESTORE\` (mandatory gate in `AzeraFlasher.exe`; keep a second offline copy safe!).
3. **Note on Native Hardware Transport:** Baked `GMarket.exe` currently starts with hardware `MIM1:` ownership gated off by default until live car Micom/audio/BT bench acceptance is completed (so first native-ROM boot on hardware cannot send unexpected car-bus frames); use the recovery/override flow once live car acceptance is ready.
4. **Linux Path B Physical Bring-Up:** Cross-compile `linux-bsp/` inside a mainline Linux 6.x `omap2plus_defconfig` tree to produce `zImage` + `omap3-hyundai-azera-hg.dtb`, copy them to `\DiskB\AZERA-LINUX\` with `boot.flag`, and test-boot via `AzeraChainload.exe` without touching X-Loader/EBOOT.
