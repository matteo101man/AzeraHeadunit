# ESP32-S3 Wi-Fi continuation

The optional `azera_bridge_wifi_s3` firmware now implements a USB-controlled
2.4 GHz station service alongside the existing authenticated BLE bridge. It is
a separate build; the previous `dist/esp32s3-firmware.bin` is preserved. Nothing
has been flashed or connected to a real wireless network by this work.

The radio stays uninitialized at boot. An explicit scan or join starts it. Scan
results are bounded to eight networks. Joining requires a WPA passphrase and
WPA2-or-better authentication, uses RAM-only configuration, and expires after
20 seconds. There is no automatic reconnect loop. OFF waits for the driver's
stop event, clears the RAM driver configuration and discards scan results. A
stop-event timeout prevents a later restart until reboot. BLE bonding NVS is
preserved. The Wi-Fi build enables Espressif's software coexistence support;
physical BLE/Wi-Fi sharing and runtime heap headroom still need measurement.

Build from `phone-bridge/firmware`:

```powershell
& ..\.venv\Scripts\python.exe -m platformio run -e azera_bridge_wifi_s3
```

The bench client is `tools/wifi_control.py`. It checks the single exact lab USB
device and original bridge fingerprint before probing the optional service.
`status` is read-only; `scan`, `join --ssid <name>` and `off` are explicit
commands. JOIN reads the passphrase privately, never through command-line
arguments or logs. The service is local USB control only. It opens no HTTP
listener, access point, NAT service or arbitrary network proxy.

## Wire protocol

All requests are vendor/device control transfers with `wIndex=0`. Existing
0x40..0x43 BLE bridge requests remain unchanged. The old firmware stalls these
new optional requests. Integer fields below are little-endian; packets have
CRC32 using the original bridge polynomial.

| Request | Direction | Length | Meaning |
| --- | --- | --- | --- |
| 0x44 | IN | 32 | Status; wValue=0 |
| 0x45 | OUT | 112 | Command; wValue=0; returns before operation completes |
| 0x46 | IN | 48 | Scan record; wValue=index 0..7, only below current count |

Command: `AZWC`, version 1, opcode (1 scan, 2 join, 3 off), SSID byte length,
passphrase byte length, nonzero uint32 command ID, 32 SSID bytes, 64 password
bytes, CRC32 over bytes 0..107. Unused bytes must be zero. JOIN accepts 1..32
non-NUL SSID bytes and 8..63 printable ASCII password bytes. Other operations
carry no credentials. Exact retries of the last accepted ID are idempotent;
different bytes with the same ID are rejected. Busy requests are rejected.
Changing networks or retrying a failed JOIN requires OFF then JOIN, which drains
the old connection events. A fresh ID retries other failed operations. The last request is retained in RAM for retry checks
and replaced by the next accepted request, including OFF. No secrets enter NVS.

Status: `AZWS`, version 1, state (0 off, 1 idle, 2 scanning, 3 connecting, 4
online, 5 failed), network count, worker-busy flag, uint16 disconnect reason,
two reserved zero bytes, uint32 ESP error, four IPv4 octets, last command ID,
uint32 generation, CRC32 over bytes 0..27. IP is published only on got-IP.
Status and scan records can change between requests; a client can compare
generation before/after a batch and retry if it needs a consistent snapshot.

Scan record: `AZWA`, version 1, ESP authentication mode, channel, signed RSSI,
SSID length, three reserved zero bytes, 32 SSID bytes, CRC32 over bytes 0..43.

## Evidence and remaining work

`tests/build-wifi/validation.json` records 248 cross-language command vectors
against the actual C validator and response codec checks.
`tests/build-wifi-service/validation.json` executes the production worker with
explicit RTOS, clock, event and radio fixtures. It covers normal scan/join/off,
busy/duplicate rejection, configuration policy, late-IP rejection, join timeout,
failed scan and stop-event timeout. These are host execution tests, not RF or
Xtensa emulation. The separate Xtensa firmware build proves compilation/linking.

The CE USB driver now probes this optional service after checking the original
bridge identity. An old firmware's absent service does not disable BLE. A new
572-byte `AzeraBridgeLab.Wifi.v1` mapping shares the original bridge mutex;
the BLE mailbox ABI is unchanged. One driver worker serializes all USB requests.
It publishes validated status and a complete, generation-bracketed AP list,
forwards one immutable command, and erases its command buffer afterward. Its
existing asynchronous abort/DMA-retention rules still apply. Wi-Fi works without
a paired BLE phone. Detach clears queued credentials and invalidates the mapping.

The native headunit now has Settings → Wi-Fi, four network rows per page, explicit
Scan/Off controls and a centered masked password keyboard. All 95 printable ASCII
characters are reachable. Passwords are cleared on cancel, navigation, successful
queueing and close. A replacement bridge invalidates the selected network. The
app's worker owns cross-process mapping access; the touchscreen thread receives
a copied snapshot and never waits for the driver mutex or USB. Closing the app
signals and joins that worker.

`tests/build-wifi-driver/validation.json` executes the actual ARM CE DLL against
USB/CE fixtures, including old-firmware fallback, no-phone operation, malformed
packets, command erasure, changed scan generations, cancellation and permanently
outstanding DMA. `source-replacement/build/wifi-tests/ui-validation.json` executes
the production ARM UI/worker with mailbox/OS fixtures. The original-ROM proof is
`GMarket-replacement-v1-candidate/wifi-native-validation.json`: real CE touch
navigation, typing, named mappings, worker threads, exact Scan/Join/Off requests
and joined process exit, with a synthetic driver mailbox peer. These scopes do
not establish physical RF reception or an original-ROM USB driver attachment.

The ARM driver tests also cover a failed close after a Wi-Fi command completed.
The driver retains the USB context/buffer, clears queued mailbox credentials,
reports fault 0x1007 and rejects a new attachment until reboot. It never erases a
buffer while an unclosed transfer might still own it.

This does **not** give Windows CE a TCP/IP adapter or internet access yet. Bounded
network application services or an appropriate CE network adapter remain next.
Physical throughput, RF coexistence, USB lifetime and the board's dynamic heap
remain unverified. Existing phone/CE proofs keep their own producer/source pins;
they do not become Wi-Fi radio proofs.

Primary reference: [Espressif ESP-IDF 5.4 Wi-Fi driver guide](https://docs.espressif.com/projects/esp-idf/en/v5.4/esp32s3/api-guides/wifi.html).
