# Saved phones and external Bluetooth controls

Original inspected image: `My Device/DiskA/application/BT/btNeoP.exe` (locate actual path with the proof's `rglob`), SHA-256 `865589bf8d8014dbbde9c07253a125d4d368293c718197a70a4660971d31536b`.

## Read-only saved-phone contract

Factory path literal at `0x9EC54` is `./DiskA3/Bluetooth/bt_backup.dat`. In CE a homebrew reader should use absolute `\\DiskA3\\Bluetooth\\bt_backup.dat`. This is persistence, not a live connection report. Never write it to initiate connection or claim a saved device is currently connected.

| Field | File offset / bound | Evidence |
|---|---|---|
| Whole file | Exactly 760 (`0x2F8`) bytes | Loader `0x6EED0`, exact size gate `0x6EF20` |
| Saved-phone count | Byte `0x2F4`, accept 0 through 5 | Controller offset `0xCB4`, persistence starts `0x9C0`; loader count guard `0x6F00C` |
| Profile slot | `slot * 92`, slots strictly below count | Getter `0x65480` copies `0x5C` bytes |
| Friendly name | Profile `+0x17`, exactly 33 (`0x21`) byte field | `0x6BF24..0x6BF40` clears/copies 33 bytes; `0x6D750..0x6D7A0` repeats discovery-to-profile copy |
| Name encoding | UTF-8 | `0x6A31C..0x6A32C` calls `0x8489C`; helper calls MultiByteToWideChar with code page 65001 |

Require a terminator within the 33-byte name field, leaving at most 32 encoded bytes before NUL. Reject malformed UTF-8, or show a slot fallback. Strip nonprintable characters and use `Saved phone N` for an empty/whitespace/control-only name. Avoid blindly using `strlen`: several factory copies omit an explicit terminator and depend on prior zeroing. Bound UTF-16 output separately: multibyte characters and surrogate pairs prevent treating byte length as character count.

Original getter has a bounds bug: it rejects `slot > count`, accepting `slot == count`. Homebrew must use `slot < count`. Zero count means no rows even if stale slot bytes exist. Counts above 5, wrong lengths, short reads and missing files mean unavailable list, not no Bluetooth hardware. Read file without exclusive locking and close promptly; do not cache saved-name data as a live device-state field.

`execute_saved_phones.py` executes the original loader, size query, original fread wrapper and getter against actual project backup bytes. Native file APIs and memcpy are boundary fixtures. Original count/name getter output is verified without modifying owner connection/source state. Result `original-saved-phones.json` redacts names. Cases cover actual one-slot backup, empty list, UTF-8 name, wrong lengths, invalid count, unterminated name and invalid UTF-8. This proves persistence layout, not live connection or pairing.

## External play/pause findings

`execute_external_dispatch.py` executes all 256 function byte values through original external dispatcher `0x7C68C` with module-ready gate enabled. Leaf handler calls are intercepted and listed in `original-external-dispatch.json`. It separately executes all 256 payload values through actual navigation parser `0x77364`.

| C9 function | Handler | Meaning established by static tracing |
|---|---|---|
| 12 / 1A | inline module PTEST path | Test-address commands; not playback |
| 13 | `0x7BDDC` | Voice/call UI |
| 14 | `0x7A218` | Factory UI/call gates |
| 15 | `0x7A47C` | Factory UI/call state |
| 16 | `0x7726C` | Module command 2D/UI |
| 31 | `0x77E44` | Builds D0/01/24 voice request |
| 50 | `0x77424` | Popup state; posts B0002/view51 or closes popup; no play/pause |
| 52 | `0x77364` | Byte3=0 → playback operation5 previous; byte3=1 → operation4 next; every other byte performs neither |
| 70 | `0x7C0D8` | Voice/menu activation |
| 71 | `0x6BA58` | Internal controller state path |
| 7B | inline + `0x6111C` | Copies eight bytes; module command67 |
| 90 / 91 | `0x65918` / `0x658FC` | Controller status |
| 92 | inline | Keyboard-style state |
| 95 | `0x636B8` | Auto command-line confirmation |
| B0 | `0x7C568` | Types1/2/3 paired-phone management factory UI |

Dispatcher callback addresses are installed by original constructor `0x7CEE4`: ordinary callback at transport+`0x28` receives `0x7C68C`; wrapped callback at transport+`0x34` receives `0x7CAE4`. Wrapped dispatch reads inner function at byte3, recognizes 1D/1E/1F call number/name controls, 37/38 call actions and B0 paired-phone management. No direct music play/pause case established there.

Private native playback dispatcher `0x69770` does contain operation1 Play and operation2 Pause. Factory PhoneMusic button `0x2EE24` selects those using internal playback state, then calls it at `0x2EEC4`. It emits module command33/PKEV with key5 Play or key6 Pause and key press/release. Source activation has factory auto-play call at `0x72B70`. The sole established direct external path into this dispatcher is `0x77394`, supporting previous/next only. Other direct callers are module/state callbacks (`0x6130C`, `0x6B07C`, `0x6E3D0`, `0x79C44`, `0x8EF40`, `0x8EFEC`, `0x8F068`). No exported function or cross-process private-address call is safe to infer from these.

LibTMU exposes cached music/module/call status and incoming-call number; no public paired-list/name/metadata or music Play/Pause export was established. btNeo has no exports. BTDB exports phonebook/recent-call storage classes, not pairing-list or music metadata APIs. No supported shared-memory paired-list contract was found. Sending B0 invokes factory UI with ASR-specific guards; it is not a proved connect-by-saved-slot protocol. No safe song title/artist API is established by this work.

Practical scope: a read-only saved-phone list and observed live status can be added safely. Existing verified mode-start request can activate Bluetooth and leave native auto-play behavior intact. Previous/next are proved external controls. Full per-device connection and explicit remote Play/Pause require further owner-process IPC discovery; do not open COM4 a second time, write private caches, or treat a displayed/saved phone name as proof of connection.
