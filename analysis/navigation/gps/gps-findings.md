# Car GPS position: findings (2026-11-22)

Inputs (read-only): `My Device\DiskA\application\NAVI\DrFish.exe` (sha256 6f25ab8e...4fe1e, ImageBase 0x10000, relocs stripped),
`HMA2Navi.exe`, `analysis\firmware\os-extracted\fs\Windows\gps.dll` (ImageBase 0xC07E0000), `systemCfg.xml`, registry dump.
Tools: `pe_dump.py` (capstone listing → `*.dis.txt`), `export-ghidra.py` (decompiled corpus in `ghidra\corpus\`),
`decode_hbm.py` (datagram decoder), `gps-probe.c` (car probe). P = proven from code, I = inferred.

## 1. Receiver and link
- P: DrFish links ST-Ericsson "GN_GPS_Nav_Lib" (`ST-Ericsson (UK) Ltd (c) 2009`, build Jan 20 2010), wrapped by Trimble (`[TRMB]`, "Trimble GPS/DR Lib"). Host-based baseband: DrFish uploads ROM patches (`GN_GPS_Write_GNB_Patch`, `#COMD`, `#UUUU`), the chip sends proprietary measurement messages (`#RMCH`, `#DBTT`, `#SFCH`, `#FCAL`), and DrFish computes the fix. I: GNS7560-class (`BGA_Chip`, `GPS4500_Nav`) chip. NMEA strings exist only as optional output-format templates.
- P: `COM2:` (OMAP UART2, 0x4806C000, IRQ 73, XcvrEnableGpio 213), opened by DrFish (`FUN_00011834`) with CreateFile(GENERIC_READ|WRITE, share 0 = exclusive), 115200 8N1 (DCB BaudRate 0x1C200).
- P: `GPS1:` (gps.dll) is not the receiver. It is a DR sensor driver: 10 ms GP timer, gyro over I2C3 at address 0x48 (12-bit sample summed every 10 ms), speed-pulse interrupt counter, reverse GPIO 0x5D via GIO1:, GPS 1PPS interrupt tick. It also sets the `GPS_200mEvent` event every 200 ms.

## 2. DrFish → HMA2Navi feed
- P: UDP. HMA2Navi `0x1F0C28`: socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP) and bind to INADDR_ANY:29000 (htons 0x7148). DrFish `FUN_00015004`: socket UDP, connect to inet_addr("127.0.0.1"):29000, FIONBIO, then send(…,512,flags 4).
- P: One unicast destination. There is no broadcast and no second sendto target. A second listener would need port 29000, and HMA2Navi holds it (no SO_REUSEADDR set; a reuse bind would steal datagrams from the factory nav).
- P: Rate: one datagram per GPS_200mEvent (gps.dll timer, 20 x 10 ms), with ≥51 ms debounce, so 5 Hz. The DR fields are refreshed before each send. GPS fields are written by `FUN_000126b8` after the send, when navGetFix has a new fix (I: 1 Hz). They go out in the next datagram.
- P: Reply HMA2Navi→DrFish: type 2001 (0x7D1), seq, 0x98 bytes, sent to the recorded source address (map-matching feedback). DrFish reads it non-blocking and ignores WSAEWOULDBLOCK.
- P: Datagram = global `DAT_000a4bf0` in DrFish (512 bytes, fixed VA because relocs are stripped). HMA2Navi `0x1F1344` checks `data_type == 1001` and copies 0x1B0 bytes from +8.

Datagram layout (offset = datagram offset; payload offset = minus 8). Field sources: `FUN_000126b8` (GPS), `FUN_00011e70`/`FUN_00011c14` (DR), and the HMA2Navi diag screen `0x91790..0x92400`, which labels them:

| off | type | field | evidence |
|---|---|---|---|
| 0x00 | u32 | data_type = 1001 | P both sides |
| 0x04 | u32 | sequence (+1 per send) | P |
| 0x08–0x16 | u8s | GPS/DR lib version bytes (diag "GPS/DR V%d.%d_%d.%d.%d") | P |
| 0x3C | u8 | status: 3 none, 4 2D/weak, 1 good 3D | P |
| 0x44 / 0x48 | s32 | GPS lon / lat in 1/3,600,000 deg (deg→d·m·s·ms via FUN_00011950; diag divides by 3,600,000/60,000/1000) | P units; I which is lat (LLA order). NA signs will settle it. |
| 0x50 | f64 | GPS heading deg = wrap360(90 − angle) | P formula; I north-clockwise |
| 0x58 | f64 | GPS speed m/s (diag ×3.6 "GPS Speed km/h") | P |
| 0x60 | s32 | altitude m (alt − geoid sep., set only if v_acc ≤ 1000) | I |
| 0x70/74/78 | u32 | year / month / day (diag "Date : %d/%d/%d") | P year; I month/day order |
| 0x7C/80 | u32 | PM flag, 12-h hour | P |
| 0x84/88/8C | u32 | hour / min / sec (I UTC) | P |
| 0x90 / 0x98 | f64 | PDOP / HDOP (99.0 if ≤0) | P |
| 0xA0 | u32 | satellites used | P |
| 0xA4 | u32 | fix: 0 none, 1 2D or 3D with σh²≥2500 or float>60, 2 3D | P |
| 0xA8 / 0xAC | s32 | GPS/DR fused lon / lat (same units, rad×57.2958 → mas) | P units; I order |
| 0xB0 | f64 | DR heading deg 0..360 | P |
| 0xB8 / 0xBA | u16 | sqrt(σN²+σE²), sqrt(σU²) | P formula; I metres |
| 0xC0 | f64 | DR speed m/s | P |
| 0xC8 | u32 | tacho pulses this epoch | P |
| 0xD0 | f64 | heading change (deg) | P (diag D_Heading) |
| 0xF0 | f64 | DPP m/pulse | P |
| 0xF8 | u32 | epoch ms | P |
| 0x100 | f64 | epoch distance m | P |
| 0x108 | s32 | gyro sum | P |
| 0x110 | u32 | GPS valid (fix 1/2 and >2 sats used) | P |
| 0x114/118/11C | u32 | antenna OK / gyro OK / tacho OK | P |
| 0x120 | u32 | reverse gear | P |
| 0x124 + 11·i, i<12 | bytes | sat: +1 PRN, +2 tracked, +3 valid, +4/+5 used, +6 C/N0 (≤51), +7 elev, +8 az (truncated to s8, unreliable) | P layout; I meanings |

## 3. GPS1: IOCTLs (gps.dll `GPS_IOControl` 0xC07E1EBC; globals S = 0xC07E4504)
- `0x220C44` → 0x18 bytes `{u32 tick, s32 gyro_sum, u32 0, u32 gyro_samples, u32 speed_pulses, u32 reverse_gpio}`. It is read-and-clear: it zeroes the accumulators. DrFish calls it every 200 ms. If CeSafeCopyMemory fails, it returns without LeaveCriticalSection(0xC07E4568). A bad caller buffer would therefore deadlock the driver's timer thread.
- `0x220C4C` → 4 bytes: GetTickCount of the last 1PPS.
- `0x220C50` → 0x34C bytes at 0xC07E4580: 35 x 0x18-byte records of the same sensor tuple, buffered every 200 ms from boot until DrFish starts ("rolling start"), then u32 record count (0xC07E48C8). It stops the buffering (one-shot). DrFish `FUN_00015c78` calls it once.
- No position, time or satellite data exists anywhere in gps.dll.
- Opening it from another process is not safe. `GPS_Close` (0xC07E1E60) sets the global stop flag 0xC07E4554 = 1, and every driver thread (timer, gyro, speed pulse, PPS) exits on it. Any second opener that closes its handle, including at process exit, kills DrFish's sensors until reboot. The read-and-clear IOCTL also steals gyro and pulse counts.

## 4. Recommendation
Primary option (no sockets, no devices): read DrFish's outgoing datagram from its memory. OpenProcess(PROCESS_VM_READ, DrFish pid), ReadProcessMemory(0x000A4BF0, 512). Verify the code anchors (0x15270=E3A03C71, 0x15278=E3830048, 0x1574C=E3A02C03, 0x15750=E38230E9, 0x15760=E3A02C02) and data_type 1001. Accept a copy only if two consecutive reads match, then decode it with the table. This does not touch HMA2Navi, port 29000, COM2 or GPS1:.

Startup: UComH starts DrFish in `CStateStandBy::onEntry` (UComH_New 0x161FC, systemCfg `PATH_Drfish`). It starts HMA2Navi separately (`PATH_Navi`, 0x1693C). G Market keeps UComH and uses the ISV slot, so I: both still run.

Fallback when HMA2Navi is absent but DrFish runs: bind UDP 29000 and recvfrom. Do it only when the factory nav will not start, because a bind ahead of HMA2Navi makes its bind fail ("Unable to serve on any address"). Never use SO_REUSEADDR.

Fallback when DrFish is absent: CreateProcess `\DiskA\Application\Navi\DrFish.exe` (it needs only GPS1:, GIO1:, EPS1:, COM2:), then use the primary option. Do not drive COM2 yourself: the protocol is a proprietary host-based baseband.

Must verify in the car:
- DrFish and HMA2Navi are both in the process list under G Market.
- ReadProcessMemory is permitted.
- Anchors match.
- seq increments at about 5 Hz.
- Sign of 0x44/0x48: in North America lat > 0 and lon < 0.
- Time is UTC, and month/day order.
- Static and moving behaviour: speed, heading reference, DR during tunnel/no-fix.

Probe: `gps-probe.c`. It logs `#RUN` lines with pid, navi present, anchors and error, plus raw 524-byte records, to `\DiskA3\GPSProbe\hbm.bin` for 600 s. Decode with `python -I decode_hbm.py hbm.bin --csv out.csv`. It is not built or packaged yet. It was syntax-checked only.
