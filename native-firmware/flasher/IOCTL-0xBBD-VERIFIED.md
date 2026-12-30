# Verified `moviDisk.dll` IOCTL `0xBBD` Protocol Specification

Evidence sources (read-only originals, verified directly via Capstone ARM disassembly):
- `Azera-platform-backup/Run00000001/Windows/moviDisk.dll`
  - Size: **98,816 bytes (`0x18200`)**
  - SHA-256: `36b3f76a8b92e37404e77a598f9821ed5461e002ca40d829b672878dec9eed38`
- `My Device/DiskA/Shared/Gen20_update_ver7.exe`
  - Size: **58,368 bytes**
  - SHA-256: `4c0bb73035c263fc2b7fc2e00748b25cba05da6adb9a3160b2794d1ba0cfca2d`
- `usb-firmware/source/firmware.c` (car-proven read-only `DSK1:` prefix dumper v3)

---

## 1. `DSK_IOControl` Dispatch & Return-Value Quirk

In `moviDisk.dll`:
- Export `DSK_IOControl` starts at **`0x1000ea10`**.
- `0x1000ea30`: `mov r5, #0` initializes the return value `BOOL` (`r5`) to `0` (`FALSE`).
- `0x1000ecf4..0x1000ed00`:
  ```arm
  1000ecf4: mov r2, #0xb00
  1000ecf8: orr r3, r2, #0xbd      ; r3 = 0xBBD
  1000ecfc: cmp r4, r3
  1000ed00: beq #0x1000ed7c
  ```
- `0x1000ed7c..0x1000ed98`: calls `0x1000e3c0(pDisk, pInBuf, nInBufSize, pOutBuf, nOutBufSize)` and then executes `b #0x1000eca4` — **bypassing `0x1000eca0` (`mov r5, #1`)**!
- Consequently:
  1. `DeviceIoControl(hDisk, 0xBBD, &req, 36, &out_status, 4, &returned, NULL)` **ALWAYS returns `0` (`FALSE`)** from `moviDisk.dll` even on success!
  2. Success of the dispatch is signaled by `0x1000e3c0` writing `0` to `*(DWORD*)pOutBuf` (`0x1000e808: mov r3, #0; str r3, [sb]` where `sb = pOutBuf`).
  3. `Gen20_update_ver7.exe` confirms this at every call site (`0x127dc..0x127e8`, `0x139bc..0x139c8`, `0x13a44..0x13a50`, `0x13c74..0x13c80`, `0x14244..0x14250`, `0x142f0..0x142fc`): it ignores `r0` from `DeviceIoControl` and checks `*(DWORD*)pOutBuf == 0`.
  4. **Critical Safety Finding:** Inside `0x1000e3c0`, even if `DoDiskWrite` (`0x1000d750`) or a sector-bounds check rejects a transfer, `0x1000e3c0` still branches to `0x1000e808` and writes `0` to `*pOutBuf`! Therefore:
     - `AzeraFlasher.exe` pre-initializes `out_status = 0xDEADBEEF` before every `0xBBD` call and requires `out_status == 0`, **AND**
     - Performs **mandatory full `DMPR` readback verification** of every byte written to `KERN`, `CONF`, and optional `LOGO`!

---

## 2. Exact 36-Byte (`0x24`) IOCTL `0xBBD` Request Structure

Cross-checked byte-for-byte between `moviDisk.dll` (`0x1000e3c0`) and `Gen20_update_ver7.exe` (`0x12750` DMPR, `0x138e0` CONF write, `0x13a78` CONF read, `0x13bc4` LOGO write, `0x14190` KERN write):

| Offset | Size | Field | Read by `moviDisk.dll`? | Value in `Gen20_update_ver7.exe` |
|---:|---:|---|---|---|
| `+0x00` | 1 | `mode` | No | `1` (`CONF`/`LOGO`/`DMPR`), `2` (`KERN`) |
| `+0x01` | 1 | `op` | **Yes (`0x1000e3e0`)** | `0`/`5`=Read Init, `1`=Read Xfer, `2`=Write Init, `3`=Write Xfer |
| `+0x02` | 2 | `pad02` | No | `0` |
| `+0x04` | 4 | `reserved04` | No | `0` (for `DMPR`/`CONF`/`LOGO`/`KERN`) |
| `+0x08` | 4 | `tag[4]` | **Yes (`0x1000e3f8..`, `0x1000e814..`)** | `"DMPR"`, `"KERN"`, `"CONF"`, `"LOGO"` |
| `+0x0C` | 4 | `reserved0c` | No | `0` |
| `+0x10` | 1 | `flags10` | No | `0x08` |
| `+0x11` | 3 | `pad11` | No | `0` |
| `+0x14` | 4 | `start_sector` | **Yes (`0x1000e898` for `DMPR`)** | Start physical sector for `DMPR`; `0` for `KERN`/`CONF`/`LOGO` |
| `+0x18` | 4 | `length` | **Yes (`0x1000e5dc`/`0x1000e6f4`); written at `0x1000e8b0`** | Init: `0x1000000` (`DMPR`), `0x2000000` (`KERN`), `0x200` (`CONF`), `0x180000` (`LOGO`). Transfer: byte length (`0x2000` for `KERN`, `0x200` for `CONF`, `<=0x1000` 512-aligned for `LOGO`) |
| `+0x1C` | 1 | `flags1c` | No | `0x10` on init, `0x08` on `KERN` transfer |
| `+0x1D` | 3 | `pad1d` | No | `0` |
| `+0x20` | 4 | `buf` | **Yes (`0x1000e5e0`/`0x1000e6f8`)** | Pointer to data buffer (32-byte aligned in `AzeraFlasher.exe`) |

Total size: **`0x24` = 36 bytes**.

---

## 3. `moviDisk.dll` Internal State Machine & Sector Bounds (`0x1000e3c0`)

Global state at `0x100186cc`: `[0] = state`, `[4] = g_dwSecterNum`.

| Tag | Init `op` | Driver `state` | Start Sector | Byte Offset | Driver Upper Bound (`g_dwSecterNum + sectors`) | Allowed in `AzeraFlasher.exe`? |
|---|---|---:|---:|---:|---|---|
| `LOGO` | `2` (Write) | `3` | `0x00300` | `0x060000` | `<= 0xC00` (`0x1000e668`) | **YES — strictly clamped to `<= 0xBFF` (`0x11FE00` bytes) so `CONF` at `0xBFF` can NEVER be touched!** |
| `BIPO` | `2` (Write) | `1` | `0x00100` | `0x020000` | `< 0x300` (`0x1000e678`) | **FORBIDDEN (EBOOT)** |
| `KERN` | `2` (Write) | `2` | `0x00C00` | `0x180000` | `<= 0x18BF8` (`0x1000e698..0x1000e6a4`) | **YES — clamped to `<= 0x1A00000` (26 MiB, end sector `<= 0xDC00`)** |
| `BRAW` | `2` (Write) | `5` | `0x00000` | `0x000000` | `<= 0xC00` (`0x1000e688`) | **FORBIDDEN (X-Loader + EBOOT + LOGO)** |
| `CONF` | `2` (Write) | `6` | `0x00BFF` | `0x17FE00` | `<= 0xC00` (`0x1000e6b0`, 1 sector) | **YES — written ONLY after full `KERN` readback passes** |
| `DMPW` | `2` (Write) | `8` | `req.start_sector` | arbitrary | `<= total_sectors` (`0x1000e6d0`) | **FORBIDDEN BY DESIGN (excluded from binary)** |
| `CONF` | `0`/`5` (Read) | `6` | `0x00BFF` | `0x17FE00` | `<= 0xC00` (`0x1000e770`, cursor does not advance) | **YES** |
| `DMPR` | `0`/`5` (Read) | `7` | `req.start_sector` | `start * 512` | `<= di_total_sectors + 0x1FFFE` (`0x1000e7b4..0x1000e7c8`, cursor advances) | **YES (used for all probes, backups, and readback verification)** |

### Sector Addressing & Transfer Alignment Notes
1. Both `op == 3` (`0x1000e5f0`) and `op == 1` (`0x1000e708`) OR `0xF0000000` into `sr_start` before calling `DoDiskWrite` (`0x1000d750`) / `DoDiskRead` (`0x1000d290`). Lower MMC translation (`0x10013abc..0x10013ad0`) strips `0xF0000000` to address the raw physical reserved prefix starting at sector `0` (whereas normal partition reads without `0xF0000000` add `+0x1FFFE`). This matches the exact mechanism proven on the real car by `usb-firmware/source/firmware.c` (which used `DISK_IOCTL_READ` with `0xF0000000 | sector` to dump all `0x1FFFE` sectors).
2. `moviDisk.dll` computes `sectors = req.length >> 9` (`0x1000e5f8` / `0x1000e710`) when `req.length >= 0x200`. Any non-512-byte-multiple `length >= 0x200` would silently drop trailing bytes! Therefore:
   - `KERN` transfers always use `0x2000` bytes (16 sectors), zero-padding the tail of the final chunk.
   - `CONF` transfers always use `0x200` bytes (1 sector).
   - `LOGO` transfers use `0x1000` bytes (8 sectors) for full chunks and `(rem + 511) & ~511` bytes (zero-padded to 512-byte sector boundary, NEVER exceeding `0x11FE00` total bytes / sector `0xBFE`) for the final chunk.
   - `DMPR` readback transfers always use multiples of `0x200` (`0x200` for `CONF`, `0x2000` for `KERN`, `0x1000` / 512-aligned for `LOGO`).

---

## 4. Verified Stock Reference Checksums

| Artifact | Size (bytes) | SHA-256 |
|---|---:|---|
| `\Windows\moviDisk.dll` | `98,816` (`0x18200`) | `36b3f76a8b92e37404e77a598f9821ed5461e002ca40d829b672878dec9eed38` |
| `original-config.bin` (`CONF` @ `0x17FE00`) | `512` (`0x200`) | `12e2babde1c37f2a9c9efc5dd6eee09e156c714a09bc2f737fd7af621da8a321` |
| `original-os.nb0` (`KERN` @ `0x180000`) | `21,977,108` (`0x14F5814`) | `3e71b7a72255a7688926314886c76b232c0c39ebaf514cd7c09866d6f996497c` |
| `original-boot-logo.bmp` (`LOGO` @ `0x060000`) | `768,070` (`0xBB846`) | `658ef7aab8a779c3b02f33b041bccec9a4433e8f510e1a3d75b79ce553bf22a3` |

`original-config.bin` GFCB fields:
- `+0x00` checksum: `0xD4DFAC6B` (128-DWORD additive sum == `0x00000000`)
- `+0x04` magic: `0x42434647` (`"GFCB"`)
- `+0x4C` `image_start`: `0x80001000`
- `+0x50` `span`: `0x014F5814` (`21,977,108`)
- `+0x54` `entry`: `0x8000AADC`
- `+0x58` `sum0` (`[0, 10,000,000)`): `0xBA215316`
- `+0x5C` `sum1` (`[10,000,000, 20,000,000)`): `0x8FE2386C`
- `+0x60` `sum2` (`[20,000,000, 21,977,108)`): `0x9D896EDB`
