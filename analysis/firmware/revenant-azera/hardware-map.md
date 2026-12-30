# Azera HG (TI OMAP3530) Hardware & Firmware Inventory (Revenant + Flex)

- **Revenant MMIO Identification:** `Texas Instruments OMAP3530`
- **Evidence:** MMIO map matches Texas Instruments OMAP3530: 0x18000000=Azera Ext UART4 (Parrot CK5050P / COM4), 0x48002000=SCM / PADCONF, 0x48004000=CM (Clock Manager), 0x48050000=DSS / DISPC / VENC, 0x48060000=I2C3, 0x48062000=USBTLL, 0x4806a000=UART1, 0x4806c000=UART2, 0x48070000=I2C1 (TWL4030 PMIC), 0x48072000=I2C2, 0x48074000=McBSP1, 0x48086000=GPTIMER10, 0x48088000=GPTIMER11, 0x48096000=McBSP5, 0x48098000=McSPI1, 0x4809a000=McSPI2, 0x4809c000=HSMMC1 (moviNAND/SD), 0x480ab000=MUSBHSFC (USB OTG), 0x480b4000=HSMMC2 (moviNAND/eMMC), 0x480b8000=McSPI3, 0x480ba000=McSPI4, 0x480bc000=ISP (Camera Interface), 0x48306000=PRM (Power/Reset Manager), 0x48310000=GPIO1 (WKUP), 0x48314000=WDT2 (Watchdog Timer), 0x48318000=GPTIMER1, 0x48320000=32K Sync Timer, 0x49020000=UART3 (Console/Debug), 0x49022000=McBSP2, 0x49024000=McBSP3, 0x49026000=McBSP4, 0x49032000=GPTIMER2, 0x49034000=GPTIMER3, 0x49036000=GPTIMER4, 0x49038000=GPTIMER5, 0x4903a000=GPTIMER6, 0x4903c000=GPTIMER7, 0x4903e000=GPTIMER8, 0x49040000=GPTIMER9, 0x49050000=GPIO2, 0x49052000=GPIO3, 0x49054000=GPIO4, 0x49056000=GPIO5, 0x49058000=GPIO6, 0x5c000000=IVA2.2 / C64x+ DSP, 0x6c000000=SMS (SDRAM Memory Scheduler), 0x6d000000=SDRC (SDRAM Controller), 0x6e000000=GPMC (General Purpose Memory Ctrl)
- **Modules scanned:** 22 (2 boot stages + 20 core WinCE ARM32 ROM binaries)
- **Exact `.pdata` functions extracted for Flex:** 2,602
- **Distinct OMAP3530 / Azera MMIO peripherals detected:** 48

## Peripherals Discovered Across Bootloader & Core Drivers

| Physical Base | Peripheral | Kind | Total Refs | Modules |
|---|---|---|---:|---|
| `0x18000000` | Azera Ext UART4 (Parrot CK5050P / COM4) | `uart` | 14 | ebootinand (0x20000..0x43000), nk.exe, ddi.dll |
| `0x48002000` | SCM / PADCONF | `misc` | 19 | xldrinand (0x00000..0x05000), ebootinand (0x20000..0x43000), nk.exe, saf7730wav.dll, ddi.dll, moviDisk.dll, musbotg.dll |
| `0x48004000` | CM (Clock Manager) | `rcc` | 1 | ddi.dll |
| `0x48050000` | DSS / DISPC / VENC | `display` | 9 | ebootinand (0x20000..0x43000), bus.dll, ddi.dll, camera.dll |
| `0x48060000` | I2C3 | `i2c` | 1 | bus.dll |
| `0x48062000` | USBTLL | `usb` | 1 | bus.dll |
| `0x4806a000` | UART1 | `uart` | 1 | bus.dll |
| `0x4806c000` | UART2 | `uart` | 1 | bus.dll |
| `0x48070000` | I2C1 (TWL4030 PMIC) | `i2c` | 1 | bus.dll |
| `0x48072000` | I2C2 | `i2c` | 1 | bus.dll |
| `0x48074000` | McBSP1 | `i2s` | 2 | bus.dll, saf7730wav.dll |
| `0x48086000` | GPTIMER10 | `timer` | 1 | bus.dll |
| `0x48088000` | GPTIMER11 | `timer` | 1 | bus.dll |
| `0x48096000` | McBSP5 | `i2s` | 1 | bus.dll |
| `0x48098000` | McSPI1 | `spi` | 1 | bus.dll |
| `0x4809a000` | McSPI2 | `spi` | 1 | bus.dll |
| `0x4809c000` | HSMMC1 (moviNAND/SD) | `sdio` | 8 | ebootinand (0x20000..0x43000), bus.dll, moviDisk.dll |
| `0x480ab000` | MUSBHSFC (USB OTG) | `usb` | 8 | ebootinand (0x20000..0x43000), bus.dll, musbotg.dll |
| `0x480b4000` | HSMMC2 (moviNAND/eMMC) | `sdio` | 1 | bus.dll |
| `0x480b8000` | McSPI3 | `spi` | 1 | bus.dll |
| `0x480ba000` | McSPI4 | `spi` | 1 | bus.dll |
| `0x480bc000` | ISP (Camera Interface) | `misc` | 3 | bus.dll, camera.dll |
| `0x48306000` | PRM (Power/Reset Manager) | `rcc` | 35 | xldrinand (0x00000..0x05000), ebootinand (0x20000..0x43000), nk.exe |
| `0x48310000` | GPIO1 (WKUP) | `gpio` | 1 | bus.dll |
| `0x48314000` | WDT2 (Watchdog Timer) | `timer` | 1 | bus.dll |
| `0x48318000` | GPTIMER1 | `timer` | 1 | bus.dll |
| `0x48320000` | 32K Sync Timer | `timer` | 1 | bus.dll |
| `0x49020000` | UART3 (Console/Debug) | `uart` | 1 | bus.dll |
| `0x49022000` | McBSP2 | `i2s` | 2 | bus.dll, saf7730wav.dll |
| `0x49024000` | McBSP3 | `i2s` | 1 | bus.dll |
| `0x49026000` | McBSP4 | `i2s` | 1 | bus.dll |
| `0x49032000` | GPTIMER2 | `timer` | 1 | bus.dll |
| `0x49034000` | GPTIMER3 | `timer` | 1 | bus.dll |
| `0x49036000` | GPTIMER4 | `timer` | 1 | bus.dll |
| `0x49038000` | GPTIMER5 | `timer` | 1 | bus.dll |
| `0x4903a000` | GPTIMER6 | `timer` | 1 | bus.dll |
| `0x4903c000` | GPTIMER7 | `timer` | 1 | bus.dll |
| `0x4903e000` | GPTIMER8 | `timer` | 1 | bus.dll |
| `0x49040000` | GPTIMER9 | `timer` | 1 | bus.dll |
| `0x49050000` | GPIO2 | `gpio` | 1 | bus.dll |
| `0x49052000` | GPIO3 | `gpio` | 1 | bus.dll |
| `0x49054000` | GPIO4 | `gpio` | 1 | bus.dll |
| `0x49056000` | GPIO5 | `gpio` | 1 | bus.dll |
| `0x49058000` | GPIO6 | `gpio` | 1 | bus.dll |
| `0x5c000000` | IVA2.2 / C64x+ DSP | `misc` | 2 | ebootinand (0x20000..0x43000), nk.exe |
| `0x6c000000` | SMS (SDRAM Memory Scheduler) | `misc` | 5 | ebootinand (0x20000..0x43000), nk.exe |
| `0x6d000000` | SDRC (SDRAM Controller) | `misc` | 5 | ebootinand (0x20000..0x43000), nk.exe, bus.dll |
| `0x6e000000` | GPMC (General Purpose Memory Ctrl) | `misc` | 4 | ebootinand (0x20000..0x43000), nk.exe |

## Core Firmware Modules & Flex Symbol Sidecars

| Module | Role | Base VA | `.pdata` Funcs | Exports | MMIO Blocks |
|---|---|---|---:|---:|---:|
| `xldrinand (0x00000..0x05000)` | Bootloader stage | `raw` | 0 | 0 | 2 |
| `ebootinand (0x20000..0x43000)` | Bootloader stage | `raw` | 0 | 0 | 10 |
| `nk.exe` | WinCE 6.0 OAL / Kernel | `0x84001000` | 301 | 0 | 7 |
| `AutoStartUp.exe` | ROM Startup Manager / Write-Protect / Recovery | `0x00010000` | 17 | 0 | 0 |
| `AVNSysInit.exe` | ROM Early System Init | `0x00010000` | 14 | 0 | 0 |
| `AVNRecovery.exe` | ROM Recovery Launcher | `0x00010000` | 16 | 0 | 0 |
| `bus.dll` | OMAP3530 Bus / PRCM Power & Clock Driver | `0xc07b0000` | 137 | 5 | 41 |
| `dma.dll` | OMAP3530 SDMA Driver | `0xc07c0000` | 41 | 5 | 0 |
| `gpio.dll` | OMAP3530 GPIO1-6 Driver | `0xc07d0000` | 42 | 7 | 0 |
| `spi.dll` | OMAP3530 McSPI1-4 Driver | `0xc0810000` | 33 | 7 | 0 |
| `uart.dll` | OMAP3530 UART1-3 Driver | `0xc0850000` | 81 | 12 | 0 |
| `quart.dll` | Azera External GPMC 16550 Quad-UART (COM4 Parrot BT) | `0xc0860000` | 124 | 12 | 0 |
| `mcbsp.dll` | OMAP3530 McBSP Audio Interface Driver | `0xc0830000` | 68 | 5 | 0 |
| `saf7730wav.dll` | NXP SAF7730 Audio DSP / Wave Driver | `0xc0870000` | 229 | 5 | 3 |
| `ddi.dll` | OMAP3530 DSS Display & SPI Backlight Driver | `0xc08e0000` | 619 | 3 | 4 |
| `digen_touch.dll` | Touchscreen Controller Driver | `0xc0840000` | 43 | 9 | 0 |
| `camera.dll` | Rearview Camera / ISP Capture Driver | `0xc0880000` | 35 | 7 | 2 |
| `omap2430_micommgr_cdp.dll` | Hyundai Micom Manager (MIM1:) Driver | `0xc0930000` | 128 | 12 | 0 |
| `moviDisk.dll` | Samsung moviNAND eMMC / HSMMC & 0xBBD Flash Driver | `0x10000000` | 135 | 8 | 2 |
| `musbotg.dll` | OMAP3530 MUSB OTG Driver | `0xc0890000` | 171 | 10 | 2 |
| `musbhcd.dll` | OMAP3530 USB Host Driver | `0xc08c0000` | 347 | 10 | 0 |
| `rtc.dll` | RTC / TWL4030 Clock Driver | `0xc0820000` | 21 | 5 | 0 |
