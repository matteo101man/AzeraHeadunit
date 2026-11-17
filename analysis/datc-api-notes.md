# LibDATC.dll (factory climate library) API notes

Source: `My Device/DiskA/application/AV/LibDATC.dll` (ARM PE, image base 0x100000, 33 exports),
callers in `HGAMedia.exe.named.arm.txt`, `UComH_New.exe.named.arm.txt`. All addresses are VAs.

## 1. Device / function ids
- DATC device byte = **0x31**.
  - UComH: `0x21a58 cmp r7,#0x31` -> logs "DEV_ID_DATC : 0x%x, FuncCode..." (0x21a64), then joins the forward path 0x218e8 (same as 0x30/0x32/0x33/0x36).
  - HGaMedia device switch at 0x28678 (`ldrb r3,[sb]` = pkt[0]), `0x28854 cmp sl,#0x31; beq 0x28f98` -> `lDATCHandleReceivedProtocol(pkt)`.
  - LibDATC itself: `CDATC::ModeStart` accepts only nDevId 0x31 (0x101078); all its sends use dev 0x31.
- Inbound function codes (jump table 0x102430, fc = pkt[2], range 0x92..0x9B):

| FC | handler | min len (pkt[1]) | content |
|----|---------|-----|---------|
| 0x92 | 0x101dec RcvEvtSetting | 0x0b | main display state (10 bytes, below) |
| 0x93 | 0x1012f4 RcvEvtFrTempSetting | 0x08 | DrC, DrF, PsC, PsF, AmbC, AmbF |
| 0x94 | 0x101250 RcvRespSetting | 0x04 | 3 bytes -> version/type block (+0x14) |
| 0x95 | none (logs "not defined") | | |
| 0x96 | 0x101638 RcvEvtSpeed | 0x02 | 1 byte (+0x1c) |
| 0x97 | 0x1016a8 RcvEvtMonitorData | 0x03 | DiagMode, value (+0x20) |
| 0x98 | 0x10175c | 0x02 | 1 byte, 0 or 3 (+0x24) |
| 0x99 | 0x101118 RcvEvtHeightDamping | 0x05 | air-suspension; sets OSD flag, mask 0x40 |
| 0x9A | 0x1022cc RcvRespStatusAll | 0x12 | full status (0x92 block + 0x94/0x96/0x97/0x98 parts); **clears OSD flag** (0x102398) and kills the retry timer |
| 0x9B | 0x1011b0 RcvEvtHeight | 0x02 | air-suspension; sets OSD flag, mask 0x40 |

Outbound (LibDATC -> lCommSendData(dev, fc, data, len)): 0x31/0x8A [01] "SndReqStatus" (0x1017d8), 0x31/0x01 no data (lDATCRequestModeStart, 0x1010ec).

### 0x92 payload (p = pkt+3), parser 0x101dec
- p[0]: bit7 TempUnit (+0xe), bit6 AC (+3), bit5 Intake (+2), bit4 Auto (+1), bits3..0 DatcDisp/ModeDisp (+0, kept only if <7).
- p[1]: bits7..6 AutoDefogBlink (+0x13, <2), bits5..4 ClusterIon (+0x12, !=3), bits3..2 Dual (+5, <2), bits1..0 AQS (+4, <2).
- p[2]: high nibble SubBlower (+0xb, kept if <10 and !=1; mask |=8), low nibble MainBlower (+0xa, kept only if 1..9; mask |=8). A 0 is ignored, so the stored blower never becomes 0.
- p[3]: bits5..4 AirFilter (mask |=0x100), **bit3 ChangeReqDisp -> OSD flag (+0xc)**, bits2..0 OffDisp (+6, <3).
- p[4..9]: DrC, DrF, PsC, PsF, AmbC, AmbF (same as 0x93).
- Update mask (returned, and kept for lDATCGetUpdateItem): reset to 0 on each 0x92, then |=3 always (0x101f00), |=8 blower, |=4 ambient, |=0x100 air filter, |=1/2 from driver/passenger temperatures.

### Temperature encoding (0x1012f4)
Stored as tenths of a degree, 0xFFFF = invalid / "- -". A raw byte of 0x3F (set temp) or 0xFF (ambient) means "no change".
- Set C: raw 2..0x20 -> (raw+0x20)*5, so 17.0..32.0 C in 0.5 steps; raw 0,1 or >=0x21 -> 0xFFFF.
- Set F: raw 2..0x1E -> (raw+0x3C)*10, so 62..90 F; raw <=1 or 0x1F/0x20 -> 0xFFFF.
- Ambient C: raw 2..0xCA -> (raw-0x52)*5 (int32), i.e. raw/2-41 C. Ambient F: raw 2..0xB6 -> (raw-0x2A)*10.

## 2. Call signature / init
- `int lDATCHandleReceivedProtocol(const BYTE *pkt)`: a single pointer to the **whole packet including the device byte**. The DLL reads len = pkt[1] and fc = pkt[2] and parses payload at pkt+3 (0x10241c..0x102448). HGaMedia passes `sb` = the raw packet (0x28f9c).
- Return value: the update mask (>0) or -1 for bad or unknown packets. **It also returns -1 when `lSystemGetLoadLevel()==0`** (0x102514..0x102530), even though the state was already parsed. HGaMedia sets the load level with `lSystemSetLoadLevel(3)` on E0/1B (0x26298), and acts only when the result is >0 (0x28fac).
- No init call is needed. HGaMedia never imports ModeStart, ModeEnd or RequestModeStart. The CDATC global (0x105060) is built by the CRT initializer at DLL load (0x102c7c -> ctor 0x101cbc). The constructor allocates its blocks, sets TempUnit to 1, and **immediately calls SndReqStatus**: lCommSendData(0x31,0x8A,[1],1) plus `SetTimer(NULL,0,1000,cb 0x101000)`. If the loading thread pumps messages, that timer resends up to 6 times until a 0x9A reply arrives.

## 3. Getters (all take no arguments; HGaMedia popup = CHMIMessage handler 0x57f88)
| export | impl | returns |
|---|---|---|
| lDATCGetUpdateItem | 0x1025a4 | DWORD mask of the last packet (bits above; 0x40 = suspension, 0x80 is tested by HGaMedia but never set by this DLL) |
| lDATCIsOsdDisp | 0x1026f4 | BYTE, 1 = the car asked for the OSD popup (p[3] bit3, or 0x99/0x9B) |
| lDATCResetOsdDisp | 0x101cac | clears the OSD flag (void) |
| lDATCGetDrTemp / GetPsTemp | 0x101a48 / 0x101a64 | WORD in tenths of a degree, in the current unit (F if TempUnit==1, otherwise C); 0xFFFF = invalid |
| lDATCIsMinDrTemp/IsMinPsTemp | 0x1018ec/0x101978 | 1 if C<17.5 or F<63 ("LOW") |
| lDATCIsMaxDrTemp/IsMaxPsTemp | 0x1018a0/0x10192c | 1 if (C>31.5 or F>89) and !=0xFFFF ("HIGH") |
| lDATCGetOutSideTemp | 0x101a80 | int, tenths of a degree in the current unit; 0xFFFF = invalid |
| lDATCIsMin/MaxOutTemp | 0x101a0c/0x1019b8 | <-40.0 / >60.0 C (>140 F) |
| lDATCGetTempUnit | 0x102610 | BYTE 1 = Fahrenheit, 0 = Celsius |
| lDATCGetBlower | 0x1025b4 | BYTE 1..9 (HGaMedia draws only 1..9, at 0x58644) |
| lDATCGetAutoDisp | 0x102624 | BYTE 1 = AUTO |
| lDATCGetOffDisp | 0x102708 | BYTE 0..2. 0 -> HGaMedia hides the popup (0x58188 -> 0x54870); 2 = "OFF" layout (0x58424) |
| lDATCGetDatcDisp | 0x1025ec | BYTE mode 1..6 (airflow icon index-1, 0x58204); 6 + AutoDefogBlink -> 300 ms blink timer 0xC |
| GetAcDisp/GetIntakeDisp/GetDualDisp/IsAqsDisp/GetClusterlonDisp/IsAutoDefogBlink | +3/+2/+5/+4/+0x12/+0x13 | BYTE flags |
| lDATCGetDrTempCnt/PsTempCnt | 0x101ba4/0x101a9c | WORD step index (used for the full-screen bar) |
| lDATCGetMonitorData | 0x102754 | BYTE* {DiagMode, value} |
| lDATCGetAirSuspend | 0x102600 | BYTE* suspension block |
| lDATCIsAirFilterDisp | 0x10271c | BYTE |
| lDATCGetDatcVersionType | 0x10278c | BYTE |

Temperature text in HGaMedia (0x586dc..0x58884): 0xFFFF -> "- -", IsMin -> "LOW", IsMax -> "HIGH", F -> "%2d" (v/10), C -> "%2d.%1d" (v/10, v%10).

### Show/hide logic (0x57f88, entered via UI message 0xB002 / module 0x1C, posted at 0x28fd4 when the return value is >0)
1. `mask=GetUpdateItem(); osd=IsOsdDisp(); ResetOsdDisp();` (0x57fac..0x57fec).
2. If `osd==0` and the popup is not already showing (`this+0x3c != 0x1c`), return without action (0x5801c..0x58044). So a new popup appears **only when IsOsdDisp()!=0**. While it is showing, every update redraws it.
3. If mask has 0x40 or 0x80, draw the suspension view (0x58c2c). Otherwise, if `GetOffDisp()==0`, hide (0x54870) and return.
4. Draw the fields. If osd: `lSystemSendDispMode_New(h,0x11,1)` (0x58ee0). If the 4th argument is nonzero, call 0x54974, which does KillTimer and `SetTimer(hwnd,0x3D28,5000)` plus `SetWindowPos(HWND_TOPMOST, 0,0,800,72, SWP_SHOWWINDOW)`, so the popup is a 800x72 bar at the top for **5 s, restarted on each update**. Set this+0x3c=0x1c.
5. Hide (0x54870): KillTimer 0x3D28/0xB/0xE, `lSystemSendDispMode_New(h,0x10,1)` if showing, clear state.

## 4. Exports / imports
Exports (ordinal: name @RVA): 1 GetAcDisp 264c, 2 GetAirSuspend 2600, 3 GetAutoDisp 2624, 4 GetBlower 25b4, 5 GetClusterlonDisp 2734, 6 GetDatcDisp 25ec, 7 GetDatcVersionType 278c, 8 GetDrTemp 25c8, 9 GetDrTempCnt 26a4, 10 GetDualDisp 2660, 11 GetIntakeDisp 2638, 12 GetMonitorData 2754, 13 GetOffDisp 2708, 14 GetOutSideTemp 25e0, 15 GetPsTemp 25d4, 16 GetPsTempCnt 26c0, 17 GetTempUnit 2610, 18 GetUpdateItem 25a4, 19 HandleReceivedProtocol 2594, 20 IsAirFilterDisp 271c, 21 IsAqsDisp 2764, 22 IsAutoDefogBlink 2778, 23 IsMaxDrTemp 2680, 24 IsMaxOutTemp 26e8, 25 IsMaxPsTemp 2698, 26 IsMinDrTemp 2674, 27 IsMinOutTemp 26dc, 28 IsMinPsTemp 268c, 29 IsOsdDisp 26f4, 30 ModeEnd 2584, 31 ModeStart 2574, 32 RequestModeStart 2568, 33 ResetOsdDisp 2748 (all prefixed lDATC).

Imports: COREDLL (ordinals 875 SetTimer, 876 KillTimer, memcpy, memset, new/delete, CRT), **LibComm.dll** (lCommRetailMsg, lCommSendData), **LibSystem.dll** (lSystemGetLoadLevel). LibSystem in turn imports LibAUX, LibBackup, LibCDP, LibComm, LibIPOD, LibRadio, LibSound, LibTMU, LibUSB, LibVideo and LibXM, so LoadLibrary pulls in that whole chain from \DiskA\Application\AV (put that folder first on the DLL search path, or use full paths). None of the .data sections are shared, so state is per process.

## 5. Does it talk to the car?
Yes, a little. At DLL load (ctor) and on each 1 s timer retry (up to 6 times) it sends lCommSendData(0x31,0x8A,[01],1) "SndReqStatus". lDATCRequestModeStart sends 0x31/0x01. lCommSendData (LibComm 0x101b84 -> 0x101790) queues the frame for LibComm's sender (towards UComH/MICOM). This is a harmless status query that the factory app also sends, but a host process will emit it once on LoadLibrary, plus retries if its thread pumps messages. No other sends; the getters are pure memory reads. Avoid calling RequestModeStart/ModeStart/ModeEnd.

## Raw packet layout (whole packet p[] = [0x31, len, fc, payload...], p[3] = first payload byte)
The DLL checks len = p[1] against a minimum. len counts fc + payload, so fc 0x92 with len>=0x0B has 10 payload bytes, p[3..12].

### fc 0x92 main state (0x101dec, requires p[1] >= 0x0B, check at 0x101e00; copies p[3..12] at 0x101e1c)
| byte | bits | field (getter) | rule / evidence |
|---|---|---|---|
| p[3] | 7 | TempUnit (GetTempUnit), 1=F 0=C | always stored, 0x101e58 |
| p[3] | 6 | AC (GetAcDisp) | 0x101e68 |
| p[3] | 5 | Intake (GetIntakeDisp), recirculation vs fresh; polarity unverified | 0x101e7c |
| p[3] | 4 | AUTO (GetAutoDisp), 1=AUTO | 0x101e90 |
| p[3] | 3..0 | DatcDisp airflow mode (GetDatcDisp), kept if <7 | 0x101ea8; HGaMedia shows icons 1..6, and 6 + AutoDefogBlink blinks, so 6 is probably defrost (0x58204..0x58268) |
| p[4] | 7..6 | AutoDefogBlink, kept if <2 | 0x101ef8 |
| p[4] | 5..4 | ClusterIon, kept if !=3 | 0x101f34 |
| p[4] | 3..2 | Dual, kept if <2 | 0x101f60 |
| p[4] | 1..0 | AQS, kept if <2 | 0x101f8c |
| p[5] | 3..0 | Main blower (GetBlower) = raw, stored only if 1..9; 0 and 10..15 are ignored (the old value stays); mask |= 8 | 0x101fec..0x102034 |
| p[5] | 7..4 | Sub blower, stored if <10 and !=1; mask |= 8 | 0x101fac |
| p[6] | 5..4 | AirFilter, kept if <2; mask |= 0x100 | 0x10205c |
| p[6] | 3 | **ChangeReqDisp -> OSD flag (IsOsdDisp)**, overwritten on every 0x92 | 0x102094 |
| p[6] | 2..0 | OffDisp (GetOffDisp) 0/1/2, kept if <3 | 0x1020c0 |
| p[7..12] | | DrC, DrF, PsC, PsF, AmbC, AmbF, same encoding as 0x93 | ambient at 0x1020dc/0x102180, temperatures via 0x1012f4 at 0x102230 |

### fc 0x93 temperatures (0x1012f4, requires p[1] >= 0x08; uses p[3..8])
| byte | field | raw -> stored (tenths, 0xFFFF = "- -") |
|---|---|---|
| p[3] | Driver C | 0x3F = no change (no mask bit). Otherwise mask|=1; 2..0x20 -> (raw+32)*5 = 17.0..32.0 C; 0, 1, 0x21..0xFF -> 0xFFFF (0x101374) |
| p[4] | Driver F | >=0x21 = no change. Otherwise mask|=1; 2..0x1E -> (raw+60)*10 = 62..90 F; 0, 1, 0x1F, 0x20 -> 0xFFFF (0x1013a8) |
| p[5] | Passenger C | same as p[3]; mask|=2 (0x1013e0) |
| p[6] | Passenger F | same as p[4]; mask|=2 (0x101414) |
| p[7] | Outside C | 0xFF = no change. Otherwise mask|=4; 2..0xCA -> (raw-82)*5 (raw/2-41 C); else 0xFFFF (0x101450) |
| p[8] | Outside F | 0xFF = no change. Otherwise mask|=4; 2..0xB6 -> (raw-42)*10; else 0xFFFF (0x1014dc) |

Both units are stored. The getters return the value for the current TempUnit (0x101a48).
- LOW/HIGH (0x1018a0..0x101978): C <175 -> LOW (raw 2 = 17.0), C >315 -> HIGH (raw 0x20 = 32.0). F <630 -> LOW (raw 2 = 62), F >890 -> HIGH (raw 0x1E = 90).
- Outside temperature is shown as "LOW"/"HIGH" below -40.0 C or above 60.0 C / 140 F.

### Unit
Only the 0x92 packet sets the unit, from p[3] bit7 (0x9A full status carries the same byte; see below). 0x93 does not carry it. Before any 0x92 arrives the DLL defaults to 1 = F (ctor 0x101d94).

### Change markers / update mask (CDATC+0xC = lDATCGetUpdateItem)
| bit | meaning | set by |
|---|---|---|
| 0x01 | driver temperature changed | 0x93/temperature bytes, and **always** on 0x92 |
| 0x02 | passenger temperature changed | same, and always on 0x92 |
| 0x04 | outside temperature | ambient bytes != 0xFF |
| 0x08 | blower | p[5] valid nibble |
| 0x40 | suspension | 0x99/0x9B (these also set the OSD flag) |
| 0x100 | air filter | p[6] bits 5..4 < 2 |
- 0x92 resets the mask to 0 first (0x101e18) and then always ORs in 3 (0x101f00). The bits therefore do not mean "the user changed something"; only ChangeReqDisp does.
- 0x93 returns its bits but does **not** store them to +0xC, and does not touch OSD (dispatcher 0x102480). On its own it never triggers a new popup in HGaMedia.
- 0x9A full status (p[1] >= 0x12): p[3..13] are parsed with the 0x92 layout, then **the OSD flag is cleared** (0x102398). Use it as a silent state sync.
