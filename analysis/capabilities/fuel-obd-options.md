# Fuel level through an external vehicle interface

Research date: 2026-10-06. Target: the user's 2013 US Hyundai Azera and original Windows CE 6 headunit. This investigation used external primary sources; it sent no commands to a vehicle and changed no app or original firmware.

## Result

Fuel level can potentially be requested through the car's diagnostic connector. **Support for fuel level on this particular Azera is unverified.** The standard candidate is Service 01, PID 2F, returning a one-byte percentage. Its existence in the standard or in a scanner's menu does not prove the vehicle implements it. A supported-PID check and a valid response on the actual car are needed. [Elm Electronics ELM327 datasheet](https://www.elmelectronics.com/wp-content/uploads/2016/07/ELM327DS.pdf), [CSS Electronics PID table](https://www.csselectronics.com/pages/obd2-pid-table-on-board-diagnostics-j1979).

This is a second, separate problem from getting the value into Homebrew. A working OBD reader does not establish that the headunit can communicate with that reader. The local firmware investigation is recorded in [fuel-level-access.md](fuel-level-access.md); it has not established a native headunit fuel getter.

## Smallest useful test on the actual vehicle

Requirements: an existing compatible diagnostic reader that can report supported live PIDs and raw responses, or an ELM-compatible adapter connected to a laptop/phone that can save a terminal transcript. It must connect through its own supported host interface. No headunit Bluetooth compatibility is assumed. Park the car; ignition ON is normally sufficient for this test, with the engine stopped. The adapter manufacturer documents connection and terminal baud settings. Elm's datasheet describes reset, automatic protocol selection and the Service 01 support query. [ELM327 datasheet](https://www.elmelectronics.com/wp-content/uploads/2016/07/ELM327DS.pdf).

For an ELM-compatible terminal, send commands sequentially and wait for each prompt. These AT commands configure/reset the adapter, while the `01` commands request current diagnostic data; this is not electrical listen-only CAN capture.

```text
AT Z
AT SP 0
AT H1
01 00
```

Preserve responder headers, protocol reported by the adapter, and complete responses. An adapter may show CAN length/framing bytes in addition to the diagnostic payload. Parse the payload, not arbitrary positions in the printed line.

1. For each responding ECU, a valid `41 00 A B C D` payload advertises PIDs 01 through 20. PID 20 is advertised by bit 0 of D (`D & 01`). If absent, that ECU has not advertised the next supported-PID block.
2. If PID 20 is advertised, request `01 20`. A valid `41 20 A B C D` advertises PIDs 21 through 40. PID 2F is bit 1 of B (`B & 02`, equivalently the big-endian 32-bit bitmap masked by `00020000`). Decode each responder separately; do not combine bits from different ECUs.
3. Only when a responder advertises 2F, request `01 2F`. Accept its valid `41 2F A` payload. Fuel level is `100 × A / 255` percent. Example `A=80` hex gives about 50.2%. Zero is a valid result; a timeout, `NO DATA`, invalid framing or negative response is **unavailable**, never zero fuel. [CSS Electronics PID table](https://www.csselectronics.com/pages/obd2-pid-table-on-board-diagnostics-j1979).
4. Save the raw transcript plus approximate dashboard gauge reading. Take a few readings several seconds apart, then repeat on a later trip or after a normal refuel. Do not confuse fuel trim, consumption/MPG, or fuel pressure with tank level. A valid percentage is not calibrated litres or distance to empty.
5. End the test and disconnect the interface. No code clearing, actuator tests, calibration, security access, guessed manufacturer messages or diagnostic-session changes are needed. There is no need to poll at animation-frame speed; any later display should use modest polling, timestamps and an explicit stale/unavailable state.

The bitmap arithmetic above is the direct derivation of the documented most-significant-bit-first supported-PID format. This exact car has not been tested, so there is no saved Azera response or confirmed protocol here. Automatic detection avoids assuming a particular CAN speed/addressing from the model year.

### Captured-response decoder included with this investigation

`fuel_pid_decode.py` opens only a local JSON file; it contains no serial, Bluetooth, network or vehicle connection code. Provide **de-framed diagnostic payloads** with each responder preserved:

```json
[
  {"ecu": "7E8", "payload": "41 00 00 00 00 01"},
  {"ecu": "7E8", "payload": "41 20 00 02 00 00"},
  {"ecu": "7E8", "payload": "41 2F 80"}
]
```

This is synthetic example data, not an Azera capture. Run `python analysis/capabilities/fuel_pid_decode.py path/to/capture.json`. It prints the next bounded read needed, or valid captured percentage after that same ECU advertises both support blocks. It ignores a fuel value without the support chain, rejects malformed/negative payloads and conflicting snapshots, and never turns missing data into 0%. It does not automatically parse ELM headers/ISO-TP framing; keeping that step explicit avoids associating a response with the wrong ECU.

Validation: `python analysis/tests/test_fuel_pid_decode.py` passes eight tests covering supported percentage, valid empty tank, missing block, unsupported fuel, missing value, separate ECU replies, malformed/negative replies, and conflicting snapshots.

## If standard fuel level is absent

| Candidate | What would establish it | Current status |
|---|---|---|
| OEM diagnostic live parameter from engine ECU or cluster | Exact-year/module data coverage or actual supported live-data result, with units and validity | Unverified. Obtain OEM service information or a diagnostic-tool supported-data report before implementing requests. |
| Existing broadcast CAN fuel signal | Verified vehicle wiring/network location, silent capture, correlation across real gauge/refuel changes, validated decoding | Plausible investigation path, not a discovered signal. OBD socket access does not imply access to every body/cluster bus behind a gateway. |
| Existing headunit/Micom cached data | Decoded original message/getter with observed valid readings | Separate local investigation; no verified fuel field currently. |

OBDLink's 2021 vendor coverage PDF includes Azera 2006–2019 and lists Hyundai cluster modules among supported module categories. This supports investigating manufacturer diagnostics, **not** a claim that 2013 Azera fuel live data is included. Its older 2020 PDF only listed Azera 2018–2019, illustrating why an outdated model table cannot settle compatibility. The vendor's current support article says OEM live parameters must be checked separately and describes Hyundai/Kia enhanced add-ons as MX+ exclusive. No purchase recommendation or guaranteed fuel capability follows from those claims. [2021 coverage PDF](https://www.obdlink.com/wp-content/uploads/2021/11/mxp-enhanced-diag-support-coverage2021-10-21.pdf), [2020 coverage PDF](https://www.obdlink.com/wp-content/uploads/2020/09/oem-specific_coverage.pdf), [vendor diagnostic guide](https://support.obdlink.com/support/solutions/articles/43000711154-get-started-with-diagnostics).

No Hyundai primary document found in this search establishes a 2013 Azera PID 2F support bitmap, proprietary fuel request, CAN arbitration ID, byte location or scaling. Fuel-gauge references in an owner's manual are not evidence of a diagnostic interface. Consequently this report contains no guessed CAN ID or proprietary PID.

## Bringing verified data into Homebrew

| Route | What is needed before implementation |
|---|---|
| Native existing headunit cache | Proven firmware field and live vehicle validation. Best route if discovered, since it avoids an added adapter. |
| USB or serial diagnostic adapter directly to CE | CE 6 ARM driver for the exact USB device/interface, a verified new COM port and permissions, compatible adapter protocol, and no conflict with OEM USB/GPS/Bluetooth ownership. A desktop Windows driver alone is insufficient. Do not open existing OEM COM ports as a probe. |
| Phone/laptop reads OBD and forwards a small telemetry record | A separately verified bidirectional connection into the headunit, a listener and bounded data format including timestamp/source/validity. Bluetooth audio playback does not itself provide a data socket. |
| USB file import | A saved test transcript/report can be moved on the USB for development and support; this is a historical snapshot, not a live fuel gauge. A continuous file bridge would itself need supported hardware and synchronization. |

The recovered Bluetooth music/hands-free path has not established a general SPP/RFCOMM client for an OBD adapter. Wi-Fi capability, if present in firmware, does not establish an active usable network interface in this car. Neither should be presented as an available telemetry route until validated. A future fuel display should appear only for verified data, show freshness, and retain unavailable state on disconnect.

## Sources and References

1. [Elm Electronics ELM327 datasheet](https://www.elmelectronics.com/wp-content/uploads/2016/07/ELM327DS.pdf): primary adapter documentation, Service 01 support-bitmaps, reset/automatic protocol selection, and distinction between read/control/clear services.
2. [CSS Electronics OBD2 PID table](https://www.csselectronics.com/pages/obd2-pid-table-on-board-diagnostics-j1979): interface vendor's PID 2F one-byte scaling and OBD response structure.
3. [CSS Electronics OBD2 DBC documentation](https://www.csselectronics.com/pages/obd2-dbc-file): a standard decoding database does not guarantee a vehicle supports its PIDs; OEM rules need their own verification.
4. [OBDLink 2021 coverage PDF](https://www.obdlink.com/wp-content/uploads/2021/11/mxp-enhanced-diag-support-coverage2021-10-21.pdf): Azera coverage row and Hyundai module list, not fuel-specific live-data proof.
5. [OBDLink 2020 coverage PDF](https://www.obdlink.com/wp-content/uploads/2020/09/oem-specific_coverage.pdf): older coverage differs.
6. [OBDLink current diagnostic guide](https://support.obdlink.com/support/solutions/articles/43000711154-get-started-with-diagnostics): separates generic data from manufacturer diagnostics and live-parameter support.

Searches covered eight initial variations including Hyundai OEM service/manual hosts, Elm-supported PID requests, ScanTool fuel PIDs, and vendor Hyundai enhanced diagnostics, followed by targeted coverage/scale checks. No forum PID-support claim was used as proof.
