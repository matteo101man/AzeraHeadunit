# Bluetooth car-test logging audit

Scope: read-only original binary inspection. No OEM callback, private pointer call, window identity replacement, device-port takeover, cache write or OEM modification was performed.

## Existing OEM log files

Original btNeo logging is a real file-and-debug-output facility. At `0x89A98`, it reads logger byte `+0x54`; zero exits before formatting. Enabled entries include local timestamps, text/payload formatting, write through original file wrapper `0x8ED60` at `0x89C70`, then conversion and `OutputDebugStringW` thunk `0x5C30C` at `0x89CB4`. Logger constructor `0x89924..0x89974` initializes enable byte to zero. File open `0x899F4` uses literal `./DocFolder/application/bt_logo_file.dat`; close is `0x89A1C`. The native debug screen has a `Log Output` button (`0x62D1C`), whose action `0x620CC` calls toggle `0x89A3C`. Separate debug commands `0x40C` and `0x40D` call file open/close at `0x621AC`/`0x621C4`. Toggling output and opening a file are separate operations; neither should be silently invoked by the Homebrew logger.

HGaPcomH has another logger file path: `./DiskA3/Bluetooth/bt_logo_file.dat`, opened by `0x1500C` through fopen thunk `0x176C0`; writer `0x15080` accepts category10, timestamps/formats, writes to an open file at `0x151A0`, then emits debug output through `0x17008`. The file handle is zero until opened. No supported external log-config file or registry switch enabling both OEM log facilities was established in this audit. Do not manufacture one.

Safe collector candidates are therefore existing `\\DiskA3\\Bluetooth\\bt_logo_file.dat` and `\\DocFolder\\application\\bt_logo_file.dat`, if present. Record missing/open-denied/short-read rather than assuming a populated log. Copy bounded existing data with a maximum size and elapsed-time budget; slow USB has caused this project real stalls. Prefer a capped tail or bounded snapshot, promptly close source handles, and retain source size/mtime/copy result. Do not trigger unbounded whole-file copying on the render thread. Debug output is not automatically a file; generic desktop DebugView support on CE was not established.

## Receiver identity and synchronous observation gap

HGAMedia `0x22E28` constructs `EB 02 FE 67`, cbData4, dwData0, and sends synchronous WM_COPYDATA (`0x4A`) to cached PComh HWND or FindWindow `PComh`; wParam is zero. It can additionally send to its alternate cached endpoint when owner+F0==1. This request is a factory handshake, not registration of an arbitrary observer window.

btNeo `0x78D74` receives a pointer to a Media HWND, stores the value in btNeo owner+`0x258`, and invokes `0x635EC(1)`. That response builder creates `D4 01 0B`, stores packet length3 and targeted receiver HWND from+`0x258` in its queue object, and forwards through `0x76428`/`0x90D3C`. The stored receiver is the OEM Media endpoint. This audit does not establish a multicast/subscriber contract or safe Homebrew registration. Reusing the handshake to replace the OEM receiver could steal notifications and break UI behavior; do not do so.

A GetMessage-only observer cannot prove completeness for synchronous SendMessage/WM_COPYDATA traffic: a sent message may be serviced by WndProc during GetMessage and never appear as the returned queued MSG. Add bounded capture in the Homebrew application's own WndProc before the existing normal message handling, as well as queued-message observation if needed. Do not subclass the OEM process. For WM_COPYDATA, validate the structure/size, immediately copy only bounded bytes while the call is active, preserve its result/normal handler, and defer USB I/O. Never retain lParam/lpData pointers after SendMessage returns. Record capture origin (`wndproc-sent` versus `queued`) to avoid double-counting.

Receiving on the Homebrew's own window does not provide a tap on traffic addressed to OEMMedia. Log this coverage limit explicitly. Zero captured packets is not evidence that no Bluetooth action or metadata exchange occurred.

## Before/after persistence snapshots

The exact profile contract is independently proven in `bluetooth-saved-phones-external-controls.md` and the ARM tests. Save a small bounded snapshot of `\\DiskA3\\Bluetooth\\bt_backup.dat` (exactly760 bytes) at test start, after connection attempt, and after native pairing/rename action if performed. Preserve the raw file locally on USB because presently unknown bytes may become useful later; give it a timestamp and SHA256 rather than dumping it into text logs.

Known useful comparisons beyond names:

- Count byte file+`0x2F4`: saved profile count0..5.
- Profile slot stride92, saved identifier string at slot+3 copied/compared for12 bytes by `0x6A210..0x6A264`. Treat as a saved device identifier, not current connection. Log a hash or a redacted suffix rather than full identifying address by default.
- Name field slot+23 length33, strict NUL/UTF8 validation.
- Raw record hashes and exact changed-byte offsets: useful for discovering capability updates without assigning speculative meanings.
- File+`0x2F2` maps to original controller current-slot field+CB2 and file+`0x2F5` to controller+CB5; these are persisted private state, not a live phone/session source. Preserve raw values with an `uninterpreted persistence` label. Never use them to declare currently connected.

No independently proved track metadata field exists in this backup. Capability-looking offsets in native profile playback paths should remain raw, not become named flags until their update writers and semantics are verified.

## What a useful test record must distinguish

Record user action timestamp, source-request packet and send result; repeated observed exported readiness/module/music/call/source/volume states with each getter validity marker; pending/confirmed/timeout state transitions; bounded packets actually delivered to the app with receiver/sender identities; saved-profile snapshots; existing OEM log-copy results; startup/exit/crash/error timing. Native factory Bluetooth connection/play/pause/previous/next actions should have user markers so a timestamp correlates them with state changes.

These logs can establish whether the request was sent, whether factory state acknowledged the route and which receive path failed. They cannot establish exact missing Play/Pause/connect APIs or decode module-only song metadata if that exchange is never delivered to our window and native OEM logging stays disabled. Before the car test, the build can be made diagnostically useful; it cannot honestly guarantee that one run supplies every missing protocol detail.
