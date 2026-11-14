# Bluetooth integration boundary in the supplied Azera firmware

Evidence reviewed October 6, 2026. This is a local static examination of the
owner's recovered firmware. No pairing, phone playback or radio reception was
performed in the car.

The factory software has Bluetooth music and remote transport handling. The
current homebrew plugin runs inside **HGAMedia.exe**. Bluetooth connection state
and transport controllers live in **btNeoP.exe**, a separate process without
exported functions. **HGaPcomH.exe** owns the `COM4:` link to the module. Opening
that port in the homebrew application would compete with the existing owner;
this integration does not do so.

## What was proven

* `btNeoP.exe` SHA-256
  `865589bf8d8014dbbde9c07253a125d4d368293c718197a70a4660971d31536b`
  has no PE exports. Imports include HMI UI functions and BTDB phonebook/history
  classes, without a reusable Bluetooth connection/playback C API.
* `HGaPcomH.exe` reads `COM4:` and maintains its `PComH` window. Its static
  references name the separate Bluetooth application and module updater files.
* `btNeoP` streaming controller at preferred VA `0x69770` calls internal state
  reader `0x66734`, selectors 1 and 0, and requires both reported states equal 1
  (`0x69848–0x69858`). Its failure path logs
  `Bluetooth is disconnected..can't doing streaming` at `0x69CB4`.
* After its state gates the controller sends transport key press/release pairs
  through internal command builder `0x88B04`, command ID `0x33`, with key values
  including 4, 5, 6, 7 and 8 (`0x699F0–0x69B98`). The command table identifies
  `0x33` as `*PKEV=`. Internal indexes and module keys must not be equated to
  homebrew play/pause/next labels without decoding their UI call sites.
* External packet function `0x52` reaches `0x77364` via dispatch at `0x7C810–
  0x7C86C`; its fourth byte 0/1 selects internal transport operations 5/4.
  `HGaPcomH:0x126EC` parses the genuine WM_COPYDATA envelope and routes device
  `C9`, function `52`, to Bluetooth (`0x12764–0x12860`, `0x12BA8`). The packet is
  `C9 02 52 00/01`, with COPYDATASTRUCT identifier 0 and size 4. These mirror
  original Phone music UI control 0/1 in `btNeoP:0x2EE24–0x2EEC4`.
* The Media-to-Bluetooth WM_COPYDATA path is genuine. At `HGAMedia:0x22E28`
  Media finds `PComh` and sends the four-byte handshake `EB 02 FE 67`.
  At `0x22CD4` it sends climate/clock synchronization `C9 09 7B ...`.
  Neither is a music-source or pairing-success command.
* `btNeoP:0x78D74` receives a Media window handle and replies through its
  existing asynchronous protocol path (`0x635EC`). This does not make its
  private controller objects accessible to the Media process.
* `LibSystem:lSystemGetBTModlStatus`, VA `0x101340`, returns object+`0xC8`.
  The parser at `0x10214C` normalizes a supplied module byte to 0/1. This is the
  **Bluetooth module** status field. It is not proof of a paired phone, A2DP
  connection, or active music. Default cached values must not claim success.

## Why the existing optional plugin cannot call those native controllers

HGAMedia's optional `\\DiskA3\\Isv\\MatMessage.dll` loader and
`MatM_WndProc` resolver are present at `0x119E0` and `0x11A1C`. No corresponding
loader/string references were found in either Bluetooth executable, HMI.dll or
osapi.dll. Bluetooth uses the HMI message loop, but that shared loop has no such
loader. Widening the homebrew window-parent search cannot move the DLL into a
different process or make that process's global objects valid in Media.

A complete integration still needs a decoded source/play/pause request and
status-notification contract, or a separate owner-process extension. The
current implementation does not patch the Bluetooth executables, inject code,
read their private memory, or send packets with guessed framing.

## Current release behavior and validation

`usb-sky-menu/source-v4/bluetooth.c` resolves the already loaded LibSystem
module getter and CE window messaging functions in the OEM Media plugin. It preserves raw module diagnostic state
separately and explicitly reports connection/song status as unavailable. It
never reports successful pairing because the app opened or the module flag is 1.
The standalone desktop launch never resolves or initializes a Bluetooth stack.
Bluetooth previous/next submit the exact decoded `C9 02 52 00/01` envelope to
the existing `PComh` window using the same WM_COPYDATA path as factory Media.
The Bluetooth application retains its original connection and capability gates.
Missing controller/API reports that no request was sent. Dispatched requests are
labelled requested, because WM_COPYDATA return value is not phone acknowledgment.
The `0x50` packet was also traced: its handler `0x77424` performs call/UI checks
and popup behavior; it must not be labelled Bluetooth music source selection.

`validate-bluetooth.py` passed host mocks for both OEM-plugin and standalone
modes. Module values 0, 1 and 255 leave connection and song text unchanged. These
checks validate honest state presentation and the process boundary; they do not
validate physical pairing, Bluetooth audio, or AVRCP metadata.

`validate-bluetooth-arm.py` passed ten cases executing the original
HGaPcomH WM_COPYDATA dispatcher (`0x126EC`), btNeoP external dispatcher
(`0x7C68C`), cached-state getter (`0x66734`), connection gate (`0x6893C`) and
transport (`0x69770`). Previous/next emit command `0x33`, key 4/8, a press then
release, only when both fixture connection and streaming status are 1. Six
disconnected/partially connected cases emit no module command. Locks, existing
device descriptor and final module submission are mocked. This is genuine ARM
code validation with controlled state, not a physical paired-phone result.

## Remaining physical trace needed for full functionality

Capture the OEM Bluetooth application's own debug output or passively capture
the existing module/dispatcher traffic while: (1) pairing a phone and disconnecting
it, (2) selecting Phone music, (3) play/pause, and (4) playing two tracks with
different known titles/artists and advancing between them. Record which phone
and player were used and whether the factory screen displays either title.
The trace must preserve the existing COM4 owner and Media handle. Those events
identify genuine paired/A2DP state transitions, source/play/pause opcodes and
whether metadata changes are emitted at all.

The optional MatMessage callback observes HGAMedia's GetMessage loop. Synchronous
SendMessage(WM_COPYDATA) requests/responses do not travel through that loop, so
adding packet logging there would not capture this contract. Re-registering the
Media handle with the `EB 02 FE 67` handshake could redirect factory notifications;
this release leaves that registration untouched.

For song-title/artist evidence see `bluetooth-metadata.md`. Streaming and
transport support are established; title/artist delivery to this application is
not yet established. Missing firmware strings do not prove that every phone or
the physical module universally lacks metadata support.

Generated ARM disassemblies and references are `analysis/btNeoP.exe.arm.txt`,
`btNeoP.exe.refs.json`, `HGaPcomH.exe.arm.txt`, `HGaPcomH.exe.refs.json`, and
`HGAMedia.exe.arm.txt`. Original binaries were only read.
