# 2013 Hyundai Azera HG (TI OMAP3530) — Display, Touch, Camera, and External UART Hardware Specification

**Target SoC:** Texas Instruments OMAP3530 (ARMv7 Cortex-A8, 26 MHz `HFCLKOUT`, 600 MHz MPU DPLL1, 864 MHz Periph DPLL4)  
**Source Binaries Analyzed (Read-Only):**
- `analysis/firmware/os-extracted/fs/Windows/ddi.dll` (ImageBase `0xC08E0000`, 619 `.pdata` functions)
- `analysis/firmware/os-extracted/fs/Windows/digen_touch.dll` (ImageBase `0xC0840000`, 43 `.pdata` functions)
- `analysis/firmware/os-extracted/fs/Windows/camera.dll` (ImageBase `0xC0880000`, 35 `.pdata` functions)
- `analysis/firmware/os-extracted/fs/Windows/quart.dll` (ImageBase `0xC0860000`, 124 `.pdata` functions)
- `analysis/firmware/os-extracted/fs/Windows/gpio.dll` (ImageBase `0xC07D0000`, 42 `.pdata` functions)
- `analysis/firmware/os-extracted/fs/Windows/sc16is740.dll` (SPI-to-UART remote-touch bridge option)
- `analysis/platform-registry-readable.txt` and `analysis/firmware/os-extracted/fs/Windows/default.hv`

> **Verification Policy:** All register addresses, bitfields, packet bytes, GPIO numbers, and IRQ numbers below are recovered directly from static ARM32 disassembly and registry hives. Items requiring confirmation on physical Azera HG hardware are explicitly marked `[HW-VERIFY]`.

---

## 1. Display & Digen LCD Controller (`ddi.dll`)

### 1.1 OMAP3530 DSS / DISPC Physical Mapping & Power Sequencing

In `OMAPDisplayController::InitController` (`sub_c08ef2d0`, `0xC08EF2D0..0xC08EF444`):
- Maps **DSS top**: `0x48050000` (len `0x400`)
- Maps **DISPC**: `0x48050400` (len `0x400`)
- Maps **VENC**: `0x48050C00` (len `0x400`)
- Allocates `0x400`-byte physically contiguous palette/gamma table (`AllocPhysMem`, PA written to `DISPC_GFX_TABLE_BA` `+0xB8`).
- Maps **SCM `CONTROL_DEVCONF0`** (`0x48002270`, len `0x400`) and sets bit 11 (`0x800`) at `+0x68` (`0x480022D8`, `CONTROL_DEVCONF1` `TVACEN` / bypass enable).
- Writes:
  - `DSS_CONTROL (+0x40) = 0x00000000` (DISPC clock source = `DSS1_ALWON_FCLK`, not DSI PLL)
  - `DSS_SYSCONFIG (+0x10) = 0x00000001` (`AUTOIDLE = 1`)
  - `DISPC_SYSCONFIG (+0x10) = 0x00001009` (`MIDLEMODE = 1` No-standby, `SIDLEMODE = 1` No-idle, `AUTOIDLE = 1`)
  - `DISPC_IRQENABLE (+0x1C) = 0x00000000` (later `SyncLostIst` at `0xC08E642C` attaches to OMAP3530 INTC **IRQ 25** (`0x19` at `0xC08E7494`), `DSS_IRQ`).

**LCD Power State Machine** (`sub_c08eeee8` at `0xC08EEEE8..0xC08EF20C` & `LcdPdd_SetPowerLevel` `sub_c08f1080` at `0xC08F1080..0xC08F10C8`):
- Power-off (`D3`/`D4`): disables GFX (`DISPC_GFX_SIZE` `+0x8C = 0`), VID1 (`+0xC8 = 0`), VID2 (`+0x158 = 0`), sets `GOLCD` (`DISPC_CONTROL` bit 5), waits for `VSYNC` (`DISPC_IRQSTATUS` bit 1), stalls `1000 us`, clears `DISPC_CONTROL.LCDENABLE` (bit 0), waits for `FRAMEDONE` (`DISPC_IRQSTATUS` bit 0), clears all `DISPC_IRQSTATUS`, sets `DISPC_SYSCONFIG = 0x1`, gates DSS clocks via `BUS1:` (`devId 0x41..0x44`).
- Power-on (`D0`..`D2`): enables DSS clocks (`devId 0x41`), restores `DISPC_SYSCONFIG = 0x1009`, restores pipeline sizes, sets `DISPC_CONTROL.LCDENABLE = 1` and `GOLCD`, waits up to 30 ms for `VSYNC`.

### 1.2 Exact 800x480 LCD Timing Registers (`LcdPdd_LCD_Initialize`, `sub_c08f0f90`)

Recovered directly from `0xC08F0F90..0xC08F1008` (`r1 = 0x48050400` DISPC base):

| Register | Offset | Exact Value | Decoded Bitfields |
|---|---:|---:|---|
| `DISPC_CONTROL` | `+0x40` | `0x00018209` | `LCDENABLE=1`, `STNTFT=1` (active TFT), `TFTDATALINES=2` (**18-bit RGB666**), `GPOUT0=1`, `GPOUT1=1` (later `sub_c08ef444` sets bit 7 `OVERLAYOPTIMIZATION=1`) |
| `DISPC_CONFIG` | `+0x44` | `0x00001C00` | `TCKLCDENABLE=1` (bit 10), `TCKLCDSELECTION=1` (bit 11), `TCKDIGENABLE=1` (bit 12); `sub_c08ef444` ORs bit 3 (`0x8`, `FUNCGATED=1`) |
| `DISPC_DEFAULT_COLOR0` | `+0x4C` | `0x00000000` | Black background (`#000000`) |
| `DISPC_TRANS_COLOR0` | `+0x54` | `0x0000F818` | RGB565 transparent color key (`0xF818`) |
| `DISPC_TIMING_H` | `+0x64` | `0x05F05F3E` | `HSW = 0x3E + 1 = 63`, `HFP = 0x5F + 1 = 96`, `HBP = 0x5F + 1 = 96` (total line = `800 + 63 + 96 + 96 = 1055` pixels) |
| `DISPC_TIMING_V` | `+0x68` | `0x02100901` | `VSW = 0x01 + 1 = 2`, `VFP = 0x009 = 9`, `VBP = 0x021 = 33` (total frame = `480 + 2 + 9 + 33 = 524` lines) |
| `DISPC_POL_FREQ` | `+0x6C` | `0x00027000` | `IVS=1` (**VSYNC active-low**), `IHS=1` (**HSYNC active-low**), `IPC=1` (**PCLK active falling / sample rising**), `IEO=0` (**DE active-high**), `RF=0`, `ONOFF=1` (syncs driven on PCLK falling edge) |
| `DISPC_DIVISOR` | `+0x70` | `0x00010003` | `LCD = 1`, `PCD = 3` -> `PCLK = DSS1_ALWON_FCLK / 3` |
| `DISPC_SIZE_LCD` | `+0x7C` | `0x01DF031F` | `PPL = 0x31F + 1 = 800`, `LPP = 0x1DF + 1 = 480` |

**Pixel Clock & Refresh Rate Math:**
- OMAP3530 DPLL4 runs at `864 MHz` (`26 MHz * 2 * 216 / 13`).
- With standard `CM_CLKSEL_DSS.CLKSEL_DSS1 = 9`, `DSS1_ALWON_FCLK = 96.0 MHz`, yielding `PCLK = 96.0 MHz / 3 = 32.0 MHz` (`32,000,000 / (1055 * 524) = 57.89 Hz`).
- With `CLKSEL_DSS1 = 8` (`108 MHz`), `PCLK = 36.0 MHz` (`65.12 Hz`). Target mainline `panel-dpi` `clock-frequency` = **`33200000`** Hz (nominal 60.06 Hz, within `32.0..33.3 MHz` standard 800x480 WVGA TFT range; `[HW-VERIFY]` measure exact `CM_CLKSEL_DSS` at runtime on unit).

### 1.3 Pixel Format & Stride (`3200` Bytes Explained)

- `LcdPdd_GetMemory` (`sub_c08f1014`, `0xC08F1014`): returns WinCE VRAM physical base **`0x84000000`** (note: in Azera's `OEMAddressTable` physical `0x80000000` maps to virtual `0x84000000`), size **`0x00800000` (8 MiB)**.
- `LcdPdd_LCD_GetMode` (`sub_c08f1034`, `0xC08F1034`): returns `pixelFormat = 6` (`DISPC_PIXELFORMAT_RGB16` = **16-bit RGB565**, confirmed by `sub_c08e52c0`: `6 -> 16 bpp` and `omap3530_dss_renderer.cpp` `kFmtRgb16 = 0x6`), `width = 800 (0x320)`, `height = 480 (0x1E0)`.
- **Why Stride = `3200` bytes:** In `OMAPDisplayController::InitLCD` (`sub_c08ef444`, `0xC08EF48C`), `ddi.dll` explicitly overwrites the logical canvas width to `0x640` (**`1600` pixels**) while DISPC scans `800 x 480`. At 16-bit RGB565 (2 bytes/pixel), `1600 * 2 = 3200 bytes/row` (side-by-side dual-screen/virtual-width canvas; confirmed independently by `digen_touch.dll` `sub_c08413c8` which divides `cDisplayWidth` by 2 before placing calibration crosshairs!). Under Linux DRM/omapdrm, a standard `800 x 480` framebuffer uses natural stride (`1600` bytes for RGB565 or `3200` bytes for XRGB8888).

### 1.4 Digen LCD Module Communication Bus (Backlight + Touch + Version)

> **Critical Hardware Correction Verified from `ddi.dll`:** While earlier notes referenced McSPI3, `ddi.dll` (`GPEFlat::GPEFlat` at `0xC08E7164..0xC08E717C`) explicitly maps **`0x48098000` (OMAP3530 McSPI1)** (length `0x7C`), waits for `CM_IDLEST1_CORE` (`0x48004A20`) bit 18 (`ST_MCSPI1`), requests **INTC IRQ 65 (`0x41` = `MCSPI1_IRQ`)**, and programs **Channel 3 (`CS3`)** at offsets `0x68..0x78` (`CH3CONF`, `CH3STAT`, `CH3CTRL`, `TX3`, `RX3`)! This also matches `CERF` (`omap3530_mcspi1.h`: `0x48098000`, `ch=3`, `IRQ65`, `GPIO118`).

**Dual Transport Selection in `GPEFlat::GPEFlat` (`0xC08E7238..0xC08E7468`):**
1. **`Remote touch init` (`m_bRemoteTouch = 1`):** Attempts `CreateFileW(L"COM8:", ...)`. In the registry (`HKLM\Drivers\BuiltIn\SC16IS740`), `COM8:` is `sc16is740.dll` (`MemBase = 0x48098000` = McSPI1). If present, configures `38400 bps` (`0x9600` at `0xC08E72A8`), 8N1, and runs `DigenCOMMThreadTx` (`sub_c08e3e2c`) and `DigenCOMMThreadRx` (`sub_c08e3fb0`) exchanging the same 4-byte frames.
2. **`Normal touch init` (`m_bRemoteTouch = 0` — standard Azera HG headunit):** If `COM8:` fails to open, `ddi.dll` directly drives **McSPI1 Channel 3 (`0x48098000`) + GPIO118**:
   - **GPIO118 (`0x76`):** Configured via `GIO1:` `SetMode(118, 5)` (`0xC08E3CD4`). Per `gpio.dll` (`0xC07D23F4..0xC07D2468`), mode `5 = 0x01 | 0x04` = **Input + Falling-Edge IRQ** (`GPIO_OE=1`, `GPIO_FALLINGDETECT=1`). WinCE OAL IRQ = `246` (`0xF6 = 128 + 118`).
   - **McSPI1 Register Configuration (`sub_c08e3cbc`, `0xC08E3D10..0xC08E3DA8`):**
     - `MCSPI_MODULCTRL (+0x28)`: bit 2 cleared (Master, multi-channel)
     - `MCSPI_SYSCONFIG (+0x10) = 0x00000308` (`CLOCKACTIVITY=3`, `SIDLEMODE=1`)
     - `MCSPI_IRQENABLE (+0x1C)`: bit 14 (`0x4000` = `RX3_FULL`) enabled
     - **`MCSPI_CH3CONF (+0x68) = 0x00010FEC`**:
       - `CPOL=0`, `CPHA=0` (**SPI Mode 0**)
       - `CLKD = 0xB (11)` -> `48 MHz / 2^11 = 23,437.5 Hz` (~23.4 kHz SPI clock)
       - `EPOL = 1` (**Chip-select active LOW**)
       - `WL = 31` (**32-bit word length**, MSB-first)
       - `TRM = 0` (Full-duplex TX/RX)
       - `IS = 0`, `DPE0 = 1`, `DPE1 = 0` (**SPIDAT0 = MISO**, **SPIDAT1 = MOSI**)

### 1.5 Exact 32-Bit SPI1 ch3 / ExtEscape Packet Protocol

Recovered from `GPEFlat::DrvEscape` (`sub_c08e43dc`, `0xC08E43DC..0xC08E51E0`) and `Spi1RxThread` (`sub_c08e3bbc`, `0xC08E3BBC..0xC08E3CBC`):

| `ExtEscape` Code | Direction / Function | SPI1 ch3 TX Word (32-bit) | Handshake & RX Word (32-bit) |
|---:|---|---:|---|
| `0x00018A94` | **Set Backlight Brightness** (`DWORD` in `0x00..0xFF`) | `0x30000000 \| (val & 0xFF)` | Write-only (no reply expected) |
| `0x00018A95` | **Get Backlight Brightness** (`DWORD` out `0x00..0xFF`) | `0x10000000` | Wait for GPIO118 falling edge -> TX `0x80000000` -> RX `0x200000VV` (`val = VV`, 1000 ms timeout) |
| `0x00018A97` | **Register Touch Event Handle** (`HANDLE` in from `digen_touch.dll`) | *(local IPC)* | Stores `hTouchEvent` at `this+0x160`; `Spi1RxThread` posts `0xC1xxxxxx` / `0xC0xxxxxx` words via `SetEventData` |
| `0x00018A98` | **LCD Panel Control Command** (`DWORD` in `0x00..0xFF`) | `0x40000000 \| (val & 0xFF)` | Write-only (`0xC08E4C14..0xC08E4C2C`) |
| `0x00018A99` | **LCD Update / Special Cmd** (`DWORD` in `0x00..0xFF`) | `0xEE000000 \| (val & 0xFF)` | Write-only (`0xC08E4FE4..0xC08E5000`) |
| `0x00018A9A` | **LCD Micom Firmware Update Block** (128 bytes in) | 32 x 32-bit words + `(sum8 << 8)` | Checks `(rx & 0xFF) == 0x55` ACK, retries up to 10x |
| `0x00018A9B` | **Get LCD Micom Version** (wchar string out, `0x26` B) | `0x11000000` | GPIO118 -> TX `0x80000000` -> RX `0x12_YY_MM_DD` (`year=2000+b2`, `mon=b1`, `day=b0>>3`, `rev=b0&7`, formatted `"000.YYYY.MM.DD.RR."`) |
| `0x00018AAE` | **Get LCD Handler Version** (wchar string out, `0x26` B) | `0x13000000` | GPIO118 -> TX `0x80000000` -> RX `0x14_YY_MM_DD` (same format) |
| `0x00018AAD` | **Get HW Key** (32 bytes out from `0x400140BC`/`0x400140FC`) | *(OMAP SRAM/eFuse)* | Reads 7 words from `0x400140BC` + 1 word from `0x400140FC` |
| `0x00018AEF` / `0x00018AED` / `0x00018AEE` | **Get/Set Alpha Blending Opacity** | *(DISPC)* | Dispatches to `OMAPDisplayController` alpha registers |
| *(async IRQ)* | **Digen Touch Report** (unsolicited from LCD Micom) | `0x80000000` (on GPIO118 IRQ) | RX `0xC1_XX_XX_YY` (Pen Down) or `0xC0_XX_XX_YY` (Pen Up) |

---

## 2. Digen Touchscreen (`digen_touch.dll`)

### 2.1 Architecture & Hardware Interface

`digen_touch.dll` (43 `.pdata` functions, zero `CEDDK.dll` imports) is a pure WinCE MDD/PDD bridge that receives raw touch packets from `ddi.dll`:
1. In `sub_c0843090` (`0xC0843090..0xC0843204`), called by `TouchPanelEnable`:
   - Creates `hTouchEvent` (`CreateEventW`),
   - Calls `ExtEscape(GetDC(NULL), 0x00018A97, 4, &hTouchEvent, 0, NULL)` (`0xC08430CC`) to register the event with `ddi.dll`.
2. When the Digen LCD Micom detects a touch event, it asserts **GPIO118 (falling edge)**; `ddi.dll`'s `Spi1RxThread` clocks **`0x80000000`** over **McSPI1 ch3** (23.4 kHz, Mode 0, 32-bit), receives the 32-bit touch word, and signals `hTouchEvent` via `SetEventData(hTouchEvent, word)`.
   - On `Remote touch` variants (`COM8:` / SC16IS740 at 38400 baud), `DigenCOMMThreadRx` (`sub_c08e3fb0`, `0xC08E4020..0xC08E4090`) reads 4 bytes `[b0, b1, b2, b3]` and packs them big-endian into the identical 32-bit word `(b0<<24)|(b1<<16)|(b2<<8)|b3`.

### 2.2 Exact 32-Bit Touch Packet Bit-Packing (`sub_c0841350`, `0xC0841350..0xC08413B4`)

```
Bit:   31      24 23 22 21 20 19 18 17 16 15            8 7             0
      +----------+-----+-----+-----+-----+---------------+---------------+
Word: |  STATUS  |  0  |X[9:8]|  0 |Y[9:8]|    X[7:0]    |    Y[7:0]     |
      +----------+-----+-----+-----+-----+---------------+---------------+
       Byte 0            Byte 1               Byte 2          Byte 3
```
- `STATUS = (word >> 24) & 0xFF`:
  - `0xC1` = **Pen DOWN** (`TouchSampleValidFlag | TouchSampleDownFlag = 0x03`)
  - `0xC0` = **Pen UP** (`TouchSampleValidFlag = 0x01`)
- `raw_x = (((word >> 20) & 0x3) << 8) | ((word >> 8) & 0xFF)` (**10-bit unsigned, `0..1023`**)
- `raw_y = (((word >> 16) & 0x3) << 8) | (word & 0xFF)` (**10-bit unsigned, `0..1023`**)

### 2.3 Jitter Filter, Polling Timeout, and Factory Calibration

- **Jitter deadband** (`sub_c084269c`, `0xC0842774..0xC08427A4`): while pen is held down, if `|prev_x - raw_x| < 6` AND `|prev_y - raw_y| < 8`, the previous `(prev_x, prev_y)` is retained to suppress resistive ADC noise.
- **Pen-down timeout** (`0xC08427E4..0xC08427F4`): `WaitForSingleObject` timeout switches from `INFINITE` (`0xFFFFFFFF`) when pen-up to **`100 ms` (`0x64`)** when pen-down.
- **Device caps** (`sub_c0841498`, `0xC08414E8..0xC0841508`): sample rates `150 Hz` (`0x96`) low/high, `90 Hz` (`0x5A`) current; `5` calibration points.
- **Factory `CalibrationData` recovered from `default.hv`:**
  `"421,405 185,180 189,635 661,640 656,177"` corresponding to the 5 screen targets (using halved virtual width `1600/2 = 800`, height `480`, offsets `W/5 = 160`, `H/5 = 96`):
  - Center `(400, 240)` -> raw `(421, 405)`
  - Top-Left `(160, 96)` -> raw `(185, 180)`
  - Bottom-Left `(160, 384)` -> raw `(189, 635)`
  - Bottom-Right `(640, 384)` -> raw `(661, 640)`
  - Top-Right `(640, 96)` -> raw `(656, 177)`
  - Derived linear mapping for `800 x 480`: `x_min ≈ 25, x_max ≈ 817` (`dx ≈ 474` for `480 px`), `y_min ≈ 28, y_max ≈ 786` (`dy ≈ 459` for `288 px`).

---

## 3. Rear-View Camera & Analog Video Decoder (`camera.dll`)

### 3.1 Video Decoder Hardware (**Analog Devices ADV7180**, NOT TVP5146/TW9910)

Although `camera.dll` retains legacy TVP5150 helper functions, the active decoder selector at `0xC08850BC` is hardcoded to **`2` (`ADV7180`)**.
- **I2C Bus:** OMAP3530 **I2C2** (`0x48072000`, opened via `I2COpen(OMAP_DEVICE_I2C2 = 0x0F)` at `0xC08821F4`).
- **7-bit I2C Slave Address:** **`0x21`** (`mov r1, #0x21` -> `I2CSetSlaveAddress` at `0xC0884088` and `0xC08840FC`; 8-bit write `0x42`, read `0x43`).
- **Control GPIOs** (`ResetADV7180` `sub_c0883f98` at `0xC0883FC4..0xC0884028` and `CAM_Close` at `0xC0882700..0xC0882748`):
  - **GPIO186 (`0xBA`):** `PWRDWN_N` (active-low power-down; driven HIGH to enable, LOW in `CAM_Close`).
  - **GPIO149 (`0x95`):** `RESET_N` (active-low reset; `ResetADV7180` drives `HIGH -> 5ms -> LOW -> 15ms -> HIGH -> 20ms`).
- **Exact ADV7180 I2C Init Tables (`0xC08850D8` Input 0 / `0xC08850F0` Input 1):**
  - Input 0 (CVBS AIN1, rear camera): `0x00=0x00`
  - Input 1 (CVBS AIN4, AUX video): `0x00=0x03`
  - Common sequence: `(0x04, 0x57)`, `(0x17, 0x41)`, `(0x31, 0x02)`, `(0x3D, 0xA2)`, `(0x3E, 0x6A)`, `(0x3F, 0xA0)`, `(0x58, 0x01)`, `(0x0E, 0x80)`, `(0x55, 0x81)`, `(0x0E, 0x00)`, `Sleep(100)`, `(0x0F, 0x40)`, `Sleep(350)`.
- **Standard Auto-Detection (`0xC08841D8..0xC08842F4`):** Polls `STATUS1 (0x10)`, `STATUS2 (0x12)`, `STATUS3 (0x13)` up to 50x (10 ms interval) requiring 3 identical locked reads:
  - **NTSC:** `STATUS1 == 0x0D && STATUS2 == 0x00 && (STATUS3 & 0x7F) == 0x69`
  - **PAL:** `STATUS1 == 0x4D && STATUS2 == 0x00 && STATUS3 == 0xED`
- **Image Control IOCTLs (`CAM_IOControl`, `0xC0882B48..0xC0882CD4`):** Brightness (`0x0A`), Contrast (`0x08`), Hue (`0x0B`), Saturation Cb/Cr (`0xE3`/`0xE4`), Status1 (`0x10`).

### 3.2 OMAP3530 ISP / CCDC Configuration & Zero-Copy VID2 Overlay Path

Recovered from `sub_c0881e60`, `sub_c0884540`, `sub_c0884738`:
- **MMIO Mapped:**
  - `0x480BC000` (len `0x100`): OMAP3530 **ISP** top (`ISP_CTRL +0x40 = 0x80050100`, `ISP_IRQ0ENABLE +0x0C = 0x7F113911`)
  - `0x480BC600` (len `0x100`): **ISP_CCDC**
  - `0x48004F00` (len `0x50`): **CM_CAM** (`CM_FCLKEN_CAM |= 1`, `CM_ICLKEN_CAM |= 1`)
  - `0x48050400` (len `0x400`): **DISPC**
- **ISP Interrupt:** OMAP3530 INTC **IRQ 24** (`CAM_IRQ0`, registry `HKLM\Drivers\BuiltIn\CAMERA | Irq = 24`).
- **Input Format (`sub_c0884540`):**
  - **ITU-R BT.656 8-bit embedded syncs:** `CCDC_REC656IF (+0x50) = 0x1`, `CCDC_SYN_MODE (+0x08)` sets `INPMOD = 2` (YCbCr 8-bit), `FLDMODE = 1` (interlaced), `DATSIZ = 7` (8-bit), `PACK8 = 1` (bit 11), `WEN = 1` (bit 17), `VDHDEN = 1` (bit 16), `FLDPOL = 1` (bit 4).
  - `CCDC_CCDCFG (+0x54)`: sets `VDLC` (bit 15) and `Y8POS` (bit 11, Y/C swap -> UYVY/YUYV).
  - `CCDC_SDOFST (+0x28) = 0x0249` (standard interlaced 2-line field deinterleaving stride).
  - Accepted resolutions (`0xC088285C..0xC08828CC`): `720 x 507` (`0x2D0 x 0x1FB`, NTSC) or `720 x 576` (`0x2D0 x 0x240`, PAL), 16-bit YUV422 (`HSIZE_OFF = 720 * 2 = 1440`).
- **Zero-Copy Overlay Path (`0xC088298C..0xC0882998`):**
  - `CAM_IOControl(0x01010410)` reads **`DISPC + 0x14C` (`DISPC_VID2_BA0`)** and programs that physical framebuffer address directly into `CCDC_SDR_ADDR (+0x2C)`! Thus rear-view camera frames DMA directly into the DISPC VID2 hardware video overlay layer.
  - Reverse-gear trigger itself is signaled via Vehicle Micom (`UART1 / MIM1:` -> application layer opens `CAM1:` and enables the VID2 overlay).

---

## 4. External GPMC 16550 UARTs (`quart.dll`)

### 4.1 GPMC Chip-Select Base Addresses, Stride, and IRQs

Recovered from `platform-registry-readable.txt` (lines 329–364) and `quart.dll` (`sub_c0861b30`, `sub_c0861d4c`, `sub_c08630c8`):

| WinCE Port | Registry Key | Physical Base (GPMC CS) | MemLen | Reg Stride | WinCE IRQ | OMAP GPIO IRQ | GPIO Trigger Mode (`gpio.dll`) | Function / Attached Peer |
|---|---|---:|---:|---:|---:|---:|---|---|
| `COM4:` | `BuiltIn\Uart4` | `0x18000000` | `0x100` | **2 bytes (`reg-shift = <1>`)** | `156` (`128+28`) | **GPIO28** | Mode `3` (**Rising Edge**) | Parrot CK5050P Bluetooth / HFP |
| `COM5:` | `BuiltIn\Uart5` | `0x18200000` | `0x100` | **2 bytes (`reg-shift = <1>`)** | `157` (`128+29`) | **GPIO29** | Mode `3` (**Rising Edge**) | GPS / Auxiliary serial |
| `COM6:` | `BuiltIn\Uart6` | `0x18400000` | `0x100` | **2 bytes (`reg-shift = <1>`)** | `169` (`128+41`) | **GPIO41** | Mode `3` (**Rising Edge**) | Auxiliary / CNS port 3 |

- **Parrot CK5050P Reset Pin:** **GPIO92** (active-low `RESET_N`, output, verified in Revenant `pinmap` / `devicetree.dts`).
- **Register Layout (16550 compatible, 2-byte stride):**
  - `+0x00`: RBR / THR / DLL
  - `+0x02`: IER / DLH
  - `+0x04`: IIR / FCR (and EFR when `LCR == 0xBF`)
  - `+0x06`: LCR (`0x80` = DLAB)
  - `+0x08`: MCR (`0x80` = prescaler `/4` cleared by `quart.dll`)
  - `+0x0A`: LSR
  - `+0x0C`: MSR
  - `+0x0E`: SPR

### 4.2 Clock Frequency & Baud Divisor Math (`sub_c0861b30`, `0xC0861B30..0xC0861BF4`)

- **`GetDeviceRegistryParams` table (`0xC08612D0`, entry `[6]` `"Frequency"`):** Default crystal frequency = **`18,432,000 Hz` (`0x01194000`, 18.432 MHz)**!
- **Divisor formula:**
  ```c
  prescaler = (MCR & 0x80) ? 4 : 1;   // quart.dll clears MCR[7], so prescaler = 1
  divisor   = (Frequency / prescaler) / (16 * baud);
  // Valid baud range checked at 0xC0861B58: 300 .. 3,686,400 bps (0x12C .. 0x384000)
  // Examples at 18.432 MHz: 115200 -> 10 (0x000A), 38400 -> 30 (0x001E), 9600 -> 120 (0x0078)
  ```
- **DUART vs CNS FPGA/ASIC Probe (`sub_c0861d4c`, `0xC0861D4C..0xC0861EC4`):**
  - Maps `0x18000000` (len `0x40`), reads `LCR (+0x06)`. If `LCR == 0x1D`, selects `"Duart Mode"` immediately.
  - Otherwise maps GPMC (`0x6E000000`), temporarily writes `GPMC_CONFIG4_3 (+0xFC) = 0x18091809`, probes CNS ID registers at `+0x22` / `+0x24` (`(r22 ^ r24) & 0xF000 == 0x6000`). On standard Azera HG (no CNS FPGA), open-bus read selects **`"Duart Mode_2"`** (standard 16550/16C75x DUART/QUART!). Note: in `sub_c0862074` (`0xC0862090..0xC08620B8`), when DUART mode (`0`) is active, `quart.dll` gates `0x18400000` and `0x18600000` unless CNS mode is detected — `[HW-VERIFY]` confirm whether physical hardware has a 2-channel DUART (COM4/COM5) or 4-channel QUART (COM4/COM5/COM6). All three nodes are described in the DT with `uart6` clearly annotated.

---

## 5. Summary of Physical Hardware Verification TODOs (`[HW-VERIFY]`)

1. Measure exact boot-time `CM_CLKSEL_DSS` (`0x48004E40`) value on physical unit to confirm `32.0 MHz` vs `33.2 MHz` PCLK.
2. Confirm whether physical unit uses direct **McSPI1 ch3 + GPIO118** (`Normal touch`) or **SC16IS740 (`COM8:`)** (`Remote touch`) — both share `0x48098000` and the identical 4-byte protocol.
3. Confirm physical touch calibration bounds (`x_min/x_max`, `y_min/y_max`) against recovered factory `CalibrationData`.
4. Confirm whether `0x18400000` (`COM6:`) is populated on the physical board (2-port DUART vs 4-port QUART).
5. Merge full pad-mux (`PADCONF` `0x48002030..0x48002264`) table from `padconf-pinmux.json` into `omap3-hyundai-azera-hg.dts`.
