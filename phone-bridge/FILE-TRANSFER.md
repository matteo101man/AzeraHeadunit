# Azera file transfer v1

The standalone headunit now has **Phone → File transfers**. Select Internal inbox
or USB / SSD inbox, then Enable receiving. The selection is locked while the
worker runs. Stop / cancel and app shutdown signal that worker and wait for its
actual exit. Receivers are off by default; starting a page does not enable them.

The new application protocol travels as ordinary `AB_TEXT` messages through the
existing authenticated ESP32-S3 BLE/USB bridge. Firmware and USB frame layout
are unchanged. This does not add CarPlay, Android Auto, AirDrop, OBEX or a CE IP
interface. The factory audio/call Bluetooth backend remains independent.

## Receiver behavior

- One file at a time, up to 64 MiB, using fixed-size chunks and bounded queues.
- Explicit destination: `\DiskA3\GMarketInbox` or `\DiskB\GMarketInbox`.
- Keeps 8 MiB free beyond the declared file size. Space query failures and
  insufficient capacity are distinct errors. The real CE RAM filesystem failed
  the space gate in the initial native fixture; the final proof uses the actual
  shared-drive filesystem and the product's USB destination selector.
- Basenames contain at most 64 ASCII letters, digits, spaces, dots, underscores
  and hyphens; the first character is alphanumeric and the last is not a space
  or dot. No path components are accepted.
- Writes to `<transfer-id>.azpart` with CREATE_NEW. Existing destination files
  are never overwritten. Full size and CRC32 must match before flush, close and
  same-directory MoveFile publish the final file.
- Cancelling, losing the bridge epoch or inactivity beyond 30 seconds removes
  a known partial file. Failed close/delete cleanup blocks another receiver
  start until restart; it does not report successful cleanup.
- CRC32 detects corruption. The existing BLE pairing/authentication provides
  link authentication; CRC32 is not cryptographic authentication.

## Wire grammar

Messages are ASCII and fit within the bridge's existing 192-byte message limit.
Fields `id`, `size`, `crc`, `offset`, `next` and `code` are exactly eight uppercase
hexadecimal digits. IDs are nonzero and scoped to the current bridge connection.

| Message | Meaning |
| --- | --- |
| `AZF1 B id size crc name` | Begin a file with total size and whole-file CRC32 |
| `AZF1 D id offset hex-data` | Write 1–64 bytes at the next expected offset |
| `AZF1 E id` | Verify the complete file and publish it |
| `AZF1 C id` | Cancel this transfer |
| `AZF1 A id next` | Volatile write acknowledgement; request the next chunk |
| `AZF1 R id code` | Terminal result; code zero confirms the published file |

Stop-and-wait sender: do not send the next application message before A/R.
Retrying the exact last data message acknowledges it without writing twice.
Changed retries and offset gaps are rejected. A matching repeated Begin returns
the current offset, while a conflicting active Begin returns busy. A repeated
End after successful completion returns success without publishing twice.

Result codes: 0 saved, 1 format, 2 busy, 3 filesystem I/O, 4 order/identity,
5 size, 6 checksum, 7 cancelled, 8 receiving disabled. A nonmatching ID does not
cancel the active file. A bridge write acknowledgement alone does not confirm
file receipt. Losing the final result leaves completion unverified.

## Phone implementations

`iphone/AzeraFileSender.swift` is shared by the SwiftUI companion and a native
Foundation interop test. The file picker grants access to the chosen document.
The sender creates a bounded disk snapshot while computing CRC32, then streams
64-byte chunks. It holds a small buffer rather than loading a file into RAM.
Its UI exposes retry and cancel; retries are explicit, not automatic.
The full UIKit/CoreBluetooth app has not yet been built/signed on this Windows
host. Foundation source execution is a narrower proof.

`android/src/local/azera/bridge/FileSender.java` uses the same state machine,
disk snapshot, limits and acknowledgement rules. `MainActivity` provides the
native document picker and connection/transfer controls. `BleLink` serializes
GATT operations and uses the existing ESP32 UUIDs and protected read. Modern
Android Bluetooth permissions are requested on Scan. `BridgeWire` implements
the original framing and CRC. Run `python phone-bridge/android/build.py` after
the local SDK packages are installed. Lab APKs use a local debug signing key.

Large media files may take substantial time over this polling BLE/control-frame
path; throughput is not measured yet. Wi-Fi and direct storage are still the
targets for bulk media. Do not infer speed from an in-process protocol test.

## Evidence and limits

Run from the workspace root:

```powershell
python phone-bridge/tests/file_transfer_arm_test.py
python phone-bridge/tests/swift_file_interop.py
python phone-bridge/tests/java_file_interop.py
python usb-sky-menu/source-replacement/validate-phone-files.py
python usb-sky-menu/source-replacement/run-phone-files-native.py
```

The first suite runs the production C receiver on host and ARM, including real
bridge framing, corruption, sequence wrap, duplicate retries, cancellation,
limits and failing callbacks. Swift and Java interop execute the actual sender
sources for 64 KiB binary files, empty files, duplicate acknowledgements and
corruption, with the production C receiver. Their transport pipes and storage
callbacks are fixtures.

The integrated ARM suite runs the real app translation unit and covers mailbox
identity/queue bounds/epoch/freshness, storage failures, no-overwrite behavior,
partial cleanup, UI enable/destination/stop and joined shutdown, with simulated
CE boundaries. The original-ROM native test uses the real app, actual CE threads,
mapping/mutex/file APIs and a synthetic bridge peer. It verifies 130 exact binary
bytes after flush/close/rename and then removes its private fixture file.
Neither suite proves a physical BLE radio, ESP32 firmware scheduling, the car's
USB driver timing or power-loss persistence.

Standalone builds verify their three mirrored wire headers byte-for-byte
against `phone-bridge/shared` and `phone-bridge/ce/mailbox.h`. After editing an
authoritative wire header run `source-replacement/sync-phone-wire.py` and rerun
the affected proofs. Generated mirrors keep packaged standalone source complete.
