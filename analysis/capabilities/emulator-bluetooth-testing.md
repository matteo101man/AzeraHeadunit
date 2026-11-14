# Testing genuine Bluetooth with the Azera desktop emulator

October 7 correction: the current CERF source now implements Azera external
COM4 16550 registers at 0x18000000/GPIO28. The older hardware inventory below
predates that implementation. The external UART starts without a Parrot peer,
and its unattached transmission path drops bytes; no host Bluetooth audio bridge
is attached. See analysis/prototypes/bt-route-proof/README.md for the current
source audit and existing-native-frame-audit.json for captured frame evidence. Original ARM
source-request forwarding and synthetic notification processing now have
separate executed proofs in that directory. Neither proves physical car audio.

Reviewed October 6, 2026. No PC pairing, adapter configuration, device ownership
changes, or car hardware changes were performed for this theoretical question.

**Possible in principle, but the PC's Bluetooth adapter alone does not connect
to this firmware.** The current emulator has no working Azera Bluetooth module
or host-adapter bridge. Pairing a phone with Windows would prove a Windows
connection; it would not by itself make the emulated Hyundai application see a
connected phone.

## Current firmware-to-hardware boundary

The original `HGaPcomH.exe` owns `COM4:`. `btNeoP.exe` exchanges proprietary
Parrot commands/status through that process, rather than Windows desktop
Bluetooth APIs. Firmware evidence includes `*PSTU`, `*PKEV=`, `*PATR=`, `CK5050P`,
Parrot updater paths, separate Bluetooth UI and module control processes.

The physically collected registry is more specific than a generic UART claim:

| Guest interface | Original registry hardware |
|---|---|
| MCU / COM1 | `uart.dll`, physical `0x4806A000`, IRQ 72 |
| Bluetooth / COM4 | `quart.dll`, physical `0x18000000`, IRQ 156, GPIO 28 |
| COM5 | `quart.dll`, physical `0x18200000`, IRQ 157, GPIO 29 |

These values are in `analysis/platform-registry-readable.txt`, lines 297–351.
COM4 is an external UART device, distinct from the OMAP UART1 MCU simulation.

The inspected CERF source implements OMAP UART1/2/3 at `0x4806A000`,
`0x4806C000`, `0x49020000`. In the Azera build, only UART1 attaches the experimental
`AzeraMicomPreview` response/input fixture. Other UART reads return no received
bytes and writes are diagnostic output. No Azera external COM4/quart peripheral,
Parrot module peer, host Bluetooth API connection, or USB adapter passthrough
was found in the inspected board/SoC code. Source anchors:

* `cerf/socs/omap3530/omap3530_uart.cpp`: UART read/write behavior, lines 208–288;
  bank address definitions near lines 470–500.
* `cerf/socs/omap3530/azera_micom_preview.h`: MCU packet fixture, not Bluetooth.
* `cerf/peripherals/serial/host_serial_forward.h/.cpp`: genuine raw host COM
  forwarding exists elsewhere in CERF, with baud/framing and control lines.
  It is not currently attached to Azera COM4. CERF's local
  `docs/website/content/articles/pc-cards.md` documents this generic forwarder.
* `cerf/boards/ford_sync2/ford_sync2_bt_hci.h/.cpp`: a different board has a
  Broadcom HCI startup-response fixture. It is not an Azera/Parrot module and
  does not supply live phone pairing to this board.

All paths above are relative to `analysis/emulator-tools/cerf-source`.

## Software bridge using the PC's adapter

A potential implementation would be:

`Phone <-> host Bluetooth audio/control backend <-> Parrot protocol translator`

`<-> emulated external UART COM4 <-> original HGaPcomH/btNeoP <-> homebrew`

The host backend must receive phone music, so it needs the **A2DP sink** role,
plus a supported route for AVRCP control/metadata. Ordinary adapter presence
or pairing support does not establish those specific software interfaces.
Microsoft documents a native `AudioPlaybackConnection` API that enables a PC
to receive audio from a phone and play it on PC audio endpoints, with explicit
connection states. This provides a plausible audio/backend foundation, not a
ready-made Parrot emulator. [Microsoft's remote Bluetooth audio documentation](https://learn.microsoft.com/en-us/windows/apps/develop/media-playback/enable-remote-audio-playback).

The translator must implement the firmware's actual initialization,
device/address/version queries, pairing list/state events, connection/A2DP
transitions, command acknowledgments, error paths, and transport operations.
It must keep host observations distinct from fabricated responses. COM4 also
needs the driver's external-UART register/IRQ behavior, or an explicitly
labelled replacement guest stream driver backed by the host bridge. Neither
currently exists.

Music could be played through host speakers while genuine state/control events
are translated to the guest. That would test the application's handling of a
real phone connection through our replacement bridge. It would still not test
the original car's Bluetooth module, DSP/amp or speaker wiring.

Track title/artist require a separate metadata path; audible A2DP music alone
does not establish that it exists. AVRCP specifies media metadata transfer, but
our host backend must expose it and the old Parrot-to-Hyundai interface must
actually carry it. We have not confirmed either integration path here.
[Bluetooth SIG AVRCP specification](https://files.bluetooth.com/wp-content/uploads/dlm_uploads/2024/10/AVRCP_v1.6.3.pdf).

## Original module passthrough

An attached compatible original Parrot module could theoretically provide the
real radio/profile behavior, with a host serial interface forwarded into a
properly emulated guest COM4. That needs the correct physical UART link,
electrical levels, power/reset/control behavior, protocol version and independent
audio route. A normal PC Bluetooth adapter is not that module. No compatible
external module attachment has been identified, and this research does not
propose removing parts from the user's vehicle.

## What can be tested today

The current original-ARM fixtures can verify homebrew requests reach the OEM
Bluetooth dispatcher and that disconnected/partially connected cached-state
fixtures block transport keys. The validated previous/next path is
`C9 02 52 00/01` via `PComh`; ten routing/state cases passed in
`usb-sky-menu/v4-bluetooth-arm-validation.json`. Those controlled states are
not real pairing, audio reception, or phone metadata.

A simulated module or recorded-response replay could expand UI/state tests.
Genuine PC phone pairing/audio testing requires the software bridge described
above. Validation of the existing module's song metadata and full source/play/
pause contract still requires actual firmware/module observations, such as a
stationary in-car trace with a paired phone and two known tracks.
