# Hyundai Azera HG (2013) Audio Subsystem & NXP SAF7730 / AKM AK5701 Hardware Specification

**Target Platform:** 2013 Hyundai Azera HG (HACO Gen2.0, TI OMAP3530 Cortex-A8, WinCE 6.0 ARMv7)  
**Primary Binary Evidence:** `saf7730wav.dll` (`ImageBase = 0xC0870000`, 229 `.pdata` functions, 48 IAT thunks), `mcbsp.dll` (`ImageBase = 0xC0830000`), `platform-registry-readable.txt`, and verified Micom `0xD0` sound control evidence (`usb-sky-menu/source-replacement/runtime/sound.c`, `analysis/radio-re/RADIO-ADAPTER-EVIDENCE.md`).

---

## 1. Executive Summary & Architectural Discovery

Static reverse-engineering of all 229 `.pdata` functions and all 48 COREDLL/CEDDK imports of `saf7730wav.dll` establishes a decisive architectural fact for Linux Path B:

1. **The NXP SAF7730 Audio DSP is NOT controlled over OMAP3530 I2C by `saf7730wav.dll` (or any other WinCE DLL in `\Windows\`).**
   - `saf7730wav.dll` contains **zero I2C references**: it does not open `I2C1:`/`I2C2:`/`I2C3:`/`IIC1:`/`IIC2:`/`IIC3:` and does not map OMAP3530 I2C1 (`0x48070000`), I2C2 (`0x48072000`), or I2C3 (`0x48060000`).
   - A full scan of all DLLs under `analysis/firmware/os-extracted/fs/Windows/` confirms only `saf7730wav.dll` references `7730` or `5701`.
   - **SAF7730 master volume (0..63), mute, audio source switching (Radio / CD / AV / USB / BT / Nav), and DSP tone/fader/balance are controlled by the Hyundai Micom MCU over UART1 (`MIM1:`) device ID `0xD0`** (verified independently in `LibSound` and `sound.c`: `D0 01 49` status query, `D0 03 A1 <vol> 01` volume set, `D0 02 A2 <mute>` mute set, `D0 0D 59 <vol> <mute> ...` status report).
2. **`saf7730wav.dll` is a direct-MMIO dual-McBSP + McSPI1 + GPIO audio streaming driver:**
   - It **bypasses `mcbsp.dll` (`MCP1:`/`MCP2:`/`MCP3:`)** completely and directly maps **OMAP3530 McBSP1 (`0x48074000`)** and **McBSP2 (`0x49022000`)** via `MmMapIoSpace`, driving them with three OMAP3530 SDMA channels (`DmaAllocateChannel`).
   - **Two stereo I2S playback streams into NXP SAF7730:**
     - `waveOut` device `0` (Main / Media Audio) → **McBSP1 TX** (`0x48074000`, SDMA req `31`), I2S Master clocked from external **`MCBSP_CLKS` = 11.2896 MHz** (`CONTROL_DEVCONF0` bit 2 = `1`).
     - `waveOut` device `1` (Secondary / Nav-TTS / System Prompts) → **McBSP2 TX** (`0x49022000`, SDMA req `33`), I2S Master clocked from internal **`PER_96M_FCLK` = 96 MHz** with hardcoded divisor `CLKGDV = 67` (`div = 68` → `44,117.65 Hz`).
   - **One microphone capture stream from an AKM AK5701 stereo ADC:**
     - `waveIn` device `0` (Microphone / Voice Recognition / BT) → **McBSP1 RX** (`0x48074000`, SDMA req `32`), I2S **Slave** receiving bit/frame clocks from the **AKM AK5701** ADC (configured as I2S Master).
     - The **AKM AK5701** is directly controlled by `saf7730wav.dll` over **OMAP3530 McSPI1 CS0 (`0x48098000`, 3.0 MHz, 16-bit, SPI Mode 0, TX-only)** with active-low power-down/reset on **OMAP3530 GPIO 27 (`0x1B`)** via `GIO1:`.

---

## 2. WinCE Registry Configuration (`platform-registry-readable.txt`)

### 2.1 Active Wave Driver (`WAV1:`)
```ini
[HKLM\Drivers\BuiltIn\WaveDev]
Prefix      = "WAV"
Dll         = "saf7730wav.dll"
Index       = 1
Order       = 65
Priority256 = 98
IClass      = "{A32942B7-920C-486b-B0E6-92A702A99B35}"

[HKLM\Drivers\Active\41]
Name        = "WAV1:"
Key         = "Drivers\BuiltIn\WaveDev"
BusName     = "InternalPhase2_0_33_0"
```

### 2.2 Co-Resident TI BSP McBSP Drivers (`mcbsp.dll` — NOT used by `saf7730wav.dll`)
The platform registry also loads `mcbsp.dll` at `Order = 19` for `MCP1:` (`0x48074000`, SDMA TX=31/RX=32), `MCP2:` (`0x49022000`, SDMA TX=33/RX=34), and `MCP3:` (`0x49024000`, SDMA TX=17/RX=18). However, `saf7730wav.dll` loads at `Order = 65`, never opens `MCP1:`/`MCP2:`/`MCP3:`, and directly maps McBSP1 (`0x48074000`) and McBSP2 (`0x49022000`) registers via `MmMapIoSpace` (`sub_c0878b14` @ `0xC0878B14` and `sub_c08776d8` @ `0xC08776D8`). `MCP3` (`0x49024000`) is untouched by `saf7730wav.dll`.

### 2.3 I2C Buses in Registry (For Completeness)
`IIC1:` (`0x48070000`, TWL4030 PMIC), `IIC2:` (`0x48072000`), and `IIC3:` (`0x48060000`) are loaded via `drv_i2c.dll` (`Order = 16`) and `i2cproxy.dll` (`Order = 256`). None are accessed by `saf7730wav.dll`.

---

## 3. OMAP3530 Clocks, Pin-Mux & MMIO Map (`sub_c0878b14` @ `0xC0878B14`)

`HardwareContext::Init` (`sub_c08789e8` @ `0xC08789E8`) calls `sub_c0878b14`, which maps and configures the following OMAP3530 physical regions (all `MmMapIoSpace(..., FALSE)` uncached):

| Physical Base | Length | Mapped Field (`this+off`) | Purpose & Exact Register Writes Verified |
|---|---|---|---|
| `0x48004A00` | `0x50` | `[r5, #0x34]` | **CM_CORE**: sets bit 9 (`0x00000200` = `EN_MCBSP1`) in `CM_FCLKEN1_CORE` (`+0x00`), `CM_ICLKEN1_CORE` (`+0x10`), and `CM_AUTOIDLE1_CORE` (`+0x30`) (`0xC0878BCC..0xC0878C00`). |
| `0x48005000` | `0x50` | `[r5, #0x38]` | **CM_PER**: sets bit 0 (`0x00000001` = `EN_MCBSP2`) in `CM_FCLKEN_PER` (`+0x00`), `CM_ICLKEN_PER` (`+0x10`), and `CM_AUTOIDLE_PER` (`+0x30`) (`0xC0878C04..0xC0878C30`). |
| `0x48074000` | `0xC4` | `[r5, #0x3C]` (and `[r4, #0x178]`) | **OMAP3530 McBSP1** register block (TX → SAF7730 Main I2S; RX ← AK5701 ADC). |
| `0x49022000` | `0xC4` | `[r5, #0x40]` (and `[r4, #0x17C]`) | **OMAP3530 McBSP2** register block (TX → SAF7730 Secondary/Nav I2S). |
| `0x48002030` | `0x5CC` | `[r5, #0x44]` | **SCM PADCONF**: accesses `[+0x160]` = PA **`0x48002190`** (low 16 bits = `CONTROL_PADCONF_MCBSP1_DX`). Writes `0x010C` (MUXMODE=4 GPIO_158 + PullDown + InputEnable) before configuring McBSP1 TX (`0xC0878CBC..0xC0878CC4`) to suppress startup pops/glitches, then writes `0x0008` (MUXMODE=0 `MCBSP1_DX` + PullDown) after TX enable (`0xC0878FD4..0xC0878FE0`). |
| `0x48002270` | `0x7F98` | temp, then unmapped | **SCM `CONTROL_DEVCONF0`** at `+0x04` = PA **`0x48002274`**: sets bit 2 (`0x04` = `MCBSP1_CLKS`) (`0xC0878C60..0xC0878C6C`), routing the external **`MCBSP_CLKS` (11.2896 MHz)** clock pin to McBSP1 SRG. Bit 6 (`MCBSP2_CLKS`) is NOT set, so McBSP2 stays on internal `PER_96M_FCLK` (96 MHz). |
| `0x48098000` | `0x7C` | `0xC087B164` (`[g_ak5701+0x14]`) | **OMAP3530 McSPI1** (mapped lazily in `AK5701ControlInit` @ `0xC0879420`), Channel 0 driving AKM AK5701 3-wire SPI. |

---

## 4. McBSP1 & McBSP2 I2S Format, Clocks & SDMA Configuration

### 4.1 Playback: McBSP1 TX (`uDeviceId = 0`) & McBSP2 TX (`uDeviceId = 1`)
Configured in `sub_c0878ca0(ctx, hEvent, is_input=0, uDeviceId, sample_rate)` (`0xC0878CA0..0xC0878E6C`). Invalid `uDeviceId` (`!= 0 && != 1`) logs `L"WAV:Standard AVN System is not support audio device %d uDeviceId"` and returns `0`.

| Register | Offset | Exact Value Written | Bitfield Decode & Hardware Meaning |
|---|---|---|---|
| `PCR` | `+0x48` | `0x00000A02` | `FSXM=1` (Master FSX), `CLKXM=1` (Master CLKX), `SCLKME=0` (use CLKS/internal), `FSXP=0` (FSX active high), `CLKXP=1` (TX data driven on falling edge of CLKX — standard I2S). |
| `XCR1` | `+0x24` | `0x000000A0` | `XFRLEN1=0` (1 word/frame), `XWDLEN1=5` (**32-bit word** carrying stereo 16-bit L+R packed into one 32-bit `DXR_REG` write). |
| `XCR2` | `+0x20` | `0x00000001` | `XPHASE=0` (single-phase), `XDATDLY=1` (**1-bit I2S data delay** after FSX edge). |
| `SRGR2` | `+0x28` | `0x0000101F` | `FPER=31` (**32 BCLKs per stereo frame**), `FSGM=1` (FSX generated by SRG), `CLKSM=0` (clock source = `MCBSPx_CLKS`), `GSYNC=0`. |
| `SRGR1` (McBSP1) | `+0x2C` | `0x0F00 \| CLKGDV` | `FWID=15` (16 BCLKs high / 16 BCLKs low = 50% duty L/R clock). `CLKGDV = ((11,289,600 / (fs * 32)) - 1) & 0xFF` (`0xC0878D80`: `0x00AC4400 = 11,289,600 Hz`). At `44100 Hz`: `CLKGDV = 7` (`SRGR1 = 0x0F07`, exact `BCLK = 1.4112 MHz`, `LRCK = 44,100.00 Hz`). |
| `SRGR1` (McBSP2) | `+0x2C` | `0x00000F43` | `FWID=15`, **hardcoded `CLKGDV = 0x43` (67 → divisor 68)** (`0xC0878DA8`). With `PER_96M_FCLK = 96 MHz`: `BCLK = 1.41176 MHz`, **`LRCK = 44,117.65 Hz`** (+0.04% of 44.1 kHz). |
| `XCCR` | `+0xAC` | `0x00000008` | `XDMAEN=1` (TX DMA request enabled). |
| `THRSH2` | `+0x90` | `0x00000000` | TX FIFO threshold = 0 (1-word request). |
| `SPCR2` | `+0x10` | `0x000000C0` → `Sleep(1)` → `0x000000C1` | `GRST=1, FRST=1`, waits 1 ms, lazily ensures AK5701 initialized (`0xC0878E18..0xC0878E5C`), then sets `XRST=1` to release TX from reset. |

> **Side-effect on first TX start (`0xC0878E18..0xC0878E5C`):** If `[r5, #0x30] == 0` (AK5701 not yet initialized) or `AK5701MicGainStatus` changed, the TX setup path also invokes `sub_c08797e8(2, 3)` + `sub_c0879940(2)` (16 kHz AK5701 init) and records `16000` (`0x3E80`) at `[r5, #0x28]`.

### 4.2 Capture: McBSP1 RX (`waveIn` dev 0 ← AKM AK5701)
Configured in `sub_c0878ca0` when `is_input != 0` (`0xC0878E88..0xC0878FC0`):

1. First checks if capture `sample_rate` or `AK5701MicGainStatus` changed (`0xC0878E88..0xC0878EEF`).
   - If `sample_rate == 11025 Hz` (`0x2B11`, `0xC0878EBC..0xC0878ECC`), selects AK5701 `fs_code = 5` (11.025 kHz); for all other rates (including 16 kHz `0x3E80`), selects `fs_code = 2` (16 kHz).
   - Calls `sub_c08797e8(fs_code, 3)` (I2S master init) and `sub_c0879940(fs_code)` (differential mic input + gain).
2. Programs McBSP1 RX registers (`[r5, #0x3C]` = `0x48074000`):

| Register | Offset | Exact Value / Modification | Bitfield Decode & Hardware Meaning |
|---|---|---|---|
| `PCR` | `+0x48` | RMW: `\|= 0x1`, `&= ~0x504` | `CLKRM=0` (**RX Clock Slave**), `FSRM=0` (**RX Frame-Sync Slave**), `FSRP=0` (FSR active high), `CLKRP=1` (sample RX data on rising edge of CLKR). Clocks are driven by AK5701 I2S Master. |
| `RCR1` | `+0x1C` | `0x00000040` | `RFRLEN1=0` (1 word), `RWDLEN1=2` (**16-bit** Phase 1 word). |
| `RCR2` | `+0x18` | `0x00008041` | `RPHASE=1` (**dual-phase** stereo), `RFRLEN2=0` (1 word), `RWDLEN2=2` (**16-bit** Phase 2 word), `RDATDLY=1` (**1-bit I2S delay**). |
| `RCCR` | `+0xB0` | `0x00000808` | `RFULL_CYCLE=1` (bit 11), `RDMAEN=1` (bit 3, RX DMA enabled). |
| `THRSH1` | `+0x94` | `0x00000000` | RX FIFO threshold = 0. |
| `SPCR1` | `+0x14` | `0x00004001` | `RJUST=2` (bits 14:13 = `10b`, left-justify & zero-fill), `RRST=1` (enable RX). |

### 4.3 SDMA Channels & Buffer Geometry (`sub_c0877624` & `sub_c08776d8`)
Physical buffers are allocated via `AllocPhysMem` in `sub_c0877624` (`0xC0877624`):
- **Output DMA pool**: `0x8200` bytes (33,280 bytes), split into two contiguous **`0x4100`-byte (16,640-byte)** ring buffers:
  - `[0x0000..0x40FF]` → McBSP1 TX (`uDeviceId = 0`)
  - `[0x4100..0x81FF]` → McBSP2 TX (`uDeviceId = 1`)
- **Input DMA pool**: `0x4100` bytes (16,640 bytes) → McBSP1 RX (`waveIn` dev 0).

Three SDMA channels are allocated in `sub_c08776d8` (`0xC08776D8..0xC0877A40`), each self-linked (`CLNK_CTRL = ch_id | 0x8000`) for continuous circular ping-pong DMA with half-frame + full-frame interrupts (`CICR = 0x000E` = `DROP_IE | HALF_IE | FRAME_IE`):

| Stream | Direction | OMAP3530 SDMA Sync Request | Peripheral FIFO PA | Element Size (`CSDP`) | `CEN` / `CFN` | Half-Buffer (Period) | Interrupt Thread |
|---|---|---|---|---|---|---|---|
| `waveIn` dev 0 (Mic) | McBSP1 RX → RAM | **`32` (`0x20`)** (`MCBSP1_DMA_RX`) | `0x48074000` (`DRR`) | 32-bit (`0x2`) | `0x1040` / `1` | `0x2080` B (8,320 B) | `sub_c087803c` |
| `waveOut` dev 0 (Main) | RAM → McBSP1 TX | **`31` (`0x1F`)** (`MCBSP1_DMA_TX`) | `0x48074008` (`DXR`) | 32-bit (`0x2`) | `0x1040` / `1` | `0x2080` B (8,320 B, ~47.2 ms @ 44.1 kHz) | `sub_c0878148` |
| `waveOut` dev 1 (Nav/Sys) | RAM → McBSP2 TX | **`33` (`0x21`)** (`MCBSP2_DMA_TX`) | `0x49022008` (`DXR`) | 32-bit (`0x2`) | `0x1040` / `1` | `0x2080` B (8,320 B, ~47.2 ms @ 44.1 kHz) | `sub_c0878264` |

*(Static SDMA templates verified at `0xC087B0D4` [TX: `CSDP=0x2`, `CCR=0x04001040`, `CICR=0x0E`] and `0xC087B104` [RX: `CSDP=0x2`, `CCR=0x05004040`, `CICR=0x0E`].)*

---

## 5. AKM AK5701 Stereo Microphone ADC (McSPI1 + GPIO 27)

### 5.1 Hardware Bus & Reset Pin (`AK5701ControlInit` @ `0xC0879410`)
- **SPI Controller:** OMAP3530 **McSPI1**, PA **`0x48098000`**, Channel 0 (`CS0`).
  - `MCSPI_CH0CONF` (`+0x2C`) = **`0x000127D0`**:
    - `PHA = 0`, `POL = 0` (**SPI Mode 0**, CPOL=0, CPHA=0)
    - `CLKD = 4` (clock divider `2^4 = 16` → `48 MHz / 16 = 3.0 MHz`)
    - `EPOL = 1` (chip select active-low)
    - `WL = 15` (**16-bit SPI word length**)
    - `TRM = 2` (transmit-only)
    - `DPE0 = 1, DPE1 = 0, IS = 0` (transmit on `SPI1_SIMO`)
  - `MCSPI_IRQSTATUS` (`+0x18`) cleared with `0x0F`, `MCSPI_IRQENABLE` (`+0x1C`) bits `[3:0]` cleared, `MCSPI_CH0CTRL` (`+0x34`) = `0x01` (channel enable).
- **Reset / Power-Down GPIO (`GIO1:`):**
  - Opens `L"GIO1:"` via `sub_c0875240` (`0xC0875240`), queries internal GPIO vtable via `DeviceIoControl(h, 0x00220400, guid_112627a0..., 16, &vtbl, 0x2C)`.
  - Uses **OMAP3530 GPIO 27 (`0x1B`)**:
    - `AK5701ControlInit` (`0xC0879480..0xC0879494`): configures GPIO 27 as output (`vtbl[+0x10](ctx, 27, 0)`).
    - `sub_c08797e8` (`0xC0879804..0xC0879840`): pulses AK5701 `PDN` reset: `ClrBit(27)` → `Sleep(1 ms)` → `SetBit(27)` → `Sleep(1 ms)`.

### 5.2 SPI Wire Frame Format (`AK5701::UpdateRegister` @ `0xC087967C`)
For register index `reg` in **`0x10..0x1E`** (shadowed in RAM at `0xC087B150[0..14]`):
```text
word16 = ((0xA0 | (reg & 0x1F)) << 8) | reg_val
       = ((0xB0 + (reg - 0x10)) << 8) | reg_val
```
Written directly to `MCSPI_TX0` (`0x48098038`), polling `MCSPI_CH0STAT` (`0x48098030`) until `(stat & 0x06) == 0x06` (`TXS | EOT`), with a 10,000-iteration timeout logging `L"Spi Tx Wait Timeout!!"`.

### 5.3 Verified AK5701 Register Initialization & Mic Gain Sequence
Initial shadow table (`AK5701ControlInit`, `0xC0879498..0xC0879514`):
`0x10=0x00, 0x11=0x24, 0x12=0x00, 0x13=0x01, 0x14=0x23, 0x15=0x1F, 0x16=0x00, 0x17=0x01, 0x18=0x91, 0x19=0x91, 0x1A=0x00, 0x1B=0xE1, 0x1C=0x00, 0x1D=0xA0, 0x1E=0x00`.

**Sequence 1 (`sub_c08797e8(fs_code, dif=3)` @ `0xC08797E8`) — Power/PLL/Master I2S Init:**
1. Pulse GPIO 27 low (1 ms), then high (1 ms).
2. Write `0x11 = 0x13` (`SPI16 = 0xB113`) — PLL / Master Mode enable (`MS=1`).
3. Write `0x15 = 0x10 | (fs_code & 0x0F)` (e.g. `0x12` for 16 kHz → `SPI16 = 0xB512`; `0x15` for 11.025 kHz → `SPI16 = 0xB515`).
4. Write `0x14 = 0x23` (`SPI16 = 0xB423`) — Audio Interface Format `DIF[1:0] = 3` (I2S).
5. Write `0x10 = 0x04` (`SPI16 = 0xB004`) — `PMVCM = 1` (VCOM power-up).
6. Write `0x16 = 0x04` (`SPI16 = 0xB604`) — Mode Control 3.
7. `Sleep(40 ms)` (`0x28`).

**Sequence 2 (`AK5701MicInputInit(fs_code)` @ `0xC0879940`) — Differential Mic & Gain:**
1. If `reg[0x15] & 0x0F` differs from `fs_code`, update `0x15`.
2. Write `0x12 = 0x1C` (`SPI16 = 0xB21C`) — Differential microphone input routing (`L"Differential"`).
3. Write `0x13 = (reg[0x13] & 0xFC) | gain_bits` (`SPI16 = 0xB300 / 0xB301 / 0xB302`):
   - `gain == 0 dB` → `gain_bits = 0` (`0x00`)
   - `gain == 15 dB` (`0x0F`, default at `0xC087B134`) → `gain_bits = 1` (`0x01`)
   - `gain == 30 dB` (`0x1E`) → `gain_bits = 2` (`0x02`)
4. Write `0x19 = 0x91` (`SPI16 = 0xB991`) and `0x18 = 0x91` (`SPI16 = 0xB891`) — Rch & Lch digital input volume (0 dB nominal).
5. Write `0x10 = (reg[0x10] & 0xFC) | 0x01` → `0x05` (`SPI16 = 0xB005`) — `PMADL = 1` (Left ADC power-up + `PMVCM = 1`).
6. Call `WaitForAmpInit` (`sub_c087953c` @ `0xC087953C`) — sleeps `(N_cycles / fs_khz) + 1` ms based on `reg[0x15]` HPF bits `[7:6]` (`0xC10`, `0x610`, or `0x310` samples) and `fs_code` (`0..7, 10, 11, 14, 15`).

---

## 6. Supported PCM Formats & `WAV_IOControl` Contract (`0xC0875918`)

### 6.1 Software Mixer / Resampler Format Envelope (`sub_c08725b8` @ `0xC08725B8`)
- `wFormatTag == 1` (`WAVE_FORMAT_PCM`) (or `0x3000` MIDI bypass in `sub_c087267c`)
- `nChannels`: `1` (mono) or `2` (stereo)
- `wBitsPerSample`: `8` or `16`
- `nSamplesPerSec`: **`8000` (`0x1F40`) to `48000` (`0xBB80`) Hz** (software resampled into the hardware McBSP DMA ring).

### 6.2 `WAV_IOControl` Dispatch Table (`0xC0875918..0xC0875A80`)
Requires `CeGetCallerTrust() == OEM_CERTIFY_TRUST (2)` (otherwise sets `ERROR_ACCESS_DENIED (5)`).

| IOCTL Code | Name | Handler VA | Description & Hardware Effect |
|---|---|---|---|
| `0x001D000C` | `IOCTL_WAV_MESSAGE` | `sub_c087537c` (`0xC087537C`) | Standard WinCE `WODM_*` (`0x03..0x16`) and `WIDM_*` (`0x32..0x3C`) messages, plus `0x400` (`MM_WOM_SETSECONDARYGAINCLASS`), `0x401` (`MM_WOM_SETSECONDARYGAINLIMIT`), `0x500` (MIDI/stream `sub_c08736e8`). Reports **`WODM_GETNUMDEVS = 2`** (`0xC0875454`) and **`WIDM_GETNUMDEVS = 1`** (`0xC08758C8`). |
| **`0x001D0194`** | **`IOCTL_WAV_IN_GAIN` (Hyundai Custom)** | `sub_c08798dc` (`0xC08798DC`) | **Input:** `u8 pBufIn[0]` = microphone gain in dB (`0`, `15`, or `30`; any other value logs `AK5701MicGainControl error[%d]` and clamps to `15`). Updates global `AK5701MicGainStatus` (`0xC087B134`), programmed to AK5701 reg `0x13[1:0]` on next capture start. |
| `0x00321000` | `IOCTL_POWER_CAPABILITIES` | `sub_c0878824` (`0xC0878824`) | Standard WinCE Power Manager capabilities query. |
| `0x00321004` | `IOCTL_POWER_QUERY` | `sub_c0878824` (`0xC0878824`) | Power state query. |
| `0x00321008` | `IOCTL_POWER_SET` | `sub_c0878824` (`0xC0878824`) | Power state transition (stops/restarts output & input DMA). |
| `0x0032100C` | `IOCTL_POWER_GET` | `sub_c0878824` (`0xC0878824`) | Returns current device power state. |
| `0x80000100` | `IOCTL_MIX_MESSAGE` | `sub_c087721c` (`0xC087721C`) | WinCE `MXDM_*` mixer (`Master Volume`, `Mic Volume`, `Master Mute`, `Mic Mute`, `Line out mute`, `Speaker mute`, `Headphones mute`, `Input Mux`). **Software-only state**: `sub_c0879004`/`sub_c087904c`/`sub_c08790a4` (`0xC0879004..0xC08790D8`) only store/return RAM fields `[+0x18..+0x24]` and perform NO hardware I2C/SPI writes. |

---

## 7. Linux Path B Porting Architecture & Open Hardware Caveats

### 7.1 Verified Linux ASoC Architecture (`azera_saf7730.c`)
- **CPU DAIs:** Mainline `omap-mcbsp` on `mcbsp1` (`0x48074000`, `SND_SOC_DAIFMT_I2S | NB_NF | CBS_CFS` for TX; `CBM_CFM` for RX!) and `mcbsp2` (`0x49022000`, `SND_SOC_DAIFMT_I2S | NB_NF | CBS_CFS`, fixed 44.1 kHz).
  - **Crucial Asymmetric Clock Note for McBSP1:** On OMAP3530, McBSP1 TX (`CLKX`/`FSX`) is **Master** (driving SAF7730 from external 11.2896 MHz `MCBSP_CLKS` via `CONTROL_DEVCONF0.MCBSP1_CLKS = 1`), while McBSP1 RX (`CLKR`/`FSR`) is **Slave** (clocked by AK5701 ADC as I2S Master). Linux `omap-mcbsp` supports independent TX/RX pins (`CLKX`/`FSX` vs `CLKR`/`FSR`), and the machine driver must preserve `CONTROL_DEVCONF0[2] = 1` and the `MCBSP1_DX` pin-mux pop-suppression or configure clean idle mute.
- **Codec Drivers:**
  1. **NXP SAF7730 virtual/I2S-sink ASoC codec** (two playback DAIs: `saf7730-main` on McBSP1 TX, `saf7730-nav` on McBSP2 TX). Hardware volume/mute/source controls belong to the **Micom (`azera_micom.c`) `0xD0` bridge**, not an OMAP I2C bus!
  2. **AKM AK5701 SPI ASoC capture codec** (`spi0.0` on OMAP3530 McSPI1 CS0 `0x48098000`, 3 MHz Mode 0, 16-bit TX-only, `pdn-gpios = <&gpio1 27 GPIO_ACTIVE_HIGH>`), exposing ALSA `Mic Boost` (`0 dB`, `15 dB`, `30 dB`) and `Capture Volume` (`0x18`/`0x19`).

### 7.2 Unverified Physical-Hardware Items (Requires On-Bench Testing)
- **External 11.2896 MHz `MCBSP_CLKS` oscillator enable:** `saf7730wav.dll` assumes the 11.2896 MHz clock on `MCBSP_CLKS` is already running (likely supplied by the SAF7730 or board crystal oscillator at power-on). Confirm clock presence on physical board before asserting `CONTROL_DEVCONF0[2]`.
- **SAF7730 I2S input unmute/routing precondition:** Because SAF7730 DSP routing is controlled by the Hyundai Micom MCU, Linux ALSA playback on McBSP1/McBSP2 will remain silent at the car speakers until the Micom receives valid source-select / power-on / unmute packets (`E0` boot handshake + `C9 01 01` local AV mode + `D0 02 A2 01` unmute + `D0 03 A1 <vol> 01`).
- **AK5701 exact MCLK source & `0x10..0x1E` register mapping:** The binary writes SPI16 high bytes `0xB0..0xBE` (`0xA0 | (reg & 0x1F)`) and sets `reg 0x11 = 0x13` (PLL master mode); verify on physical hardware whether AK5701's `MCKI` pin is fed from the 11.2896 MHz audio clock or another crystal, and verify audio polarity/channel swap on McBSP1 RX (`RJUST=2`, dual-phase 16-bit).
- **McBSP3 (`0x49024000`, `MCP3:`):** Unused by `saf7730wav.dll`; likely wired to Parrot CK5050P Bluetooth SCO PCM (not yet verified statically in BT DLLs).
