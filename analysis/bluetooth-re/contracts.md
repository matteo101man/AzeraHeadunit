# Recovered Bluetooth/phone contracts

All btNeoP addresses below belong to SHA256 `865589bf8d8014dbbde9c07253a125d4d368293c718197a70a4660971d31536b`. Consult `manifest.json` for dependency hashes. Addresses are original preferred virtual addresses, not pointers usable inside HGAMedia. Decompiled C is approximate; ARM validation covers only the cases recorded in reports.

## Source selection and ownership

`BuildBluetoothSourceStart 0x77EB8` creates `C9 01 01`. Queue `0x90D3C`, PComh `0x126EC -> 0x120F4`, UCom `0x21C0C -> 0x1A214` lead to the MICOM write. Existing request-route ARM evidence establishes that software chain. No direct or pointer call to the builder was established by the new function index; an unwind record is not a caller. The actual factory touch origin remains unknown.

Incoming `E0 02 14 C9` updates the Bluetooth controller source flag and authority 32; the resulting `E0 02 04 C9` acknowledgement is a different message. Authority is an outcome, not an input selector. Physical source selection, phone response and speaker audio remain unverified. Preserve HGaPcomH COM4 ownership and factory handle registrations.

## Streaming controls and state

Factory PhoneMusic scene creator `0x12748`, scene index 12, callback `0x2EE24`: button 0 previous, 1 next, 2 play/pause toggle. `StreamingOperation 0x69770` dispatches module command id `0x33`, a remote key event with press/release. Operations 1/2/3/4/5 select keys 5/6/7/8/4 (play/pause/stop/next/previous). These are private operation identifiers, not C9 functions.

Callback toggle state at streaming controller `+0x2420`: values 255 or 2 choose play key 5; 1 or 0 choose pause key 6. Eleven original ARM cases include these four transitions and rejection when owner `+D14`, `+D17`, or selected-record `+41` is zero. Fixtures supply owner state and intercept OS/secondary effects/module submission; no terminal phone acknowledgement is demonstrated.

External navigation `0x77364`: `C9 02 52 00` previous -> operation 5; `C9 02 52 01` next -> operation 4. All other payload bytes produce no streaming operation, verified exhaustively against original ARM. The ordinary C9 dispatcher `0x7C68C` was enumerated separately with leaf handlers intercepted. No ordinary branch directly invokes the streaming operation. This does not prove absence of every possible indirect route; the extended/factory scene paths were also reviewed, without establishing a usable independent play/pause request.

Module response id `0x32` (`PKEV`) callback `0x67B08` updates owner playback state on remote key events. Id `0x33` (`PMST`) callback `0x67C44` stores normalized phone-operation result fields `+D29/+D2A`; it is not evidence of title/artist metadata.

`GetConnectionState 0x66734` has multiple selectors: owner bytes `D14`, `D17`, `D1C`, `D1D`, plus conditional fields `D1A/D1B`. `D17` is updated by `PIND` response callback `0x6CD38 -> 0x6BB90` using a response integer equal to 1. Do not equate this byte alone with a negotiated audio/remote-control profile. The exact semantic relation to public LibTMU `BTStatus` needs additional typing/trace evidence; existing historical “music state” labels are not new proof.

## Selected record: capability and live state are different

Private records have stride `0x5C`, start at main controller `+0x9C0`. Record bytes `+0x38..+0x3D` are distinct from `+0x3E..+0x43`.

Helpers `0x6AF20` and `0x6AFB0` use `+0x3B/+0x3D` respectively when checking service availability and `+0x41/+0x43` when checking connected state. Service notification callback `0x72A64` sets `+0x41` for numerical service 3 and `+0x43` for service 5: status 0 writes 1; status 3 writes 0. These four writes were executed against original ARM. Human profile names are not assigned solely from numerical IDs.

Therefore zero at `+41/+43` in an offline `bt_backup.dat` does not prove missing AVRCP capability or a currently disconnected live phone. It is persisted data and the current process can update its own copy. Notification writes do not themselves call the backup saver. Historical skip documents should be read with this correction. `0x6C6DC` query response and `0x67368` getters further separate six supported bytes from six state bytes.

## Module argument and response ABI

Builder `0x88B04` has four fixed arguments (owner, mode, command id, logical argument count) followed by variadic values. Restoring this signature recovers arguments dropped by default decompiler typing. Logical counts are not machine word counts: a three-byte device identity can be passed through a tuple occupying two machine words. Do not marshal raw decompiler prototypes as a public ABI.

Command table `0xA2F98`, stride `0x48`: 146 forms. Response table `0xA1858`, stride `0x40`: 92 forms. Command IDs `0x16/0x17` are PLPD forms/query, `0x18` PPDE deletion, `0x19` PSBD. PBSC requests control a numerical service for an identified device and connection boolean. They are serial-module contracts inside the existing owner, not arbitrary external `C9 <id>` requests.

Response flow: accumulate `0x88B2C`; parse `0x88588`; lookup `0x8B960`; tokenize `0x8B3FC`; convert typed fields `0x8B714`; callback lookup `0x88DA0`; typed dispatch `0x5F7E0`. Constructor `0x89280` registers response handlers through `0x88CB8`; the complete recovered registration list is exported. This parser has several variant formats under one prefix, so prefix matching alone is insufficient.

## Phone management

UI selected-phone callback `0x43880`, modal operation `0x82514`, pairing `0x69408`, and selected-phone operation `0x6D59C` coordinate owner state, scene/modal lifetime, service operations and saved records. Existing `bluetooth-phone-management-contracts.md` and `bluetooth-saved-phones-external-controls.md` remain the detailed baseline. Correct any older PLPD/PPDE/PSBD ID transcription using the exported raw table above.

The external extended dispatcher `0x7CAE4` includes pairing/UI flows, and ordinary dispatcher includes settings/display operations. No general external select-by-saved-slot connect/delete API with a verified completion contract was established. Opening the OEM management UI and controlling an arbitrary saved device are different operations. Do not mutate the backup file to simulate either.

## Calls

Private call operation `0x6DC3C`: operation 2 -> module `0x2C` answer; 3 -> `0x2D` hangup; 4/5 -> `0x21` transfer; 6 -> `0x2E` switch; 11 -> toggle mic mute, 12/13 -> explicit mic values. These branches depend on OEM call state and have UI/source effects; the complete state preconditions and completion semantics are not yet verified for Homebrew.

Named LibTMU incoming-call exports are broader flows. `lTMU_BTIncomingcall_Accept 0x101344 -> 0x10604C` changes TMU state and sends C9/13, whose btNeo handler `0x7BDDC` controls phone/UI behavior. The export name alone does not establish a direct answer operation. Reject `0x101350 -> 0x1029A8` changes cached call/music state before sending C9/15.

C9/14 `0x7A218` can invoke private operation 7, selecting audio transfer behavior, or display UI. C9/15 `0x7A47C` and C9/16 `0x7726C` can submit CHUP under particular call-state conditions. Public call state typing, safe request preconditions and terminal acknowledgement remain unresolved. No automatic or live call was executed; these routes are not ready to expose as buttons.

## Contacts, history and metadata

Four copied SQLite databases were inspected with `mode=ro` and `query_only`: 360 contacts, 276 outgoing/history rows, 35 missed and 58 received rows. Counts are historical backup contents. Schemas and hashes are in `database-schema.json`; all four integrity checks returned `ok`. Contact columns include entry id, display name and several phone numbers; history includes time, name, number/type and call type. Live synchronization, ownership/locking and fresh snapshots remain unproved. The original SQLite DLL does not export `sqlite3_open_v2`; do not assume desktop readonly-open flags can be used on CE.

The 92 module response forms and callbacks did not establish a title/artist/album playback metadata query for Homebrew. This is an unresolved interface, not proof that every module firmware lacks support. LibTMU `lTMUSendSongTag 0x1012BC -> 0x103610` serializes a supplied song-tag structure to device `0x42` function `0xA4`; it is outbound telematics data. `lTMUGetSongTagAckText 0x10135C` returns cached acknowledgement text. Neither is a demonstrated Bluetooth song metadata getter.
