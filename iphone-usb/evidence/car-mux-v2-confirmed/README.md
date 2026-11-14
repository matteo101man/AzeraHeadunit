# Physical USBmux version 2 confirmation

Returned flash-drive reports inspected on 2026-10-07. Head-unit timestamps are not reliable.

The actual driver attached to the iPhone 13 (05AC:12A8), selected configuration 3, interface 1, and endpoints OUT 04 / IN 85. The completed attempt ended in state 8 (mux_version_confirmed), version 2, with two transmitted packets, one received packet, and no USB error.

Transfer evidence: the 20-byte version hello completed; the first 20-byte receive completed immediately with `00000000000000140000000200000000faceb00c`; the following 17-byte version 2 setup write completed. All 13 captured transfers completed without errors, with no dropped trace records. No fallback receive sizes were used. This proves two-way USB exchange and a valid version response, but does not isolate the prior timeout cause or establish application connectivity, pairing, or assistant functionality.

The latest session state 0 is expected after unplugging. The numbered run snapshot preserves terminal success. Flash binary hashes match the current dist files; see findings.json.

Reproduce decoding from the repository root:

```powershell
python iphone-usb/tools/read_report.py iphone-usb/evidence/car-mux-v2-confirmed/AzeraIPhone-run-00000001-report.bin
python iphone-usb/tools/read_transfers.py iphone-usb/evidence/car-mux-v2-confirmed/AzeraIPhone-run-00000001-transfers.bin
```
