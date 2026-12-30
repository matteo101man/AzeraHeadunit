# 2013 Hyundai Azera HG (TI OMAP3530) — Zero-Brick Failsafe U-Boot Architecture & Recovery Guide

**Target Hardware:** 2013 Hyundai Azera HG (HACO Gen2.0) — TI OMAP3530 Cortex-A8 (600 MHz), 256 MiB LPDDR (`0x80000000..0x90000000`), 8-bit moviNAND eMMC on HSMMC1 (`0x4809C000`), UART3 debug console (`0x49020000`, 115200 8N1).

---

## 1. Why This Two-Stage Design Achieves Near-Zero Brick Risk

Stock `xldrinand` (sectors `0x0000..0x00FF`, loaded by OMAP3530 ROM to SRAM `0x40206000`) reads exactly **`0x40000` bytes (256 KiB)** from moviNAND sector `0x0100` (`0x20000`) into SDRAM **`0x87E00000`** and branches to `0x87E00000` with MMU OFF. Mainline U-Boot images typically exceed 256 KiB and would truncate if flashed directly to sector `0x0100`.

Our architecture solves this with two complementary artifacts:

1. **`stage2/azera-uboot-eboot.bin`** (~12.7 KiB, strictly `<= 0x3FE00`, **248+ KiB headroom**):
   - Drop-in replacement at sector `0x0100` (`0x87E00000`).
   - Built-in bare-metal OMAP3530 UART3, HSMMC1 PIO, WDT2 hardware watchdog, A/B `AZBC` boot control, and **4 native boot loaders** (Linux A/B `AZLN`, WinCE `GFCB`, Golden Stock EBOOT PIC bounce, Optional Full Mainline U-Boot).
   - Hard write-protection guard in `hsmmc1_write_sector()`: physically refuses writing to ANY moviNAND sector other than `AZBC Primary (0x0B00)` and `AZBC Mirror (0x0B08)`.
2. **`mainline-port/`**:
   - Full mainline U-Boot board port (`hyundai_azera_hg_defconfig`, `board/hyundai/azera_hg/`, `include/configs/hyundai_azera_hg.h`, `dts/omap3-hyundai-azera-hg-u-boot.dtsi`), optionally installed in the 2 MiB slot at sector `0x1E000` (`0x3C00000`) and chainloaded at `0x80008000` whenever full U-Boot shell / USB / DFU / FIT tooling is desired.

---

## 2. The Four Anti-Brick Layers

| Layer | Protection Mechanism | Failure Mode Mitigated |
|---|---|---|
| **Layer 1: Immutable XLDR** | Stock `xldrinand` (`sec 0x0000..0x00FF`) is **NEVER modified**. Stage-2 fits comfortably inside XLDR's exact `0x40000` window (`<= 0x3FE00`). | Stage-1 SDRAM / clock / PMIC bricking. |
| **Layer 2: A/B `AZBC` + 3-Strike Auto-Rollback + 30s WDT2** | Dual redundant 512 B `AZBC` control blocks (`sec 0x0B00` & `0x0B08`) with IEEE CRC32 + monotonic `seq`. Before jumping to Linux, Stage-2 increments `bootcount` on BOTH copies and arms OMAP3530 WDT2 for 30 s. If Linux hangs or crashes 3 times without userspace `azera-boot-ok` clearing `bootcount = 0`, Stage-2 automatically reverts to **Direct Native WinCE (`GFCB`)** with zero human intervention. | Hung/panicking Linux kernel, power loss mid-write, corrupt primary `AZBC`. |
| **Layer 3: Automatic Multi-Target Failsafe Cascade & Golden Stock EBOOT Bounce** | `Linux Slot A` → (CRC/magic fail) → `Linux Slot B` → (fail) → `Direct WinCE (GFCB)` → (fail) → **Golden Stock EBOOT (`sec 0x0900`)**. Stage-2 copies a 76-byte 100%-PIC stackless bounce stub to `0x87F00000`, stages the untouched 256 KiB Hyundai Stock EBOOT at `0x82000000`, relocates it cleanly to `0x87E00000`, and executes the exact factory Hyundai EBOOT! | Corrupt Linux slots, corrupt WinCE `GFCB`/`nk.nb0`, missing `AZBC`. |
| **Layer 4: Interactive UART3 Rescue & OMAP3530 ROM Peripheral Boot** | 1.5 s interactive rescue prompt on UART3 (`0x49020000`, 115200 8N1) allows immediate override to WinCE, Linux A/B, Golden Stock EBOOT, Full U-Boot, or bootcount reset. Below all software, TI OMAP3530 mask ROM supports USB/UART peripheral boot (`SYS_BOOT`) even on a completely blank eMMC. | Complete software misconfiguration or hardware bench recovery. |

---

## 3. Verified Physical moviNAND Sector Table (`azera_flash_layout.h`)

All offsets empirically verified against the real 64 MiB Azera car dump (`firmware-prefix.bin`):

| Region | Start Sector | End Sector (excl.) | Byte Offset | Max Size | Stage-2 Access | Purpose |
|---|---:|---:|---:|---:|---|---|
| **XLDR (`xldrinand`)** | `0x0000` | `0x0100` | `0x000000` | 128 KiB | **NEVER WRITTEN** | Stock Stage-1 ROM loader |
| **Active Stage-2 (EBOOT slot)** | `0x0100` | `0x0300` | `0x020000` | `0x3FE00` (255.5 KiB) | Read-only at boot | `azera-uboot-eboot.bin` (loaded by XLDR -> `0x87E00000`) |
| **Boot Splash (`LOGO`)** | `0x0300` | `0x0900` | `0x060000` | 768 KiB | Read-only | 800×480 BMP boot logo |
| **Golden Stock EBOOT Backup** | `0x0900` | `0x0B00` | `0x120000` | 256 KiB exact | Read-only at boot | Bit-exact factory Hyundai `ebootinand` (inside verified zero gap) |
| **AZBC Primary** | `0x0B00` | `0x0B01` | `0x160000` | 512 B | **RW (CRC32 + seq)** | Primary A/B boot control & bootcount |
| **AZBC Mirror** | `0x0B08` | `0x0B09` | `0x161000` | 512 B | **RW (CRC32 + seq)** | Redundant mirror boot control |
| **WinCE Config (`GFCB`)** | `0x0BFF` | `0x0C00` | `0x17FE00` | 512 B | Read-only at boot | Native WinCE 6.0 header + 3×10M checksums |
| **WinCE OS (`azera-os.nb0`)** | `0x0C00` | `0x0B800` | `0x180000` | ~22 MiB | Read-only at boot | Native WinCE 6.0 ROM (`0x80001000`, entry `0x8000AADC`) |
| **Linux Slot A (`AZLN`)** | `0x10000` | `0x18000` | `0x2000000` | 16 MiB | Read-only at boot | Primary Linux `AZLN` header + `zImage` + `DTB` |
| **Linux Slot B (`AZLN`)** | `0x18000` | `0x1E000` | `0x3000000` | 12 MiB | Read-only at boot | A/B fallback Linux `AZLN` slot |
| **Full Mainline U-Boot (`AZUB`)** | `0x1E000` | `0x1F000` | `0x3C00000` | 2 MiB | Read-only at boot | Optional full mainline `u-boot.bin` (`0x80008000`) |
| **OS Visible Disk (`DSK1:`)** | `0x1FFFE` | end | `0x3FFFC00` | remainder | Untouched | MBR + `DiskA`, `DiskA3`, `DiskA2` |

---

## 4. Flashing & Rollback Workflow (`AzeraFlasher.exe`)

> **CRITICAL PREREQUISITE:** Never write to sector `0x0100` (`BIPO`) until the factory stock EBOOT has been backed up to BOTH USB and Golden Slot (`sec 0x0900`), read back via `DMPR`, and SHA-256 verified!

### 4.1 Safe Installation (`AzeraFlasher.exe /flash-uboot`)
1. **Verify driver & read back current EBOOT (`sec 0x0100`, 256 KiB)** via `DMPR`.
2. **Preserve Golden Stock EBOOT**:
   - Write the bit-exact 256 KiB stock `ebootinand` to `sec 0x0900` (`0x120000`) and save a copy to USB (`\DiskB\golden-stock-eboot.bin`).
   - Read back `sec 0x0900..0x0AFF` via `DMPR` and confirm 100% SHA-256 match before proceeding.
3. **Initialize A/B `AZBC` sectors (`sec 0x0B00` & `0x0B08`)**:
   - Write initial `AZBC` with `boot_target = AZERA_TARGET_WINCE (0)`, `fallback_target = AZERA_TARGET_WINCE (0)`, `bootlimit = 3`, `bootcount = 0`, `flags = AZBC_FLAG_GOLDEN_VALID | AZBC_FLAG_FALLBACK_WINCE`, and SHA-256 hashes of both Golden EBOOT and Stage-2.
   - Read back both `0x0B00` and `0x0B08` and confirm CRC32 + byte match.
4. **Flash Stage-2 `azera-uboot-eboot.bin` to `sec 0x0100` (`BIPO`)**:
   - Enforce `size <= 0x3FE00`, verify ARM branch vector (`0xEA......`) + `AZUB` header (`+0x04`).
   - Write via `BIPO` and immediately read back via `DMPR` to verify SHA-256 matches `stage2-manifest.json`.
5. **First Boot Validation**:
   - Reboot headunit. Because initial `AZBC` defaults to `AZERA_TARGET_WINCE`, the car boots straight back into Native WinCE 6.0 through Stage-2 with zero risk.
   - Only after confirming clean boot into WinCE, flash Linux into `Slot A (0x10000)` and switch `AZBC.boot_target = AZERA_TARGET_LINUX_A (1)`.

### 4.2 One-Command Factory Restoration (`AzeraFlasher.exe /restore-eboot`)
1. Reads preserved 256 KiB Golden Stock EBOOT from `sec 0x0900` (or `\DiskB\golden-stock-eboot.bin`), verifies SHA-256 against `AZBC.golden_eboot_sha256` and ARM vector `0xEA0003FE`.
2. Writes the exact 256 KiB factory `ebootinand` back to `sec 0x0100` via `BIPO`.
3. Reads back `sec 0x0100..0x02FF` via `DMPR` and confirms bit-exact match with factory stock EBOOT.

---

## 5. Interactive UART3 Rescue Console (115200 8N1)

Connect a 3.3V TTL USB-UART adapter to OMAP3530 UART3 (`0x49020000`, 115200 baud, 8N1, no flow control). During the 1.5-second boot window, Stage-2 prints:

```text
[AZERA-UBOOT] Hyundai Azera HG (OMAP3530) Failsafe Stage-2 v1.0
[AZERA-UBOOT] Rescue: [w]=WinCE [l]=Linux-A [b]=Linux-B [e]=Golden Stock EBOOT [u]=Full U-Boot [r]=Reset bootcount
```

| Key | Action |
|---|---|
| `w` | Immediately boot Direct Native WinCE (`GFCB` @ `sec 0x0BFF` -> `0x8000AADC`). |
| `l` | Boot Linux Slot A (`sec 0x10000` -> `zImage @ 0x80008000`, `DTB @ 0x81000000`). |
| `b` | Boot Linux Slot B (`sec 0x18000`). |
| `e` | Immediately execute the 76-byte PIC bounce (`0x87F00000 -> 0x87E00000`) into **Golden Stock Hyundai EBOOT**. |
| `u` | Chainload optional Full Mainline U-Boot from `sec 0x1E000` (`0x80008000`). |
| `r` | Reset `AZBC.bootcount = 0` persistently on BOTH `sec 0x0B00` & `0x0B08` and re-prompt. |

---

## 6. Hardware Last-Resort Recovery (OMAP3530 ROM Peripheral Boot)

Even in the hypothetical worst case where both `xldrinand` and `ebootinand` were externally corrupted, TI OMAP3530 silicon contains an immutable on-chip **Mask Boot ROM** supporting peripheral boot over USB (`VID=0x0451, PID=0xD009`) and UART3:

1. **Boot Mode Straps (`SYS_BOOT[5:0]`):**
   - `SYS_BOOT0` (`GPIO_2`, PADCONF `0x48002A0A`) is already exposed as the board's recovery/update strap (`AutoStartUp.exe` reads `GIO1:` pin 2).
   - Consult the TI OMAP3530 TRM (SPRUF98, Ch. 25 *Initialization*, Table 25-7 *Booting Devices List*) for peripheral-first `SYS_BOOT[5:0]` strap combinations (e.g., `SYS_BOOT[5:0] = 101111b` or `001111b` places **USB -> UART3 -> MMC1** ahead of eMMC).
2. **USB Recovery (`omap3_usbload` / `usbboot`):**
   - Connect host PC to the Azera MUSB OTG port (`HSUSB0`, `0x480AB000`) while holding the peripheral-boot strap and powering on.
   - Host sees TI OMAP3530 Boot ROM (`0451:d009`).
   - Load Stage-1 SRAM loader + Mainline U-Boot over USB:
     ```bash
     omap3_usbload -f x-load.bin -a 0x80008000 -f u-boot.bin
     ```
   - From the live U-Boot prompt over UART3 (`Azera-HG #`), restore `xldrinand` (`sec 0x0000`) or `Golden Stock EBOOT` (`sec 0x0100`) directly to HSMMC1 (`mmc dev 0; mmc write ...`).
3. **UART3 Peripheral Boot (`pserial` / `ukermit`):**
   - On peripheral-boot strap without USB attached, OMAP3530 ROM emits ASIC ID over UART3 at 115200 8E1 (even parity) and accepts a GP-header binary over XMODEM/peripheral protocol into SRAM `0x40200800`.

---

## 7. Building & Emulating Stage-2

```powershell
# Compile bare-metal ARMv7-A Stage-2 binary (Zig 0.13.0, 0 warnings, <= 0x3FE00)
python d:\AzeraHeadunit\linux-bsp\uboot\stage2\build_stage2.py

# Run full 12-scenario Unicorn ARMv7 emulation suite
python d:\AzeraHeadunit\linux-bsp\uboot\stage2\test_uboot_stage2.py
```

### Integrating `mainline-port/` into an Upstream U-Boot Tree

```bash
cp -r linux-bsp/uboot/mainline-port/board/hyundai/azera_hg  <u-boot>/board/hyundai/
cp linux-bsp/uboot/mainline-port/configs/hyundai_azera_hg_defconfig <u-boot>/configs/
cp linux-bsp/uboot/mainline-port/include/configs/hyundai_azera_hg.h <u-boot>/include/configs/
cp linux-bsp/dts/omap3-hyundai-azera-hg.dts <u-boot>/arch/arm/dts/
cp linux-bsp/uboot/mainline-port/dts/omap3-hyundai-azera-hg-u-boot.dtsi <u-boot>/arch/arm/dts/
# Wire `source "board/hyundai/azera_hg/Kconfig"` and `TARGET_HYUNDAI_AZERA_HG` in arch/arm/mach-omap2/omap3/Kconfig
make ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf- hyundai_azera_hg_defconfig
make ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf- -j$(nproc) u-boot.bin
```
