# Windows CE WLAN survey request ABI

Verified 2026-10-06 against this firmware's original `analysis/firmware/os-extracted/fs/Windows/ndisuio.dll`, SHA-256 `6277e78ed11a4c5fc635250b30eacddfc05c6a75c0be050e9d272ce484547ddd`. This establishes the request ABI; it does not establish that the vehicle contains a WLAN adapter or that a physical scan succeeded.

## Exact request

| Field | ARM CE value/layout |
|---|---|
| Device | `UIO1:` NDISUIO handle |
| IOCTL_NDISUIO_SET_OID_VALUE | `0x00120814` |
| OID_802_11_BSSID_LIST_SCAN | `0x0D01011A` |
| OID field | 32-bit value at input offset 0 |
| Adapter field | 32-bit pointer to the enumerated adapter instance's UTF-16 name at offset 4 |
| Data | Four initialized zero dummy bytes at offset 8 |
| Input length | **12 bytes**, not 8 |
| Output | No scan result payload; results require a later BSSID_LIST query |

The [Microsoft CE structure](https://learn.microsoft.com/en-us/previous-versions/windows/embedded/ms901158(v=msdn.10)) contains the OID, a CE device-name pointer, and a four-byte Data member. The device name can be passed directly without OPEN_DEVICE; NULL is appropriate only when the handle was already bound. The [CE SET IOCTL documentation](https://learn.microsoft.com/en-us/previous-versions/windows/embedded/ms901413(v=msdn.10)) specifies a structure-sized input.

Although the [scan OID has no semantic data](https://learn.microsoft.com/en-us/previous-versions/windows/embedded/ms889836(v=msdn.10)), this DLL requires the complete 12-byte envelope and forwards the last four bytes. Initialize all bytes; do not rely on uninitialized padding.

## Original ARM evidence

Image base is `0xC04E0000`; these are virtual addresses. `UIO_IOControl` is the exported routine at `0xC04E2A04`.

```text
C04E2D34 ldr r3,[pc,#0x8e0]   ; literal C04E361C = 00120814
C04E2D38 cmp sb,r3
C04E2D3C beq C04E2DC8         ; SET dispatch
C04E2DC8 cmp sl,#0xc          ; input length >= 12
C04E2DCC blo C04E33E4         ; rejects short input
C04E2DD8 ldr r3,[r4,#4]       ; adapter name pointer
C04E2E84 bl C04E2248          ; resolve named/bound adapter
C04E2E98 mov r0,r4
C04E2E9C bl C04E3DF8          ; SET worker

C04E3E0C cmp r5,#0xc          ; independent worker length check
C04E3E1C ldr r7,[r6]          ; OID
C04E3E5C sub r1,r5,#8         ; NDIS payload length
C04E3E64 str r1,[sp]
C04E3E68 add r3,r6,#8         ; NDIS payload pointer
C04E3E6C mov r1,#1            ; NdisRequestSetInformation
C04E3E70 mov r2,r7            ; OID
C04E3E78 bl C04E37C8          ; common NDIS request routine
```

Do not confuse adjacent dispatch constants: `C04E3618` contains `0x120818`, whereas the SET branch loads `C04E361C`, containing `0x120814`. Desktop NDISUIO definitions using different access bits are not this CE ABI.

## Completion and result timing

The common request routine calls the adapter's NDIS request entry, checks `NDIS_STATUS_PENDING` (`0x103`) at `C04E3864..3874`, and, if pending, calls `NdisWaitEvent(event, 0)` at `C04E3878..3884`. The import stub `C04E4DF4` resolves through IAT `C04E60A8`, named `NdisWaitEvent`. The completion callback at `C04E3A50` records status and signals the event. Thus DeviceIoControl is synchronous with respect to NDIS request completion, including a pending request. This does **not** supply a separate guarantee that the over-air survey/database refresh is finished.

The [original wpa_supplicant NDIS implementation](https://android.googlesource.com/platform/external/wpa_supplicant_8/+/c05ef900568c59aed980ee1e1b3bef08c374fd8a/src/drivers/driver_ndis.c) defines the scan numeric constant and supplies four bytes to the setter. Its legacy scan routine schedules result retrieval seven seconds after submission. A seven-second wait in the separate helper process followed by the already-validated BSSID_LIST query is consequently supported by a working primary implementation, but is not a universal completion guarantee. Report request acceptance and driver-reported results separately; empty results must not imply that WLAN hardware is absent.

## Implementation boundary

Only submit this single scan setter after identifying the enumerated adapter as WLAN through its reported physical medium or supported 802.11 network types. Preserve adapter-name storage until the synchronous call returns. Submit once, wait only after success, and handle rejected/unsupported requests explicitly. Continue to bound and validate the later BSSID_LIST buffer.

This survey asks the NIC to find infrastructure/independent BSSs on permitted channels using active, passive, or combined scanning. It does not select an SSID, add credentials, or change association. Do not copy wpa_supplicant's radio-enable/disconnect preparation: this helper has authorization for discovery only. No registry, SSID, key, association, radio-power, or disassociation setters are needed.
