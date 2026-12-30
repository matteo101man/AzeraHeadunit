# Azera HG Native Firmware & Software Replacement Plan (Flex + Revenant Workflow)

## 1. Upgraded Reverse-Engineering & Reconstruction Toolchain

Both [AZGDO/flex](https://github.com/AZGDO/flex) (`v0.2.0`, native Windows x64) and [DatanoiseTV/revenant](https://github.com/DatanoiseTV/revenant) are now installed and integrated into the Azera workspace:

| Tool | Location | Role in Our Workflow |
|---|---|---|
| **Flex CLI / TUI** | `analysis/tools/flex/flex-v0.2.0-windows-x86_64/flex.exe` & `flex-tui.exe` | Sub-millisecond ARM32 PE32 (`0x01c2`) disassembly, Fear Mode Blood lifting, 6-arch smart patching, structural BinDiff |
| **Flex MCP Server** | `analysis/tools/flex/flex-v0.2.0-windows-x86_64/flex-mcp.exe` (registered in `.mcp.json` as `flex-mcp`) | 39 MCP tools (`flex_open`, `flex_open_raw` for X-Loader/EBOOT/NB0, `flex_emu` ARM32 micro-emulator, `flex_patch_*`, `flex_bindiff`, `.flxm` WAL DB) |
| **Revenant Engine + OMAP3530 DB** | `analysis/tools/revenant/` + tracked `analysis/tools/azera_omap3530.py` | Extended with TI OMAP3530 + Hyundai Azera HG MMIO anchors and the verified 13-entry Azera `OEMAddressTable` KVA↔PA map; emits `.dts`, Mermaid graphs, and hardware inventories |
| **Unified Pipeline** | `analysis/tools/azera_re_pipeline.py` | Bridges WinCE ARM32 `.pdata` exception tables + `coredll.dll` ordinal exports (`coredll-exports.json`) into Flex `--symbols` TSVs and Revenant hardware scans |
| **Ghidra 12.1.4 / pyghidra-mcp** | `analysis/bluetooth-re/tools/ghidra_12.1.4_PUBLIC` + `.mcp.json` | Deep ARM32 SSA Pseudo-C decompilation when high-level C recovery is needed alongside Flex |
| **Zig ARM Toolchain + CERF** | `analysis/collector-tools/ziglang/zig.exe` + `analysis/emulator-tools/` | Builds native ARM CE executables/modules and boots full OS ROM images offline before hardware flashing |

### Everyday Commands

```powershell
# 1. Verify full toolchain + OMAP3530 Revenant DB patch
python analysis/tools/azera_re_pipeline.py doctor

# 2. Scan bootloader + 20 core ROM drivers -> hardware map, .dts, Mermaid graph, and Flex symbol sidecars
python analysis/tools/azera_re_pipeline.py scan-firmware

# 3. Extract exact .pdata + export symbols for any WinCE ARM32 PE binary
python analysis/tools/azera_re_pipeline.py symbols saf7730wav.dll

# 4. Run instant Flex Fear Mode export with 100% .pdata function coverage
python analysis/tools/azera_re_pipeline.py flex-export AutoStartUp.exe
```

---

## 2. Verified Boot Chain & Native Firmware Facts (Measured from Real Dump)

Running our upgraded Flex + Revenant pipeline on the verified physical dumps (`early-boot-region.bin`, `original-config.bin`, `original-os.nb0`, and 20 core ROM modules) established:

1. **No cryptographic Secure Boot / image signing in EBOOT:**
   - `0x00000..0x05000`: TI Windows CE iNAND X-Loader (`xldrinand.pdb`, v6.07.00, Nov 17 2011) loads EBOOT from `0x20000`.
   - `0x20000..0x43000`: Hyundai Autonet Windows CE EBOOT (`ebootinand.pdb`, Nov 17 2011).
   - EBOOT explicitly rejects signed images (`** ERROR: This boot loader does not support signed .bin/.nb0 images.`) and validates only:
     - The 512-byte `GFCB` config sector at `0x17FE00` (sector `0xBFF`, zero 32-bit additive DWORD sum),
     - Three 10,000,000-byte additive 32-bit word sums over `KERN` at `0x180000` (sector `0xC00`), and
     - The `ECEC` ROM signature (`0x43454345`) at offset `+0x40` of the OS image.
   - EBOOT also carries **USBFn RNDIS**, **LAN9115**, **TFTP/BOOTME**, and an **interactive serial menu** (important for hardware recovery verification).
2. **Hardware Map Automatically Recovered (Revenant + Azera `OEMAddressTable`):**
   - `Texas Instruments OMAP3530` (ARM Cortex-A8, 256 MiB contiguous SDRAM at `0x80000000` → KVA `0x84000000`), **48 distinct MMIO peripheral blocks**, and **2,602 exact `.pdata` functions** exported as Flex symbol sidecars under `analysis/firmware/revenant-azera/symbols/`.
   - Generated outputs:
     - `analysis/firmware/revenant-azera/hardware-map.md`
     - `analysis/firmware/revenant-azera/devicetree.dts`
     - `analysis/firmware/revenant-azera/architecture.mmd`
     - `analysis/firmware/revenant-azera/hardware-inventory.json`
3. **Why Previous Sideloading Was Fragile (and Why Native Firmware Fixes It):**
   - `AutoStartUp.exe` (in ROM) locks `DiskA`/`DiskA2` read-only (`Part00`/`Part02` attribute bit 2) unless `\DiskA3\writable.cgf` exists, and launches factory `UComH_New.exe` → `HGaMedia.exe` + `HMA2Navi.exe`.
   - Sideloading via `\DiskA3\Isv\MatWindowsCE_ha.exe` had to race against `HGaMedia.exe` within ~500 ms before `HGaMedia` registered as Media (`70`) with `UComH_New`.
   - Replacing the OS firmware image (`KERN` @ `0x180000` + `GFCB` @ `0x17FE00`) eliminates the factory startup stack completely.

---

## 3. Two Paths to Complete Native Firmware & Software Replacement

### Path A (Fastest to a Working Car-Ready Native Firmware): Native Custom Windows CE 6.0 ROM (`azera-os.nb0`)

Replace the flashed OS image in moviNAND `KERN` (`0x180000`), `GFCB` (`0x17FE00`), and boot logo (`0x060000`) with our own custom-built Windows CE 6.0 ROM image:

- **What stays proven on Day 1:** The verified hardware driver layer (`nk.exe` OAL, `bus.dll`, `dma.dll`, `gpio.dll`, `spi.dll`, `uart.dll`, `quart.dll`, `mcbsp.dll`, `saf7730wav.dll`, `ddi.dll`, `digen_touch.dll`, `camera.dll`, `omap2430_micommgr_cdp.dll`, `moviDisk.dll`, `musbotg.dll`, `musbhcd.dll`).
- **What becomes 100% natively ours:**
  - Replace ROM `AutoStartUp.exe` (and/or `boot.hv`/`default.hv` `HKLM\Init`) with our native **Azera Boot Supervisor**:
    - Built-in **USB Rescue Gate** (checks `\DiskB\AZERA-RESTORE\` before starting UI; can flash back verified stock `original-os.nb0` + `original-config.bin` via `moviDisk.dll` IOCTL `0xBBD`).
    - No forced factory read-only lock, no `UComH_New.exe`, no `HGaMedia.exe`, no `HMA2Navi.exe`, no ISV race.
  - Bake our native **G Market OS Shell + Controller + CarPlay + Bluetooth (COM4/Parrot) + Radio/Audio + Camera + PC Access** directly into the ROM/internal image as the sole native owner of `MIM1:`, `COM4:`, `WAV1:`, `CAM1:`, and display.
  - Replace the Hyundai/BlueLink boot splash (`0x060000`) with our custom 800×480 BMP.
- **Offline Verification Advantage:** We can build a deterministic **WinCE XIP ROM repacker (`nk.nb0` builder)** and boot the exact flashable `azera-os.nb0` **natively inside CERF** before ever touching the car.
- **Safe Flasher Requirement:** Write our own clean, checksum-verified ARM CE flasher using `moviDisk.dll` IOCTL `0xBBD` (`KERN` + `CONF` + readback verify) — do **not** trust unmodified `Gen20_update_ver7.exe` (which has the confirmed inverted `memcmp` B000FF check).

### Path B (Full Clean-Room Non-WinCE OS): Embedded Linux (`zImage + omap3-azera.dtb`) on OMAP3530

Replace Windows CE 6.0 itself with mainline ARMv7 Linux booted by EBOOT (via an `ECEC`-wrapped U-Boot/chainloader stub at `0x80001000`) or by replacing EBOOT with U-Boot:

- **Mainline Linux already supports:** TI OMAP3530 Cortex-A8, TWL4030/TPS65950 PMIC, OMAP DSS framebuffer/DRM, HSMMC moviNAND, MUSB OTG + EHCI/OHCI USB, I2C, McSPI, McBSP, GPMC + 8250 external UART4/5/6.
- **Custom board drivers we must reconstruct first (using Flex + Revenant + Ghidra):**
  1. Exact **SCM/PADCONF pinmux table** (from `xldrinand`, `ebootinand`, `nk.exe`).
  2. **NXP SAF7730 Audio DSP** init & routing (`saf7730wav.dll` — 229 `.pdata` functions).
  3. **Hyundai Micom (`MIM1:`)** hardware transport & protocol (`omap2430_micommgr_cdp.dll` — 128 `.pdata` functions).
  4. **Digen touchscreen** (`digen_touch.dll` — 43 functions) + **SPI3 LCD backlight** (`ddi.dll` ExtEscape `0x18A94/0x18A95`, GPIO118/IRQ65).
  5. **Rearview camera** (`camera.dll` — 35 functions).
- **UI/App Layer:** Port our existing C core (`runtime/`, `carplay-ce/`, `phone-bridge/`, `pc-access/`) to Linux DRM/KMS + ALSA + BlueZ/USB.

### Recommended Phased Strategy: Path A → Path B (or Stay on Path A)

1. **Immediate Phase 1 (Safety + Native ROM Toolchain):**
   - Trace `ebootinand` (`BLFlashDownload` + USB RNDIS / serial recovery) with Flex MCP + Ghidra to document the exact hardware unbrick/recovery path and `ECEC` check.
   - Build and unit-test a **deterministic WinCE XIP ROM repacker** (`analysis/rom-tools/build_azera_rom.py`) that replaces `AutoStartUp.exe` (and custom modules/registry) inside `original-os.nb0`, updates `GFCB` checksums, and boots cleanly inside CERF with **zero factory apps**.
   - Build a **clean, verified `KERN`/`CONF` flasher** with mandatory pre-flash verification, full readback verification, and USB stock-restore mode.
2. **Phase 2 (Complete Native Hardware Ownership):**
   - Use **Flex + Revenant + Ghidra** to finish full native control of the remaining car subsystems (`MIM1:` Micom power/ACC/steering/tuner, `COM4` Parrot CK5050P BT, `saf7730wav.dll` audio routing, `camera.dll` reverse video, `ddi.dll` brightness/power) so our native ROM has 100% car feature parity without any factory binaries running.
3. **Optional Phase 3 (If Desired: Native Linux Migration):**
   - Use the already-extracted PADCONF pinmux, `devicetree.dts`, and 5 clean-room driver specs to boot a Linux chainloader directly from our safe native boot supervisor (even dual-bootable from USB/DiskA3 without risking a brick!).
