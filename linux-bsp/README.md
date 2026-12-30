# Hyundai Azera HG (TI OMAP3530) Linux BSP & WinCE→Linux Chainloader (Hybrid Path B)

This directory contains the clean-room Linux Board Support Package (BSP) and non-bricking ARMv7 WinCE-to-Linux chainloader reconstructed from the 2013 Hyundai Azera HG (HACO Gen2.0) firmware using **AZGDO/flex**, **DatanoiseTV/revenant**, Capstone, and Unicorn ARMv7 emulation.

## Contents

| Component | Path | Status / Verification |
|---|---|---|
| **Complete Mainline-Style Device Tree** | [`dts/omap3-hyundai-azera-hg.dts`](dts/omap3-hyundai-azera-hg.dts) | Merged all **219/219** verified OMAP3530 SCM/PADCONF pins (`211` core1 + `8` wkup from real Unicorn execution of `xldrinand`/`ebootinand`/`nk.exe`) + 800×480 RGB666 DISPC timings, McSPI1 CS0 AK5701, McSPI1 CS3 Digen LCD/Touch + GPIO118, I2C2 ADV7180 camera + ISP BT.656, GPMC 18.432 MHz UART4–6 (Parrot CK5050P GPIO92 reset), McBSP1/2 audio, UART1 Micom, HSMMC1/2 moviNAND, MUSB OTG |
| **DTS Pinmux Merger** | [`dts/merge_pinmux_dts.py`](dts/merge_pinmux_dts.py) | Deterministically regenerates `&omap3_pmx_core` / `&omap3_pmx_wkup` from `native-firmware/docs/padconf-pinmux.json` |
| **Audio Driver (SAF7730 + AK5701)** | [`drivers/azera_saf7730.c`](drivers/azera_saf7730.c) | Spec: [`specs/SAF7730-AUDIO-SPEC.md`](specs/SAF7730-AUDIO-SPEC.md). Cross-compiled ARM32 cleanly via `zig cc -Wall -Wextra -Werror` (minimal shims) + behavioral unit tests pass |
| **Vehicle Micom Driver (`MIM1`/`MIM2`)** | [`drivers/azera_micom.c`](drivers/azera_micom.c) | Spec: [`specs/MICOM-MIM-SPEC.md`](specs/MICOM-MIM-SPEC.md). Cross-compiled ARM32 cleanly via `zig cc -Wall -Wextra -Werror` (minimal shims) + behavioral unit tests pass |
| **Digen LCD SPI1 CS3 Backlight Driver** | [`drivers/azera_spi_backlight.c`](drivers/azera_spi_backlight.c) | Spec: [`specs/DISPLAY-TOUCH-CAMERA-UART-SPEC.md`](specs/DISPLAY-TOUCH-CAMERA-UART-SPEC.md) |
| **Digen 10-bit Touchscreen Driver** | [`drivers/azera_digen_touch.c`](drivers/azera_digen_touch.c) | Spec: [`specs/DISPLAY-TOUCH-CAMERA-UART-SPEC.md`](specs/DISPLAY-TOUCH-CAMERA-UART-SPEC.md) |
| **WinCE→Linux ARMv7 Chainloader** | [`chainloader/AzeraChainload.exe`](chainloader/AzeraChainload.exe) | 6,656 B ARM WinCE PE32, 15/15 verified ROM `coredll.dll` imports, 340 B 100%-PIC ARMv7 `boot_stub.S`, **10/10 Unicorn ARMv7 tests PASS** (disjoint + overlapping copy + Linux ABI handoff `r0=0, r1=0xFFFFFFFF, r2=0x81000000, PC=0x80008000`). Baked directly into `azera-os.nb0` (`\Windows\AzeraChainload.exe`) |
| **Kernel Integration** | [`Kconfig`](Kconfig), [`Makefile`](Makefile) | Drop into mainline Linux `drivers/misc/azera/` + `arch/arm/boot/dts/ti/omap/omap3-hyundai-azera-hg.dts` |

## Safe Non-Bricking Linux Boot Flow (Hybrid Path A → Path B)

Because `AzeraChainload.exe` is baked directly into our Path A native WinCE ROM (`azera-os.nb0`) and wired into `AzeraBootSupervisor.exe` **Hybrid Gate 2**:

1. Format a USB drive (`DiskB`) with:
   - `\AZERA-LINUX\boot.flag`
   - `\AZERA-LINUX\zImage` (mainline ARMv7 `omap2plus_defconfig` + these 4 drivers)
   - `\AZERA-LINUX\omap3-hyundai-azera-hg.dtb` (compiled from `dts/omap3-hyundai-azera-hg.dts`)
2. Power on the headunit: `AzeraBootSupervisor.exe` detects `\DiskB\AZERA-LINUX\boot.flag` + `zImage` and runs `\Windows\AzeraChainload.exe`, which validates both headers, flushes caches, disables MMU, copies `zImage` → `0x80008000` and `dtb` → `0x81000000`, and jumps to Linux — **without ever touching X-Loader or EBOOT**.
3. Remove the USB drive and power-cycle to immediately return to the native Path A firmware.

## Hardware-Verify Checklist Before First Physical Linux Boot

Items explicitly tagged `[HW-VERIFY]` in the specs and DTS:
- Compile against a full mainline Linux 6.x `omap2plus_defconfig` kernel tree (`ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf-`).
- Confirm live `CM_CLKSEL_DSS` (`0x48004E40`) for exact PCLK (`32.0 MHz` vs `33.2 MHz`) and UART3 serial console PCB test pads (`115200 8N1`).
- Verify Micom boot-alive watchdog timing (`E0 01 03`) and speaker unmute (`D0 02 A2 01`, `D0 03 A1 <vol> 01`) during Linux bring-up.
- Confirm whether `COM6` (`0x18400000`) is physically populated and verify `spi-omap2-mcspi` 32-bit word ordering + touch calibration polarity on real hardware.
