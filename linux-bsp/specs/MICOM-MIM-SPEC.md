# Hyundai Azera HG (2013) Micom Manager (`MIM1:` / `MIM2:`) Hardware & Protocol Specification

**Target Platform:** 2013 Hyundai Azera HG (HACO Gen2.0, TI OMAP3530 Cortex-A8, WinCE 6.0 ARMv7)  
**Primary Binary Evidence:** `omap2430_micommgr_cdp.dll` (`ImageBase = 0xC0930000`, 128 `.pdata` functions, 47 COREDLL IAT thunks, internal banner `L"CDP Micom manager(frame num). 2010.01.20"`), `platform-registry-readable.txt`, and verified userspace MIM runtime contracts (`usb-sky-menu/source-replacement/runtime/mim.c`, `stream.c`, `bootstrap.c`, `lifecycle.c`, `sound.c`, `radio.c`, `ucomh-media.c`, `analysis/radio-re/RADIO-ADAPTER-EVIDENCE.md`).

---

## 1. Executive Summary & Hardware Transport

Static disassembly of all 128 `.pdata` functions of `omap2430_micommgr_cdp.dll` establishes the complete physical and link-layer transport between the TI OMAP3530 Application Processor (AP) and the Hyundai Micom (vehicle body/power/audio/tuner/CAN microcontroller):

1. **Physical Bus:** **TI OMAP3530 UART1** at physical address **`0x4806A000`** (`MemLen = 4132` / `0x1024`), **IRQ `72`**.
   - `omap2430_micommgr_cdp.dll` is a self-contained WinCE MDD+PDD serial driver (derived from TI OMAP2430/3530 16550/UART PDD) that loads at **`Order = 0`** and maps `0x4806A000` directly via `VirtualAlloc` + `VirtualCopy` (`SerInit` @ `0xC093579C`), claiming IRQ `72` via `KernelIoControl(IOCTL_HAL_REQUEST_SYSINTR = 0x01010098)` before `uart.dll` (`COM1:`, `Order = 9`) loads.
2. **Zero Sideband GPIOs / I2C / SPI in Driver:**
   - `omap2430_micommgr_cdp.dll` imports **only `COREDLL.dll`** (no `CEDDK.dll`, no `CreateFileW`, no `DeviceIoControl`, no GPIO/I2C/SPI mappings). All power/ACC/source/force-update handshakes are carried in-band over UART1.
3. **Line Parameters (verified in `MIM_Open` @ `0xC0934C78..0xC0934CD8` & baud table @ `0xC0932140`):**
   - **Baud Rate:** **`38400 bps`** (`DCB.BaudRate = 0x9600`), UART 16x mode (`MDR1 = 0x00` @ `0xC09378EC`), hardware divisor **`0x004E` (`78`)** derived from OMAP3530 **48 MHz** UART1 functional clock (`48,000,000 / (16 * 78) = 38,461.54 bps`, +0.16% error). *(Note: Registry key `ReferenceClock = 27000000` is unused by the hardcoded 48 MHz divisor table at `0xC0932140`.)*
   - **Frame Format:** **8 data bits, No parity, 1 stop bit (`8N1`)** (`ByteSize = 8`, `Parity = 0`, `StopBits = 0`).
   - **Flow Control:** Software/hardware flow control disabled (`fOutxCtsFlow = 0`, `fOutxDsrFlow = 0`; DTR/RTS asserted enabled in `DCB`).
   - **FIFO:** Enabled with 56-byte RX trigger (`FCR = 0x81 | 0x06 = 0x87` @ `0xC0937978..0xC093798C`).
4. **Dual Logical Device Multiplexing (`MIM1:` and `MIM2:`) over Single UART1:**
   - `EntryPoint` (`0xC09355F8`) calls `Init_MicomManager` (`0xC093515C`) once on `DLL_PROCESS_ATTACH` to initialize the singleton UART1 context (`pSerialHead`, `0x25C` bytes, pointer stored at `0xC09390CC`).
   - `MIM_Init` (`0xC09329A0`) instantiates two logical stream devices sharing that single UART1:
     - **`MIM1:` (`Index = 1`)**: Primary vehicle/system/sound/radio/keys/nav channel (receives all opcodes EXCEPT `0xA1` and the intercepted `60 02 61 03` force-update frame).
     - **`MIM2:` (`Index = 2`)**: Dedicated channel for opcode **`0xA1`** (CD/DVD deck control/telemetry).

---

## 2. WinCE Registry Configuration (`platform-registry-readable.txt`)

```ini
[HKLM\Drivers\BuiltIn\MicomMgr]
DeviceArrayIndex = 0
Irq              = 72
MemBase          = 1208393728          ; 0x4806A000 (OMAP3530 UART1)
MemLen           = 4132                ; 0x1024
ISTTimeouts      = 512
ReferenceClock   = 27000000            ; Unused; PDD table @ 0xC0932140 uses 48 MHz
Prefix           = "MIM"
Dll              = "omap2430_micommgr_cdp.dll"
Order            = 0
Priority256      = 103                 ; 0x67
Index            = 1
DeviceType       = 0
FriendlyName     = "Micom Manager MIM1:"

[HKLM\Drivers\BuiltIn\MicomMgr2]
; Identical hardware params; Index = 2, FriendlyName = "Micom Manager MIM2:"
```

Active registry entries: `HKLM\Drivers\Active\04` (`MIM1:`) and `HKLM\Drivers\Active\05` (`MIM2:`).

---

## 3. Wire-Level Framing, Checksum, Sequence Numbers & State Machine

### 3.1 Wire Frame Formats (Verified in `sub_c093320c` @ `0xC093320C` & `MIM_Write` @ `0xC0934E70`)

Every UART1 frame starts with **`SYN = 0x16`**, followed by a rolling 8-bit frame sequence number **`FN`** (`0x00..0xFF`), a frame type / application device ID byte, optional length + payload, and an 8-bit **XOR checksum**.

#### Checksum Algorithm (`sub_c09331d4` @ `0xC09331D4`)
Bitwise XOR of every byte **after `0x16` (SYN)** and **before the checksum byte**:
```c
u8 mim_checksum(const u8 *buf_after_syn, size_t len) {
    u8 x = 0;
    for (size_t i = 0; i < len; i++)
        x ^= buf_after_syn[i];
    return x;
}
```

#### Frame Type A — Data Frame (Bidirectional: AP ↔ Micom)
```text
Byte:   [  0  ] [  1  ] [   2    ] [   3    ] [ 4 .. 4+L-1 ] [  4+L   ]
Field:  [ 0x16] [ FN  ] [ DEV_ID ] [ DATA_L ] [ PAYLOAD... ] [ CHKSUM ]
                          |<------- Userspace MIM1:/MIM2: payload ------->| (L + 2 bytes)
                |<------------- XOR checksum coverage (L + 3 bytes) ----->|
```
- **Total wire length:** `DATA_L + 5` bytes (`6..260` bytes; `MIM_Write` enforces userspace length `3 <= app_len <= 257`, i.e., `sub r3, r5, #3; cmp r3, #0xFE; bhi err` @ `0xC0934EF0`, giving max wire size `260 = 0x104` bytes).
- **`DEV_ID` (`byte[2]`):** Must NOT be `0x01` (RST) or `0x06` (ACK).
- **Userspace boundary:**
  - On **TX (`MIM_Write`)**: Userspace supplies `[DEV_ID, DATA_L, PAYLOAD...]` (`app_len = DATA_L + 2` bytes). Driver prepends `[0x16, tx_fn]`, appends `XOR(tx_fn, app_buf[0..app_len-1])`, transmits `app_len + 3` bytes, and increments `tx_fn = (tx_fn + 1) & 0xFF` (`[pSerialHead + 0x178]`).
  - On **RX (`MIM_RcvThread` → `MIM_Read`)**: Driver strips `[0x16, rx_fn]` and trailing `[CHKSUM]` and copies `wire_len - 3` (= `DATA_L + 2`) bytes `[DEV_ID, DATA_L, PAYLOAD...]` into the `MIM1:` or `MIM2:` ring buffer.

#### Frame Type B — ACK / Sync-Trigger Frame (`0x06`, Micom → AP, 4 bytes)
```text
[ 0x16 ] [ FN ] [ 0x06 ] [ FN ^ 0x06 ]
```
- Verified at `0xC0933264..0xC093329C`: `byte[2] == 0x06`, expected checksum `(byte[1] ^ 0x06) & 0xFF`, returns parser code `1`, consumes `4` bytes.

#### Frame Type C — RST / Sequence-Sync Frame (`0x01`, Bidirectional, 4 bytes)
```text
[ 0x16 ] [ FN ] [ 0x01 ] [ FN ^ 0x01 ]
```
- Verified at `0xC09332A0..0xC09332D4`: `byte[2] == 0x01`, expected checksum `(byte[1] ^ 0x01) & 0xFF`, returns parser code `2`, consumes `4` bytes.

### 3.2 Parser Return Codes & Sync Recovery (`sub_c093320c` @ `0xC093320C`)
| Return | Condition | Consumed Bytes (`*pConsumed`) | Action in `MIM_RcvThread` (`0xC093346C`) |
|---|---|---|---|
| `0` | Data frame (`byte[0]==0x16`, `byte[2] not in {1,6}`, `avail >= byte[3]+5`) | `byte[3] + 5` | Strips header/chksum, increments `micom_fn` (`[+0x179]`), demuxes to `MIM2:` (`0xA1`), Force Update (`60 02 61 03`), or `MIM1:`. |
| `1` | ACK frame (`byte[2] == 0x06`) | `4` | Logs `MIM:ACK FRAME RCV`. Unless a RST control frame is already pending (`[+0x15C] && [+0x15A]==1`), builds 4-byte **RST** `[0x16, tx_fn, 0x01, tx_fn^0x01]` at `[+0x158..+0x15B]`, sets pending flag `[+0x15C] = 1`, and signals `hTransEvent` (`[+0x94]`) to wake `MIM_TransThread`! |
| `2` | RST frame (`byte[2] == 0x01`) | `4` | Logs `MIM:RST FRAME RCV MICOM_FN=0x%X` and synchronizes expected RX sequence number `[+0x179] = byte[1]`. |
| `3` | Sync error (`byte[0] != 0x16`) | Offset of next `0x16` (or `avail`) | Logs `MIM_SYN Error` and advances raw RX ring head past garbage bytes to resync on next `0x16`. |
| `4` | Incomplete data frame (`avail < byte[3]+5`) | unchanged | Breaks out of parse loop and waits on RX event `[+0x48]` for more UART bytes. |

> **OEM Quirk Warning (`0xC0933280..0xC0933338`):** When an ACK, RST, or Data frame fails checksum verification, the OEM WinCE driver logs `"ACK/RST/RCV Frame Chksum Error"` via `NKDbgPrintfW` **but still falls through and processes/delivers the frame**. A clean-room Linux driver should drop bad-checksum data frames by default (with an optional module parameter for strict vs permissive diagnostics) and always resync cleanly on `0x16`.

### 3.3 TX Pacing & Concurrency (`MIM_Write` @ `0xC0934F78`, `MIM_TransThread` @ `0xC09333C4`)
- **Mandatory 6 ms Inter-Frame TX Guard:** Both `MIM_Write` (data frames) and `MIM_TransThread` (control RST frames) serialize UART TX under critical section `[pSerialHead + 0x80]`, read `GetTickCount()`, compare against `last_tx_tick` (`[pSerialHead + 0x174]`), and if `(now - last_tx_tick) < 6`, sleep **`6 - elapsed` ms** before starting the next UART transmission, updating `last_tx_tick` after TX completion!
- **In-Driver Special Frame Intercept (`0xC093375C..0xC09337B8`):** If a received data frame has exact 4-byte application payload **`60 02 61 03`** (`[0x16, fn, 0x60, 0x02, 0x61, 0x03, chksum]`), `MIM_RcvThread` does NOT enqueue it to `MIM1:` — it logs `L"MIM:Received the force update mode frame"` and signals WinCE named event **`L"AVN_Force_Update"`**.

### 3.4 Ring Buffers & Threading (`Init_MicomManager` @ `0xC093515C`)
- Raw UART RX ring: **`2048` bytes (`0x800`)** (`[+0x1FC]`, size `[+0x1F4]`, head `[+0x1EC]`, tail `[+0x1F0]`).
- `MIM1:` RX packet ring: **20 slots** × `0x104` (260) bytes (`[+0xA8]`, head `[+0x160]`, tail `[+0x164]`, wake event `[+0x98]`).
- `MIM2:` RX packet ring: **20 slots** × `0x104` (260) bytes (`[+0xF8]`, head `[+0x168]`, tail `[+0x16C]`, wake event `[+0x9C]`).
- `MIM_RcvThread` (`0xC093346C`, priority `104`) and `MIM_TransThread` (`0xC0933358`, priority `104`) run continuously while `[+0x170] != 0`.

---

## 4. Exported Stream Driver API Contract

| Export | VA | Contract & Exact Behavior |
|---|---|---|
| `EntryPoint` | `0xC09355F8` | `DLL_PROCESS_ATTACH`: calls `DisableThreadLibraryCalls` and `Init_MicomManager` (`0xC093515C`). `DLL_PROCESS_DETACH`: calls `DeInit_MicomManager` (`0xC093441C`). |
| `MIM_Init` | `0xC09329A0` | Allocates 8-byte per-instance handle `{ pSerialHead, Index }` reading `Index` (`1` or `2`) from registry. |
| `MIM_Open` | `0xC0934AE0` | Enforces **single exclusive R/W opener per logical port** (`[+0x254]` for `MIM1:`, `[+0x258]` for `MIM2:`; returns `ERROR_INVALID_ACCESS (12)` if already open for R/W). On first overall open (`[+0x1E0] == 0`), sets `38400 8N1` DCB, opens UART1 hardware (`SL_Open` @ `0xC093782C`), clears RX buffer, starts IST dispatch thread (`0xC09345F8`), and resets the corresponding port's RX ring pointers (`[+0x18C]=1` for `MIM1:`, `[+0x190]=1` for `MIM2:`). |
| `MIM_Read` | `0xC0932E6C` | Blocks on `[+0x98]` (`MIM1:`) or `[+0x9C]` (`MIM2:`) until a parsed application packet `[DEV_ID, DATA_L, PAYLOAD...]` is available or `PreClose` sets abort flag `[+0x180] = 1`. Supports partial reads via global cursor (`0xC09390D0` for `MIM1:`, `0xC09390D4` for `MIM2:`); advances ring tail mod 20 once all `DATA_L + 2` bytes are read. Returns bytes copied or `-1` on error. |
| `MIM_Write` | `0xC0934E70` | Requires `GENERIC_WRITE` (`0x40000000`) and `3 <= Count <= 257`. Wraps payload in `[0x16, tx_fn, buf..., xor_chksum]`, increments `tx_fn`, enforces 6 ms inter-frame TX spacing, submits to UART1 TX (`sub_c09325a4`), waits for TX completion event `[+0x50]`, updates `last_tx_tick`, and returns `buf[1] + 2` (or `-1` on error). |
| `MIM_PreClose` | `0xC0932A7C` | Clears port open flag (`[+0x18C]`/`[+0x190]`), sets read-abort `[+0x180] = 1`, pulses `[+0x98]`/`[+0x9C]` so blocked `MIM_Read` wakes cleanly. |
| `MIM_Close` | `0xC0932BB8` | Releases exclusive handle slot (`[+0x254]`/`[+0x258]`), decrements open count `[+0x1E0]`, and closes UART1 hardware when count reaches `0`. |
| `MIM_PreDeinit` / `MIM_Deinit` | `0xC0932D80` / `0xC0932E10` | Calls `MIM_PreClose` on open handles and frees the 8-byte `MIM_Init` wrapper. |
| `MIM_PowerUp` / `MIM_PowerDown` | `0xC09338C4` / `0xC0933904` | Delegates to UART1 PDD `HWPowerOn` / `HWPowerOff` (`vtable[+0x30]` / `vtable[+0x2C]`). |
| `MIM_Seek` | `0xC09338BC` | Stub returning `-1`. |
| `MIM_IOControl` | `0xC0933AF0` | Standard WinCE Serial MDD IOCTLs (`IOCTL_SERIAL_*` `0x001B0004..0x001B005C`), Power Manager IOCTLs (`0x00321000..0x00321018`), and `IOCTL_PSL_NOTIFY` (`0x010303FF`). **No custom Hyundai MIM IOCTLs exist.** |

---

## 5. Unified Hardware-to-Userspace Application Protocol Map

Every application packet exchanged over `MIM1:` / `MIM2:` uses `[DEV_ID, DATA_L, FUNC, ARGS...]` (total length `DATA_L + 2`), wrapped on UART1 as `[0x16, FN, DEV_ID, DATA_L, FUNC, ARGS..., XOR]`.

| `DEV_ID` | Logical Port | Direction | Verified Application Packets (`[DEV_ID, LEN, FUNC, ...]`) | Subsystem & Meaning (Verified Evidence) |
|---|---|---|---|---|
| `0xE0` | `MIM1:` | AP → Micom | `E0 01 03` (Alive), `E0 01 02` (ACC ACK), `E0 01 85` (Sys status query), `E0 01 0A` (DATC query), `E0 02 1B <mode>` (Display notify), `E0 06 0B <mode> 01 18 01 00` (Display ACK) | **System / Power / Boot / Display** (`bootstrap.c`, `ucomh-media.c`, `display.c`). |
| `0xE0` | `MIM1:` | Micom → AP | `E0 01 13` (Micom Ready), `E0 02 12 <acc>` (ACC ON state), `E0 01 11` (ACC OFF / Shutdown), `E0 05 14 <src> <b1> <b2> <b3>` (Source Power-On), `E0 05 15 <b0..b3>` (Power-Off), `E0 02 1B <mode>` (Display mode), `E0 03 95 <flags> ...` (Car info; **bit 2 of `flags` = Reverse Gear**!) | **Lifecycle / ACC / Reverse Gear / Source Events** (`lifecycle.c`, `ucomh-media.c`). |
| `0xD0` | `MIM1:` | AP ↔ Micom | TX: `D0 01 49` (Query), `D0 03 A1 <vol 0..63> 01` (Set Volume), `D0 02 A2 <0=mute,1=unmute>` (Mute). RX: `D0 0D 59 <vol> <mute> ...` (Full sound state), `D0 02 B1 <vol>` (Volume scalar), `D0 02 B2 <mute>` (Mute scalar: `0,1,2,0x99=AV-off`), `D0 02 BA <en>` (Sound enable). | **NXP SAF7730 Audio DSP Control via Micom** (`sound.c`). |
| `0x71`/`0x81`/`0x82`/`0x8F` | `MIM1:` | AP ↔ Micom | TX: `8F 01 01` (Req Radio mode), `<band> 01 60` + `<band> 03 64 00 00` (Mode start), `<band> 02 49 <band>` (Basic query), `<band> 02 4A <band>` (Preset query), `<band> 02 24/25 00` (Tune up/down), `<band> 01 27/28` (Seek up/down), `<band> 02 29/2A <slot 1..6>` (Store/Recall). RX: `<band> .. 59 ...` (Basic status), `<band> .. 5A ...` (75-byte preset table). (`0x71`=AM, `0x81`=FM1, `0x82`=FM2). | **AM/FM Tuner Control** (`radio.c`, `RADIO-ADAPTER-EVIDENCE.md`). |
| `0xC9` | `MIM1:` | AP → Micom | `C9 01 01` | **Local AV / Media / USB / Linux Audio Source Request** (`ce-runtime.c`, `mode.c`). |
| `0xAD` | `MIM1:` | Micom → AP | `AD 02 52 <0=prev,1=next>` (Seek/Track key), `AD 02 58/55/50 <arg>` (Random/Media key) | **Steering-Wheel & Dash Media Keys** (`ucomh-media.c`, `ce-runtime.c`). |
| `0xD4` | `MIM1:` | Micom → AP | `D4 01 64` | **Navigation Ready** (`ucomh-media.c`). |
| `0xA1` | **`MIM2:`** | AP ↔ Micom | TX: `A1 01 01` (Req CD mode); RX: `A1 ...` (routed exclusively to `MIM2:` by `0xC09336E8`) | **CD/DVD Deck Control** (`omap2430_micommgr_cdp.dll`, `ce-runtime.c`). |
| `0x60` | Driver Intercept | Micom → AP | Exact 4-byte payload `60 02 61 03` | **Force Firmware Update Trigger** — intercepted in `MIM_RcvThread` (`0xC093375C`), pulses `AVN_Force_Update` event. |
| DATC (`0x44`?) | `MIM1:` | Micom → AP | `fun = 0x92` (≥13 B, OSD popup), `fun = 0x9A` (≥14 B, silent sync), `fun = 0x93` (≥9 B, temps) | **Dual-Zone Climate Control (DATC) Telemetry** (`ucomh-media.c`). |

---

## 6. Open Hardware Verification Items for Linux Path B

1. **Linux UART1 ownership (`ttyO0` / `serial0` @ `0x4806A000`):** Must NOT be used as Linux serial console (`console=` must stay on UART3 `0x49020000` or disabled); bind UART1 directly to `serdev` child node `compatible = "hyundai,azera-hg-micom"`.
2. **Watchdog / Boot Alive Timeout:** Verify on physical hardware how soon after OMAP3530 reset the Micom expects `E0 01 03` (Alive) and whether the Micom resets the AP if `E0 01 03` is delayed during Linux boot.
3. **Exact `0x06` (ACK) ↔ `0x01` (RST) Handshake Behavior on Real Car:** `omap2430_micommgr_cdp.dll` responds to Micom `0x06` frames by sending a 4-byte `0x01` (`RST`) frame with `tx_fn`, and updates `rx_fn` upon receiving `0x01`. Confirm on a live UART1 capture whether the Micom expects an AP-originated `0x01` or `0x06` on cold start or only in reply to Micom `0x06`.
4. **Full Steering-Wheel Key Matrix:** `0xAD` (`52`/`58`/`55`/`50`) and `0xE0` (`11`/`12`/`14`/`15`/`95`) are verified; additional steering-wheel buttons (Volume +/-, Mode, Voice/BT Pick-up/Hang-up) may arrive on `0xE0`, `0xD0`, or `0xAD` and should be logged in raw form via `/dev/azera-micom` on physical bench bring-up.
