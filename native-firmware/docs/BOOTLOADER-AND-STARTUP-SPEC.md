# 2013 Hyundai Azera HG (HACO Gen2.0 / TI OMAP3530) — Bootloader, Startup Chain, Flash IOCTL `0xBBD`, and PADCONF Pinmux Specification

**Verification Basis:** 100% offline static ARMv7 disassembly (Capstone 5.0.7), PE/ROMHDR parsing (`pefile`), Unicorn 2.1.4 execution of real pinmux functions, and byte-exact verification against the physical flash dump artifacts in `analysis/firmware/` and `Azera-platform-backup/Run00000001/`. No original backup files were modified, and no physical hardware flashing was performed.

**Companion Machine-Readable Artifacts:**
- [`eboot-analysis.json`](./eboot-analysis.json) — Structured boot chain, GFCB struct, EBOOT function map, startup executables, and `moviDisk.dll` IOCTL `0xBBD` contract.
- [`padconf-pinmux.json`](./padconf-pinmux.json) — Complete 219-pad OMAP3530 SCM/PADCONF pinmux table extracted via Unicorn from `xldrinand`, `ebootinand`, and `nk.exe`, including mainline Linux DTS `OMAP3_CORE1_IOPAD` / `OMAP3_WKUP_IOPAD` macros.

---

## 1. End-to-End Boot Chain & eMMC Reserved Prefix Layout

The internal moviNAND eMMC is connected to **OMAP3530 HSMMC1 (`0x4809C000`, 8-bit bus width)**. `moviDisk.dll` hides a **64 MiB minus 1 KiB reserved firmware prefix** (`0x1FFFE` = `131,070` sectors = `67,107,840` bytes) ahead of the OS-visible MBR/partition table (`DiskA`, `DiskA3`, `DiskA2`).

### 1.1 Physical eMMC Sector Map (`0x00000..0x1FFFD`)

| Region | Start Sector | End Sector (excl.) | Byte Offset | Max Size / Notes | `moviDisk` Tag |
|---|---:|---:|---:|---|---|
| **CHSETTINGS + GP Header** | `0x0000` | `0x0002` | `0x000000` | `0x200` OMAP3 ROM `CHSETTINGS` + `0x008` GP header (`size=0x5FF8`, `load_pa=0x40206000`) | `BRAW` / IOCTL `0xBDD` |
| **X-Loader (`xldrinand`)** | `0x0001` (+8B) | `0x0030` | `0x000208` | Max `0x5FF8` bytes (`24,568` B). Loaded to Internal SRAM `0x40206000`. `ROMHDR` `pTOC=0x40209C48`, `offTOC=0x3C48`. | `BRAW` / IOCTL `0xBDD` |
| **EBOOT (`ebootinand`)** | `0x0100` | `0x0300` | `0x020000` | `0x40000` bytes (`256 KiB`; `WriteFlashEBOOT` caps at `0x3FE00`). Loaded by XLDR to SDRAM `0x87E00000`. Build `Nov 17 2011 16:00:55`, v`6.07.00`. | `BIPO` |
| **Boot Splash (`LOGO`)** | `0x0300` | `0x0BFF`\* | `0x060000` | Safe max `0x11FE00` bytes (`0x8FF` sectors). 800×480 24bpp BMP (`0xBB800` pixel bytes). \*`moviDisk` checks `<= 0x0C00`, which overlaps `CONF` at `0x0BFF`! | `LOGO` |
| **Boot Config (`GFCB`)** | `0x0BFF` | `0x0C00` | `0x17FE00` | `512` bytes (1 sector; first `100` bytes = `0x64` copied by EBOOT). | `CONF` |
| **WinCE OS (`nk.nb0`)** | `0x0C00` | `0x18BF8` | `0x180000` | Max `0x17FF8` sectors = `0x02FFF000` bytes (`47.996 MiB`). Stock image span = `0x014F5814` (`21,977,108` B). | `KERN` |
| *Unused reserved tail* | `0x18BF8` | `0x1FFFE` | `0x317F000` | Unallocated gap before visible disk LBA 0. | `DMPR` / `DMPW` |
| **OS Visible Disk (`DSK1:`)** | `0x1FFFE` | end of eMMC | `0x3FFFC00` | `moviDisk.dll` adds `+0x1FFFE` to normal block requests (`0x10013AC4..0x10013AD0`). Contains `Part00` (`DiskA`), `Part01` (`DiskA3`), `Part02` (`DiskA2`). | Standard `DSK1:` |

### 1.2 Stage 1 — X-Loader (`xldrinand`, `early-boot-region.bin` `0x00208..0x04FFF`, Base VA `0x40206000`)

1. **Entry (`0x40206000` → `b 0x40207000` → `b 0x402080D0`):** Sets SVC mode, invalidates TLB/I-cache, enables I-cache + branch prediction (MMU OFF, D-cache OFF), configures L2 aux control via `smc #0`, sets `SP = 0x4020F000`, branches to `XLDRMain` (`0x402080D0`).
2. **`PlatformSetup` (`0x40208E68`):**
   - Disables WDT2 (`0x48314000`, writes `0xAAAA`, `0x5555` to `WSPR` `+0x48`).
   - Calls `ConfigurePadMux` (`0x40208570`, writes 211 PADCONF registers in `0x48002030..0x480025FA` and `0x48002A00..0x48002A1A`).
   - Calls Clock/DPLL init (`0x40208A8C`), initial GPIO bank outputs (`0x40208268`), and SDRC/GPMC init (`0x40208CAC`, finishing with `SDRC_CKE0/1` = `0x0000` at `0x40208E28..0x40208E30`).
3. **Load EBOOT (`0x40208180..0x4020823C`):**
   - Initializes UART3 (`0x40208EC8`) and HSMMC1 (`0x4809C000`).
   - Reads `0x40000` bytes (512 sectors) starting at flash byte offset `0x20000` (sector `0x100`) into SDRAM physical address **`0x87E00000`** (`mvn r7, #0x3C0; lsl r1, r7, #0x15` = `0x87E00000`), retrying up to 4 times (`r4 = 6..9`).
   - Jumps directly to `0x87E00000` via `0x40208EC4` (`mov pc, r0`).

---

## 2. Stage 2 — EBOOT (`ebootinand`, `early-boot-region.bin` `0x20000..0x42FFF`, Base VA `0x87E00000`)

### 2.1 Execution Model & Addressing (`0x80001000` vs `0x84001000` Resolved)

- EBOOT runs with **MMU OFF** at physical SDRAM `0x87E00000`: `OALPAtoVA` (`0x87E0D7E4`) is literally `bx lr`.
- `OEMAddressTable` sits at **`0x87E01070`** (identical 13-entry table to `original-os.nb0` @ `0x9B7C`), mapping WinCE cached KVA `0x84000000..0x93FFFFFF` → SDRAM PA `0x80000000..0x8FFFFFFF`.
- `OALVAtoPA` (`0x87E0D7E8`) uses `0x87E01070` to translate WinCE ROMHDR virtual addresses (`0x84001000`) to physical SDRAM (`0x80001000`). This resolves the address relationship noted in `successful-dump-findings.md`: **`0x80001000` is physical SDRAM (`PA`), and `0x84001000` is the WinCE cached virtual address (`KVA = PA + 0x04000000`).**

### 2.2 Boot Flow Trace (`BootloaderMain` `0x87E15338`)

1. **Startup (`0x87E01000` → `0x87E01044` → `0x87E15338`):** Copies exception vectors to SRAM `0x4020FFC8`, sets `SP = 0x87F00000`, copies `.data` (`src=0x87E22000`, `dst=0x87E80000`, `copylen=0xA0D`, `destlen=0x3ECE8`) via `ROMHDR` COPYentry at `0x87E21A74`.
2. **`OEMDebugInit` (`0x87E10D50`):** Resets and configures **UART3 (`0x49020000`)**:
   - `DLL = 0x1A` (26), `DLH = 0x00` → `48 MHz / (16 × 26) = 115,385 bps` (**115200 baud, 8N1**, `LCR=0x03`, `FCR=0x01`, `MCR=0x03`, `MDR1=0x00`).
3. **`OEMPlatformInit` (`0x87E0D14C`):**
   - Prints build banner (`Nov 17 2011 16:00:55`, `Version 6.07.00`).
   - Calls `PlatformSetup` (`0x87E0FB64`): re-applies board pinmux (`ConfigurePadMux` @ `0x87E0F104`, 217 PADCONF registers + 2 post-SDRC `CKE0/1` writes), clocks (`0x87E0F644`), GPIO defaults (`0x87E0EE64`), and SDRC/GPMC (`0x87E0F8F4`).
   - Resets GPTIMER1 (`0x48318000`), identifies OMAP3430/3530 silicon revision (`0x4830A204`), and configures TWL4030 PMIC via PRM VC bypass (`0x48307200` + `0x3C`, slave `0x48`).
4. **`OEMPreDownload` (`0x87E0D360`):**
   - Calls `BLReadBootCfg(0x87EBD640)` (`0x87E10A70`), which reads **1 sector at sector `0xBFF`** via `FMD_ReadSector` (`0x87E11C64`) and copies `0x64` (100) bytes into `g_bootCfg`.
   - **Validation (`0x87E0D3C0..0x87E0D40C`):** Checks ONLY:
     1. `g_bootCfg.signature (+0x04) == 0x42434647` (`'GFCB'`)
     2. `g_bootCfg.version (+0x08) == 1`
     3. `g_bootCfg.bootDevLoc.LogicalLoc (+0x14)` ∈ `{0x15000000 (LAN9115), 0x480AB000 (USBFn RNDIS), 0x4809C020 (iNAND/HSMMC1)}`.
     - **Important Finding:** On the stock dump (`original-config.bin`), `+0x14` is `0x00000000`, so EBOOT prints `Setting defaults` (`0x87E0D410`) and sets `bootDevLoc.LogicalLoc = 0x4809C020` (iNAND), `ipAddress = 192.168.0.3` (`0x0300A8C0`), `ipMask = 255.255.255.0`, `osPartitionSize = 0x02FFF000`.
     - **Important Finding:** EBOOT does **NOT** verify `g_bootCfg.checksum (+0x00)` (the DWORD-sum-zero check) nor the 3× 10,000,000-byte NK checksums during boot! Those checksums are written by `WriteFlashNK` (`0x87E1084C..0x87E10948`, which leaves `+0x00` untouched) and by `Gen20_update_ver7.exe` (`0x138E0..0x13928`, which sets `+0x00 = -sum(dwords)`).
   - **Splash Logo (`0x87E0D4B8` → `0x87E10D2C` → `0x87E110C0`):** Reads flash byte offset `0x60000` (sector `0x300`), checks 2-byte `'BM'` (`0x4D42`), reads `bfOffBits` at `+0x0A`, loads `0xBB800` bytes (800×480×24bpp) into the DSS DISPC (`0x48050400`) framebuffer, and turns on LCD output. If `'BM'` is missing, renders a 4-quadrant RGB color test pattern (`0x87E11258..0x87E112DC`).
   - **Serial Menu Check (`0x87E0D518..0x87E0D520` → `BLMenu(0)` @ `0x87E0DC5C`):**
     - Calls `OALBLMenuReadKey(FALSE)` (`0x87E13710`), which performs a **single non-blocking read** of UART3 (`OEMReadDebugByte` @ `0x87E10E14`). There is **NO countdown timer** and **NO GPIO pin check** for menu entry.
     - Enters the interactive serial Main Menu (`OALBLMenuShow` @ `0x87E1374C`) if and only if:
       1. `key == 0x20` (**ASCII SPACE `' '`** received on UART3 at 115200 8N1), **OR**
       2. `bForce == 1` — which occurs automatically if `BLFlashDownload` or `BLDownload` returns **`-1` (`BL_ERROR`)** at `0x87E0D5D4..0x87E0D5E0`!
   - **Boot Dispatch (`0x87E0D590..0x87E0D5DC`):**
     - Drives **GPIO2[10] (`GPIO_42`, `gpmc_a9`) HIGH** via `GPIO2+0x94` (`0x87E0D5A0`).
     - If boot device is iNAND (`0x4809C020`, type `3`): calls `BLFlashDownload` (`0x87E109E0` → `0x87E10130`).
     - If boot device is LAN9115 (`0x15000000`) or **USBFn RNDIS (`0x480AB000`)** (type `2`): calls `BLDownload` (`0x87E0D8E4`), which for USBFn RNDIS drives `GPIO_42` LOW (`GPIO2+0x90` at `0x87E0D950`), initializes MUSB OTG RNDIS KITL (`EVM3530-<MAC>`), and enters `DownloadImage` (`0x87E1516C`) via TFTP/KITL.

### 2.3 `BLFlashDownload` (`0x87E10130`) & `ECEC` Verification

1. Calls `FMD_Init` (`0x87E11314`, HSMMC1 `0x4809C000`).
2. Reads **8 sectors (4,096 bytes)** from **sector `0xC00`** into SDRAM PA **`0x80001000`** (`0x87E101D8..0x87E101E8`).
3. **ROM Signature Check (`0x87E10210..0x87E10238`):**
   - Loads `*(uint32_t*)(0x80001000 + 0x40)` and compares against **`0x43454345` (`'ECEC'`)**.
   - **On failure:** Prints `ERROR: Image signature not found`, closes FMD, returns **`-1` (`0xFFFFFFFF`, `BL_ERROR`)** → `OEMPreDownload` immediately loops to **`BLMenu(force=1)`** on UART3! (No reboot, no hang — drops cleanly into the UART3 serial menu where USBFn RNDIS / flash tools are available.)
4. **TOC & Full Image Load (`0x87E1023C..0x87E10318`):**
   - Reads `offTOC = *(uint32_t*)(0x80001000 + 0x48)`.
   - Reads `nSectors = (offTOC - 0xDAD) >> 9` sectors from sector **`0xC08`** into `0x80002000` (pulling in the entire 84-byte `ROMHDR` at `0x80001000 + offTOC`).
   - Calls `CheckAndDumpRomHdr` (`0x87E0FF20`), verifying `'ECEC'` again and resolving `pRomHdr = 0x80001000 + offTOC`.
   - Computes total image byte length `span = pRomHdr->physlast - pRomHdr->physfirst`, reads the remaining `ceil((span - (8 + nSectors)*512) / 512)` sectors into `0x80001000 + (8 + nSectors)*512`.
   - Sets **`g_eboot.launchAddress = 0x80001000`** (`0x87E10318`) and returns `1` (`BL_JUMP`).
5. **`OEMLaunch` (`0x87E0D624`):**
   - Prints `Launch Windows CE image by jumping to 0x80001000...`, resets GPTIMER1, flushes UART3 TX (`LSR & 0x40` @ `0x87E10DBC`), populates `BSP_ARGS` (`'ARGS'`, `0x53475241`) at SDRAM `0x80000000`, and executes **`Launch(0x80001000)`** (`0x87E0FB80`: `mov pc, r0`)!
   - **Key Implication for Custom OS / Linux Boot:** EBOOT does **NOT** require `nk.nb0` to be Windows CE beyond having:
     - Valid ARM entry instruction at `+0x00` (jumped to at PA `0x80001000`, MMU OFF, caches/IRQs off)
     - `'ECEC'` (`0x43454345`) at `+0x40`, `pTOC` at `+0x44`, `offTOC` at `+0x48`
     - Minimal 84-byte `ROMHDR` at `+offTOC` with `physfirst` and `physlast` spanning the payload size (`<= 0x02FFF000` bytes).
     A Linux zImage/shim wrapped with this minimal 84-byte `ECEC`/`ROMHDR` header will be loaded verbatim into `0x80001000` and jumped to directly by stock EBOOT with zero EBOOT modification!

### 2.4 `GFCB` 512-Byte Sector Layout (Sector `0xBFF`, Byte Offset `0x17FE00`)

Verified byte-for-byte against `original-config.bin`, EBOOT `OEMPreDownload`/`WriteFlashNK`, and `Gen20_update_ver7.exe` (`0x138E0`):

```c
typedef struct _AZERA_GFCB_SECTOR {
    uint32_t checksum;          // +0x00: 0xD4DFAC6B (stock). Two's complement so sum(u32[0..127]) == 0
    uint32_t signature;         // +0x04: 0x42434647 ('GFCB')
    uint32_t version;           // +0x08: 0x00000001
    uint32_t boot_ifc_type;     // +0x0C: DEVICE_LOCATION.IfcType (0)
    uint32_t boot_bus_num;      // +0x10: DEVICE_LOCATION.BusNumber (0)
    uint32_t boot_logical_loc;  // +0x14: 0x4809C020 (iNAND), 0x480AB000 (USBFn RNDIS), 0x15000000 (LAN9115); 0 -> defaults to iNAND
    uint32_t boot_phys_loc;     // +0x18: 0
    uint32_t boot_pin;          // +0x1C: 0
    uint32_t kitl_dev_loc[5];   // +0x20..+0x33: KITL DEVICE_LOCATION (20 bytes)
    uint32_t kitl_flags;        // +0x34: bit0=enable, bit2=DHCP, bit3=VMINI, bit4=polled(1)/irq(0)
    uint32_t ip_address;        // +0x38: default 0x0300A8C0 (192.168.0.3)
    uint32_t ip_mask;           // +0x3C: default 0x00FFFFFF (255.255.255.0)
    uint32_t ip_route;          // +0x40: 0
    uint32_t device_id;         // +0x44: 0
    uint32_t os_part_size;      // +0x48: default 0x02FFF000
    uint32_t nk_image_start;    // +0x4C: 0x80001000 (PA)
    uint32_t nk_image_length;   // +0x50: 0x014F5814 (matches ROMHDR physlast - physfirst)
    uint32_t nk_entry_pa;       // +0x54: 0x8000AADC (stock; EBOOT WriteFlashNK writes 0x80001000)
    uint32_t nk_cksum_chunk0;   // +0x58: 0xBA215316 = sum32(OS[0 .. 10,000,000))
    uint32_t nk_cksum_chunk1;   // +0x5C: 0x8FE2386C = sum32(OS[10,000,000 .. 20,000,000))
    uint32_t nk_cksum_chunk2;   // +0x60: 0x9D896EDB = sum32(OS[20,000,000 .. nk_image_length))
    uint8_t  zero_pad[412];     // +0x64..+0x1FF: all 0x00
} AZERA_GFCB_SECTOR;            // total 512 bytes (100 bytes copied by EBOOT)
```

---

## 3. WinCE Startup Executables (`HKLM\Init`)

From the live registry (`platform-registry.json`), the exact `HKLM\Init` dependency DAG is:

| Order | Value Name | Executable | `Depend*` (LE WORDs) | Depends On |
|---:|---|---|---|---|
| 1 | `Launch20` | `device.dll` | *(none)* | — |
| 2 | `Launch25` | `AVNSysInit.exe` | `14 00` (20) | `device.dll` |
| 3 | `Launch30` | `gwes.dll` | `19 00` (25) | **`AVNSysInit.exe`** |
| 4 | `Launch60` | `servicesStart.exe` | `14 00` (20) | `device.dll` |
| 5 | `Launch100` | `AutoStartUp.exe` | `1E 00` (30) | `gwes.dll` |

*(Note: `Launch50` and `Depend50` are empty strings `""`.)*

### 3.1 Complete Trace of `AVNSysInit.exe` (14 `.pdata` Functions — `Launch25`)

**Function Inventory (ImageBase `0x00010000`, EntryPoint `0x00011C74`):**
- **2 User Functions:** `0x0001157C` (`SignalInitStarted`) and `0x00011700` (`WinMain`).
- **12 Standard MSVC WinCE ARM CRT Functions:** `0x00011BFC` (`WinMainCRTStartupHelper`), `0x00011C54` (SEH filter), `0x00011C74` (`WinMainCRTStartup`), `0x00011CA8..0x00011F44` (GS cookie init/check, `_doexit`, `_exit`, `_c_exit`, `_initterm`, `_initterm_e`).

**Exact Runtime Behavior (`WinMain` `0x00011700`):**
1. **Priority Boost (`0x00011708..0x00011720`):** Calls `CeSetThreadPriority(0x41 /*GetCurrentThread()*/, 248)`. Logs `L"AVNSysInit+\r\n"` and records start tick.
2. **Touch Calibration File Open & Mount Wait (`0x00011734..0x00011840`):**
   - Tries `CreateFileW(L"\DISKA3\System\calib.bak", GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL)`.
   - On failure, tries `CreateFileW(L"\DISKA3\System\calib.cgf", ...)`.
   - If `GetLastError() == ERROR_FILE_NOT_FOUND (2)`: logs error and skips to `SignalInitStarted`.
   - If `GetLastError() == ERROR_PATH_NOT_FOUND (3)` (`\DiskA3` not yet mounted): lowers thread priority to `258` (`0x102`) and loops up to **20 retries × `Sleep(50)` ms** (up to 1.0 s), printing `L"+"` per retry, waiting for `\DiskA3` to mount.
   - Calls `GetFileSize`; if `-1`, sleeps `1000 ms` and retries `calib.bak` → `calib.cgf` once more.
3. **Calibration Format Check & Registry Write (`0x00011910..0x00011A88`):**
   - Reads 4-byte little-endian `BuffLen` header from file; requires `FileSize - 4 == BuffLen`.
   - Allocates `malloc(BuffLen)` and reads UTF-16LE touch calibration string.
   - Opens `HKLM\HARDWARE\DEVICEMAP\TOUCH` (`KEY_ALL_ACCESS = 0xF003F`).
   - Writes `REG_SZ` **`CalibrationData`** = buffer (`BuffLen` bytes) and `REG_DWORD` **`CalibCheck`** = **`0`** (where `0` means calibrated!).
   - Closes key, frees buffer, closes file handle.
4. **OS Handshake (`0x00011A8C` → `SignalInitStarted` `0x0001157C`):**
   - Opens `HKLM\init`, enumerates values (`RegEnumValueW`) looking for a `REG_SZ` whose name starts with `L"Launch"` (`wcsncmp(..., 6)`) and whose value equals **`L"AVNSysInit.exe"`** (`wcscmp`).
   - Parses the decimal suffix after `"Launch"` (`sp+0x34`, i.e., `"25"`) via `_wtol` and calls **`SignalStarted(25)`** (`0x000116C4`).
   - **CRITICAL:** `AVNSysInit.exe` touches **NO** hardware registers, **NO** display/splash, **NO** drivers, **NO** events, and **NO** MICOM. Its sole purpose is restoring persistent factory touch calibration from `\DiskA3\System\calib.cgf` into volatile RAM registry **before** `gwes.dll` (`Depend30 = 25`) starts `digen_touch.dll`, then unblocking `gwes.dll` via `SignalStarted(25)`.

> **DEFINITIVE VERDICT ON `AVNSysInit.exe`:** **KEEP `AVNSysInit.exe` UNTOUCHED in our custom WinCE ROM (and keep `Launch25 = "AVNSysInit.exe"`).** It has zero OEM UI/MICOM side effects, ensures `\DiskA3` is mounted and factory touchscreen calibration is restored before GWES loads `digen_touch.dll`, and cleanly satisfies `Depend30 = 25` via `SignalStarted(25)`.

### 3.2 Complete Trace of `AutoStartUp.exe` (17 `.pdata` Functions — `Launch100`)

**Function Inventory (ImageBase `0x00010000`, EntryPoint `0x00012160`):**
- **5 User Functions:** `0x00011894`, `0x00011958`, `0x00011A18`, `0x00011B90`, `0x00011CF8` (`WinMain`).
- **12 Identical MSVC CRT Functions:** `0x000120E8..0x00012430`.
- **DOES NOT IMPORT OR CALL `SignalStarted`!** Verified across full IAT (`0x13000..0x13064`) and all 17 `.pdata` functions. (Nothing in `HKLM\Init` depends on `100`, though our replacement `AzeraBootSupervisor.exe` **should** still call `SignalStarted(_wtol(lpCmdLine))` as WinCE best practice.)

**Exact Execution Order in `WinMain` (`0x00011CF8`):**
1. **`ProtectMoviNand` (`0x00011B90`):**
   - Calls `GetFileAttributesW(L"/DiskA3/writable.cgf")`. If the file exists (`!= 0xFFFFFFFF`), returns immediately without write-protecting anything.
   - Otherwise calls `OpenStore(L"DSK1:")`, iterates `Part00` (`DiskA`) and `Part02` (`DiskA2`) — explicitly skipping `Part01` (`DiskA3`) — calls `GetPartitionInfo` (`cbSize = 0x128`, reads `dwAttributes` at `+0x120`), and calls **`SetPartitionAttributes(hPart, dwAttributes | 0x2)`** (`PARTITION_ATTRIBUTE_READONLY`).
2. **`CheckGpioRecoveryMode` (`0x00011894`):**
   - Opens `L"GIO1:"` and calls `DeviceIoControl(hGio, 0x00220C0C, &in=2, 4, &out, 4, NULL, NULL)` — reading **OMAP3530 GPIO_2** (which EBOOT configures at `0x48002A0A = 0x010C`, `sys_boot0` input with pull-down).
   - If `out == 1`: logs `L"ChkMode:AVN_Force_Update!!!!"`, `Sleep(2000)`, attempts `CopyFileW(L"\DiskB\AVNRecovery.exe", L"\Temp\AVNRecovery.exe", FALSE)` then fallback `L"\DiskA\AVNRecovery.exe"`, else falls back to `L"\Windows\explorer.exe"`, invokes `ShellExecuteEx`, and exits. *(Note: `AVNRecovery.exe` @ `0x1137C` writes `E0 01 64` to `MIM1:` — MICOM Factory Mode — sleeps 3 s, then runs `\temp\install.exe /emergency`.)*
3. **`CheckTouchCalib` (`0x00011958`):**
   - Reads `HKLM\HARDWARE\DEVICEMAP\TOUCH\CalibCheck`. Returns `1` iff value exists and equals `0`; else returns `0`.
   - If `0`: launches `L"Touch_Calib.EXE"` via `ShellExecuteEx` (fallback `L"\Windows\explorer.exe"`).
4. **`ApplyPendingUComUpdate` (`0x00011A18`):**
   - If both `L"\DiskA\install.a"` and `L"\DiskA\Application\UComH_New.up"` can be opened for read, deletes `L"\DiskA\Application\UComH_New.EXE"` and renames `.up` → `.EXE` (without backup and without deleting `install.a`).
5. **Primary App Launch (`0x00011EB8..0x00011F74`):**
   - Calls `CreateProcessW(L"\DiskA\Application\UComH_New.EXE", NULL, ...)`; on failure falls back to `ShellExecuteEx(verb=L"open", file=L"\Windows\explorer.exe")`.

**Replacement `AzeraBootSupervisor.exe` Requirements (`Launch100`):**
- Call `SignalStarted(_wtol(lpCmdLine))` (clean WinCE handshake).
- Do **not** launch `UComH_New.EXE` or `AVNRecovery.exe` (avoiding `MIM1:` factory command `E0 01 64`).
- Optionally check `/DiskA3/writable.cgf` (or keep `Part00`/`Part02` read-only unless explicitly unlocked) and provide a safe USB recovery hook (e.g., checking `\DiskB\azera_rescue.exe` or GPIO_2).

---

## 4. `moviDisk.dll` IOCTL `0xBBD` Binary Contract

Traced across `DSK_IOControl` (`0x1000EA10`) → `0x1000E3C0` → `DoDiskRead` (`0x1000D290`) / `DoDiskWrite` (`0x1000D750`) → `mLD_SendCommand` (`0x100139C8`), and cross-verified against all call sites in `Gen20_update_ver7.exe` (`0x12770..0x14310`).

### 4.1 36-Byte (`0x24`) Input Buffer Struct

```c
typedef struct _MOVIDISK_BBD_REQ {
    uint8_t  drive_flag;    // +0x00: Gen20 sets 0x01; ignored by moviDisk.dll
    uint8_t  opcode;        // +0x01: 0 or 5 = INIT_READ, 1 = READ, 2 = INIT_WRITE, 3 = WRITE
    uint16_t pad0;          // +0x02
    uint32_t reserved0;     // +0x04: 0
    char     tag[4];        // +0x08: "KERN", "CONF", "LOGO", "BIPO", "BRAW", "DMPR", "DMPW"
    uint32_t reserved1;     // +0x0C: 0
    uint8_t  bdk_field1;    // +0x10: Gen20 sets 0x08; ignored by moviDisk.dll
    uint8_t  pad1[3];       // +0x11..+0x13
    uint32_t start_sector;  // +0x14: Raw physical sector for DMPR/DMPW INIT; 0 otherwise
    uint32_t length_bytes;  // +0x18: Transfer byte length (READ/WRITE); OVERWRITTEN IN-PLACE on DMPR/DMPW INIT with (di_total_sectors + 0x1FFFE)!
    uint8_t  bdk_field2;    // +0x1C: Gen20 sets 0x10; ignored by moviDisk.dll
    uint8_t  pad2[3];       // +0x1D..+0x1F
    void    *user_buf;      // +0x20: Caller data buffer pointer (marshaled via CeOpenCallerBuffer)
} MOVIDISK_BBD_REQ;         // sizeof == 0x24 (36 bytes)
```

### 4.2 Tag State Machine, Sector Bounds & Chunk Sizes

Driver global state lives at `0x100186CC` (`g_state`, `uint32_t`) and `0x100186D0` (`g_dwSecterNum`, `uint32_t` cursor). Because this state is process-global inside `moviDisk.dll`, callers must serialize access and never interleave tags.

| Tag | `g_state` | Supported Ops | Initial Sector | Sector Bounds Check (`end = cur + nsec`) | Advances Cursor? | Gen20 Chunk Size |
|---|---:|---|---|---|---|---|
| **`BIPO`** | `1` | `INIT_WRITE(2)`, `WRITE(3)` | `0x0100` | `end < 0x0300` (`blo`) — max `256 KiB` | Yes (`WRITE`) | `0x0200` (512 B) |
| **`KERN`** | `2` | `INIT_WRITE(2)`, `WRITE(3)` | `0x0C00` | `end <= 0x18BF8` (`bls`) — max `0x2FFF000` B | Yes (`WRITE`) | `0x2000` (8 KiB) |
| **`LOGO`** | `3` | `INIT_WRITE(2)`, `WRITE(3)` | `0x0300` | `end <= 0x0C00` (`bls`) — **WARNING: cap at `0x0BFF` to avoid clobbering `CONF`!** | Yes (`WRITE`) | `0x1000` (4 KiB) |
| **`BRAW`** | `5` | `INIT_WRITE(2)`, `WRITE(3)` | `0x0000` | `end <= 0x0C00` (`bls`) — XLDR+EBOOT+LOGO+CONF | Yes (`WRITE`) | `0x0200` (512 B) |
| **`CONF`** | `6` | `INIT_READ(0/5)`, `READ(1)`, `INIT_WRITE(2)`, `WRITE(3)` | `0x0BFF` | `end <= 0x0C00` (`bls`) — 1 sector (`512` B) | **WRITE: Yes; READ: NO** (`0x1000E7A8` skips cursor add) | `0x0200` (512 B) |
| **`DMPR`** | `7` | `INIT_READ(0/5)`, `READ(1)` | `req.start_sector` | `end <= di_total_sectors + 0x1FFFE` | Yes (`READ`) | `0x01000000` (16 MiB) |
| **`DMPW`** | `8` | `INIT_WRITE(2)`, `WRITE(3)` | `req.start_sector` | `end <= di_total_sectors + 0x1FFFE` | Yes (`WRITE`) | *(do not use in backup tools)* |

**Raw Sector Flag (`0xF0000000`):**
- `0x1000E3C0` sets `SG_REQ.sr_start = g_dwSecterNum | 0xF0000000` before calling `DoDiskRead`/`DoDiskWrite`.
- `DoDiskRead`/`DoDiskWrite` bypass the visible-disk sector limit check when `(sr_start & 0xF0000000) == 0xF0000000`.
- `mLD_SendCommand` (`0x10013ABC..0x10013AD0`) intercepts `CMD17/18/24/25`: if `(arg & 0xF0000000) == 0xF0000000`, it strips the top nibble (`bic r6, r6, #0xF0000000`) to address physical eMMC LBA 0+; otherwise it adds `+0x1FFFE`.

**Alignment & Short-Transfer Rules:**
- If `length_bytes < 0x200`: driver allocates a 512-byte zeroed stack buffer (`sp+0x1C`), transfers 1 full sector (`512` B), and copies `length_bytes` from/to `user_buf` (zero-padding writes!).
- If `length_bytes >= 0x200`: driver sets `sr_num_sec = length_bytes >> 9` and `sb_len = length_bytes`. **Callers MUST pass exact 512-byte multiples** (non-multiples truncate the trailing partial sector).
- DMA is enabled inside `mLD_SendCommand` (`0x10013B58..0x10013BC8`) when transfer length is 4-byte aligned and `<= 0x100000` (1 MiB) per hardware command.

### 4.3 Critical Return-Value Semantics (`0x1000E8E0` & `Gen20_update_ver7.exe`)

1. **`DeviceIoControl` ALWAYS returns `FALSE` (`0`) for IOCTL `0xBBD`!**
   - `0x1000E3C0` ends with `mov r0, #0` (`0x1000E8E0`).
   - `DSK_IOControl` (`0x1000ED94`) calls `0x1000E3C0` and branches directly to `0x1000ECA4`, returning `r5` (which was initialized to `0` at `0x1000EA30` and never updated!).
2. **`pOutBuf` MUST be a non-NULL pointer to a 4-byte `DWORD` (`nOutBufSize = 4`).**
   - `DSK_IOControl` does not null-check `pOutBuf` for `0xBBD` (`0x1000EB04..0x1000EB18`), and `0x1000E3C0` unconditionally executes `str r3, [sb]` (writing `0`) at `0x1000E80C` / `0x1000E8D0`. Passing `NULL` will cause a kernel data abort!
3. **How `Gen20_update_ver7.exe` Checks Status (`0x139C0`, `0x13A48`, `0x13B28`, `0x127E0`):**
   - `Gen20_update_ver7.exe` completely ignores the `BOOL` return value of `DeviceIoControl` and checks **`if (outStatus == 0)`**.
4. **Silent Failure Caveat:** `0x1000E3C0` writes `0` to `*pOutBuf` even if the bounds check rejects a transfer OR if `DoDiskRead`/`DoDiskWrite` sets `sr_status != 0` (`0x1B` / `0x1F` / `0x57`). Therefore, any safe custom flasher **MUST**:
   - Pre-initialize `DWORD outStatus = 0xFFFFFFFF;` before each `DeviceIoControl` call (detects invalid handle / wrong driver).
   - Always verify every flashed region by reading it back via `DMPR` / `CONF` and verifying SHA-256 / 3×10M word sums before rebooting.

*(Bonus: IOCTL **`0xBDD`** at `0x1000E928` writes a 24 KiB (`0x30` sectors) XLDR image to physical sector `0`, automatically prepending an embedded `0x208`-byte `CHSETTINGS` + GP header from `moviDisk.dll`.)*

---

## 5. OMAP3530 SCM / PADCONF Pinmux Extraction Summary

Full 219-pad machine-readable table is in [`padconf-pinmux.json`](./padconf-pinmux.json), captured by executing the real ARMv7 pinmux functions in Unicorn 2.1.4 and cross-checking disassembly:
- **`xldrinand`** (`0x40208570`, 328 instructions executed + 2 post-SDRC `CKE0/1` writes @ `0x40208E28/0x40208E30`): **213** 16-bit PADCONF halfwords.
- **`ebootinand`** (`0x87E0F104`, 337 instructions executed + 2 post-SDRC `CKE0/1` writes @ `0x87E0FB04/0x87E0FB0C`): **217** 16-bit PADCONF halfwords (**authoritative active boot state**).
- **`nk.exe` (OAL)** (`0x8400E79C`, raw `0x00C99C`): **1** override — updates `CONTROL_PADCONF_SYS_NIRQ` (`0x480021E0`) from `0x011C` to **`0x771C`** (enabling OFF-mode + wakeup for TWL4030 PMIC IRQ). (`nk.exe` `0x8400E82C..0x8400EE80` performs OFF-mode SCM context save/restore rather than bulk pinmuxing.)

### 5.1 Active Board Peripheral Pinmux Highlights (from `ebootinand` + `nk.exe`)

| Subsystem | Active Pins | Physical PADCONF Range | Key Configuration Verified |
|---|---:|---|---|
| **SDRC (LPDDR)** | 39 | `0x48002030..0x48002078`, `0x48002262..0x48002264` | 32-bit `sdrc_d0..31`, `sdrc_clk`, `sdrc_dqs0..3` (`0x0100`), `sdrc_cke0..1` (`0x0000`) |
| **GPMC (Ext UART4-6 / LAN)** | 31 | `0x4800207A..0x480020D2` | 16-bit `gpmc_d0..15` (`0x0100`), `gpmc_a1/2/5/6/10`, `gpmc_ncs0/3/4/5` (`0x0018`), `gpmc_ncs7` MUX1 `gpmc_io_dir`, `gpmc_wait0/3` |
| **DSS LCD (800×480)** | 22 | `0x480020D4..0x480020FE` | `dss_pclk/hsync/vsync/acbias` + **18-bit RGB666** `dss_data0..17` (`0x0000` MUX0) |
| **McSPI3 (LCD Panel Ctrl)** | 4 | `0x48002100..0x48002106` | Muxed on `dss_data18..21` (MUX2: `mcspi3_clk/simo/somi/cs0`) |
| **ISP Backup Camera** | 9 | `0x48002112`, `0x48002116..0x48002124` | `cam_pclk` + 8-bit `cam_d0..d7` (`0x0100` MUX0) |
| **HSMMC1 (moviNAND)** | 10 | `0x48002144..0x48002156` | 8-bit `sdmmc1_clk/cmd/dat0..7` (`0x0118` MUX0 + IN + PU) |
| **HSMMC2** | 8 | `0x48002158..0x48002164`, `0x4800216A` | `sdmmc2_clk/cmd/dat0..3` + `dat7` (`0x0118`); `dat4/5` muxed as `GPIO_138/139` |
| **UART1 (MICOM)** | 2 | `0x4800217C`, `0x48002182` | 2-wire `uart1_tx` (`0x0000`), `uart1_rx` (`0x0118`); RTS/CTS used as `GPIO_149/150` |
| **UART2** | 2 | `0x48002170..0x48002172` | Muxed on `mcbsp3_clkx/fsx` (MUX1: `uart2_tx=0x0001`, `uart2_rx=0x0119`) |
| **UART3 (Debug Console)** | 2 | `0x4800219E..0x480021A0` | `uart3_rx_irrx` (`0x0118`), `uart3_tx_irtx` (`0x0000`) — 115200 8N1 |
| **MUSB OTG (HSUSB0)** | 12 | `0x480021A2..0x480021B8` | Full 12-pin ULPI (`hsusb0_clk/stp/dir/nxt/data0..7`) |
| **I2C1..I2C4** | 8 | `0x480021BA..0x480021C4`, `0x48002A00..0x48002A02` | All 4 I2C buses active (`0x0100` MUX0): I2C1/I2C4 → TWL4030 PMIC; I2C2/I2C3 → DSP/touch/tuner |
| **McBSP1 / McBSP2 / McBSP5** | 13 | `0x4800218C..0x48002198`, `0x4800213C..0x48002142`, `0x480025D8/E4/E6` | McBSP1 (7 pins, I2S audio), McBSP2 (3 pins), McBSP5 (MUX1 on `etk_clk/d4/d5`) |
| **McSPI1 / McSPI2** | 9 | `0x480021C8..0x480021DC` | McSPI1 (`clk/simo/somi/cs0/cs3`), McSPI2 (`clk/simo/somi/cs0`) |
| **Key GPIOs** | 47 | various | **`GPIO_2` (`0x48002A0A = 0x010C`, `sys_boot0`)** = `AutoStartUp` force-update recovery input; **`GPIO_42` (`0x4800208A = 0x000C`, `gpmc_a9`)** = EBOOT boot/USBFn indicator; **`GPIO_0` (`0x480021E0 = 0x771C`)** = TWL4030 `sys_nirq` wakeup |

### 5.2 Notable XLDR vs EBOOT Pinmux Differences (25 Modified, 5 EBOOT-Only, 1 XLDR-Only)

- **`0x48002144` (`sdmmc1_clk`) & `0x48002156` (`sdmmc1_dat7`):** XLDR sets `0x0018`/`0x0004`; EBOOT enables input buffer on `sdmmc1_clk` (`0x0118`, required by OMAP3 HSMMC feedback clock!) and enables `sdmmc1_dat7` (`0x0118`) for 8-bit mode.
- **`0x48002170/0x48002172` (`mcbsp3_clkx/fsx` = UART2):** XLDR had TX/RX swapped (`0x0119`/`0x0001`); EBOOT corrects them to `mcbsp3_clkx = 0x0001` (`uart2_tx` output) and `mcbsp3_fsx = 0x0119` (`uart2_rx` input+PU).
- **`0x48002A0A` (`sys_boot0` = `GPIO_2`):** Only configured by EBOOT (`0x010C`, input+PD), then read by `AutoStartUp.exe` via `GIO1:` IOCTL `0x220C0C`.
- **Recommendation for Linux DTS:** Use `effective_value` in `padconf-pinmux.json` (which reflects EBOOT + `nk.exe` override).

---

## 6. Open Hardware Caveats (Unverified on Physical Board)

1. **Physical UART3 Header & Menu Timing:** UART3 (`0x49020000`, 115200 8N1) and SPACE (`0x20`) menu entry are verified from EBOOT machine code, but because `BLMenu(0)` does a single non-blocking poll with zero countdown, entering the menu via UART3 requires holding/spamming SPACE during boot (or having an invalid `ECEC` sector to trigger `BLMenu(1)`). Physical test-pad pinout for UART3 TX/RX on the Azera PCB has not yet been probed.
2. **GPIO_2 (`sys_boot0`) Physical Pull-Up / Button Mapping:** Verified in both EBOOT (`0x48002A0A = 0x010C`) and `AutoStartUp.exe` (`GIO1:` pin 2), but which physical test point or board strap drives `sys_boot0` high on the Azera PCB is not yet confirmed on hardware.
3. **Custom `ECEC`-Wrapped Linux Kernel Boot:** Verified statically from EBOOT `BLFlashDownload` (`0x87E10130`) and `OEMLaunch` (`0x87E0D624`) that stock EBOOT loads and jumps to `0x80001000` with MMU off if `ECEC` + `ROMHDR` are present; physical hardware execution of a custom Linux kernel via this path remains to be tested after safe bench UART3 access is confirmed.
