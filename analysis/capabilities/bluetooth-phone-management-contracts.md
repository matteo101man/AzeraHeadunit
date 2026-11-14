# Bluetooth phone management contracts traced in original firmware

Original btNeoP SHA256: `865589bf8d8014dbbde9c07253a125d4d368293c718197a70a4660971d31536b`. This report describes static executable evidence; no module commands were issued and no paired devices were changed.

## Read-only saved paired phones are available without crossing process memory

Factory `0x65500` saves exactly `0x2F8` (760) raw bytes starting at main-controller offset `0x9C0` to `./DiskA3/Bluetooth/bt_backup.dat`. The write path is `0x65570–0x655A0`. Startup `0x6EED0` opens the same file, accepts exactly 760 bytes (`0x6EF20`), and reads into that same structure at `0x6EF38`. This is an accessible persisted file, not a pointer to the running Bluetooth process.

The saved format contains up to five device records, each `0x5C` bytes. Factory getter `0x65480`, normal descriptor mode, copies that stride from `main + 0x9C0 + index * 0x5C`. Saved count is at `0x2F4` (`main + 0xCB4`), saved selected index at `0x2F2` (`main + 0xCB2`). Neither field establishes a currently connected phone. Accept only exact size, count at most five, and selected index within count or FF; bound every record/name before display. Never write this file from the Homebrew UI.

The device identifier occupies the first three bytes. Bluetooth address ASCII starts at record offset 3; original comparison `0x6BEAC–0x6BEBC` compares twelve bytes against `main + index * 0x5C + 0x9C3`. Friendly name starts at record offset `0x17`, proven by the paired-phone UI copying a record at `0x43D14` then passing `SP + 0x23` (record at `SP + 0x0C`) to the factory encoding converter.

**Name field capacity is 33 bytes (`0x21`), not all remaining bytes of the record.** `0x6BF0C–0x6BF40` compares, zeroes, and overwrites exactly `0x21` bytes at `main + index * 0x5C + 0x9D7`. Require a terminator within this range when consuming an untrusted file; do not read capability/state fields as part of a name. Initial add path `0x6A2DC` uses the same name start with a source-length copy.

Encoding is UTF-8. Converter `0x8489C` constructs code page `0xFDE9` (65001) at `0x848E4`, passes name to the CoreDLL MultiByteToWideChar thunk `0x5C2AC`, with flags zero and source size -1, then bounds the UTF-16 output for the UI.

The recovered original file already provides a real fixture: `My Device/DiskA3/Bluetooth/bt_backup.dat`, 760 bytes, SHA256 `95195cf25ce64fb2041535073deb6e2f64d74fe1909a18b8e7f244d964825c8c`. It contains one saved phone and a valid UTF-8 name including a curly apostrophe. This demonstrates decoding saved pairing data; it does not demonstrate live connection.

## Internal module command identifiers are not external C9 opcodes

Original module builder `0x88B04` reaches queue submitter `0x88924`, which resolves command-table records through `0x914AC`. That resolver scans inline `0x48`-byte records beginning `0xA2F98`, matching command id and parameter count. The internal paired-device commands are:

| Internal command id | Original table form | Table record / string | Meaning supported by call/table evidence |
| --- | --- | --- | --- |
| 0x13 | `*PPAU?` | A3538 / A353C | Pairing authorization query |
| 0x14 | `*PPAU=` | A3580 / A3584, A35C8 / A35CC | Pairing authorization/settings with different argument counts |
| 0x15 | `*PPRQ=` | A3610 / A3614, A3658 / A365C | Pairing request with different argument counts |
| 0x16 | `*PLPD`, `*PLPD=` | A36A0 / A36A4, A36E8 / A36EC | Paired-device forms; exact operation/parameters require caller evidence |
| 0x17 | `*PLPD=?` | A3730 / A3734 | Separate query-form command id |
| 0x18 | `*PPDE=` | A3778 / A377C | Delete paired device; destructive, do not enable without exact semantics |
| 0x19 | `*PSBD=` | A37C0 / A37C4 | Device selection/state form; full parameter semantics still unresolved |

October 7 phone-link audit correction: decoding the original 0x48-byte table records confirmed that `*PLPD=?` has its own id 0x17. The earlier table incorrectly grouped it under 0x16 and shifted the following two ids. `phone-link-audit.py` reproduces the corrected records with original bytes and image hashes. These remain internal module ids, not external C9 operations; no commands were sent.

These ids do **not** form `C9 02 <id> <index>` packets. Sending C9/14 or /15 invokes unrelated external handlers. A Homebrew device-connect button must not be enabled using this numerically tempting but incorrect mapping.

## Actual external C9 receiver contracts

HGaPComH's WM_COPYDATA receiver `0x126EC` classifies C9 function codes before forwarding to the Bluetooth process or MICOM. The btNeo main C9 callback `0x7C68C` explicitly recognizes 12, 13, 14, 15, 16, 1A, 31, 50, 52, 70, 71, 7B, 90, 91, 92, 95 and B0. Its concrete control cases include:

* 52 invokes transport handler `0x77364`, with byte 3 zero/one mapping previous/next. This existing integration has the exact original contract.
* 14/15/16 reach `0x7A218`/`0x7A47C`/`0x7726C` only through connection gate `0x6893C`. They are call/control flows, not the internal PLPD module operation.
* 90 invokes `0x658FC`, which changes the advertised device name to AZERA. 91 invokes `0x65918`, which mutates a module setting. They are not read-only phone enumeration queries.
* B0 accepts byte 4 values 1–3 and enters `0x7C568`. Values 1/2 call `0x786FC`; value 3 calls `0x7C368`, whose log explicitly says ASR request paired phone management status. It posts factory presentation/management UI and does not return a list of device records to the requesting Homebrew window.

C9 FC/FD/FE frames use separate callback `0x7CAE4`; subtype byte 3 is interpreted as 1D/1E/1F/37/38/B0. These handlers control factory call/ASR presentation and transport context. HGaPComH further restricts subtype forwarding; an arbitrary raw module text packet is not established by this path.

The receive path is owner mediated and sound when its exact contract is used. It has not yet yielded a query/reply contract that serializes the live paired list or connects a selected phone independently of factory presentation.

## Factory paired-device UI is stateful

Factory paired-phone selection handler `0x43880` checks the selected row and existing connected index, then invokes modal operation `0x82514` with several different state selectors (48, 49, 46 and others). This is not an external IPC invocation: it passes a scene object pointer and pointer to the selected row stored inside that process. Adding a phone calls `0x69408` with operation 3 and pushes scene 8. The selected-device operation path uses `0x6D59C`; its input operation, descriptor comparisons, reconnect/disconnect sequencing, and private module queue are coupled to existing Bluetooth state.

A full custom connection menu still needs an actual reusable owner-process management contract or a separately verified extension to that process. Saved names can be displayed now, explicitly labeled saved phones. Current connection and source confirmation must continue to come from genuine current notifications. The unresolved connection path must not be represented by fake success or by launching a second owner of COM4.

## Alternate command-line and COPYDATA lanes: bounded follow-up

`C9/95` has a misleading diagnostic label, "Received request auto-commnad line confirm". Its handler at `0x7C94C` calls connection gate `0x6893C` and checks saved paired count at controller `+0xCB4`. It calls `0x636B8` with value 1 when that gate is true and count is below 1; the alternative and busy paths use value 2. `0x636B8` clears a packet, writes bytes `C9 02 A5 <value>` at `0x636D4–0x636F0`, and submits it through `0x76428`. This is a confirmation-response builder, not a parser or executor for arbitrary connection commands.

`C9/92` at `0x7C9AC` acquires the existing lock, converts byte 3 into a Boolean, and writes keyboard-style cache byte `CCC+0x240F`. The following logging names keyboard style. This path does not invoke the paired-device module builder or selected-device connection operation.

HGaPComH window procedure `0x1198C` dispatches WM_COPYDATA directly to `0x126EC` at `0x11A6C–0x11A78`; there is no preceding dispatch by COPYDATA identifier. Receiver `0x126EC` reads `dwData` at `0x1270C`. Its device-70 branch at `0x12940–0x12950` stores nonzero `dwData` into owner `+0x1C`, then forwards to the Bluetooth owner. Forwarder `0x120F4` normally constructs `dwData=0`; only device 70 copies owner `+0x1C` back into that field. Destination selection remains the existing BT/MICOM lane argument and registered HWNDs. This proves the alternate identifier is sender-window registration on the audited device-70 path, not an external selector for the private module queue.

There is also a nonbinary input path inside btNeo: `0x90338` classifies its first input byte with `0x8FEE0` (42/70/C9/D0/D4/E0/EB are binary). Other input is copied into an internal `0x210`-byte record, marked nonbinary at record `+0x204` (`0x90484–0x904C4`), and enqueued on the **incoming** queue. Incoming worker `0x90A0C` calls `0x8FCF8`; the nonbinary branch at `0x8FEA4` invokes `0x88B2C`, which accumulates module response text. This is not the command-table submitter `0x88924`. No direct caller to `0x90338` was found by the branch scan; its availability as an arbitrary external API is unproven. Even if reached through an indirect receive callback, submitting fabricated module replies there would change cached state without proving a phone connection and is unsuitable for Homebrew controls.

Within these specifically audited alternate paths, no stable owner-managed external pair/connect-by-device request was established. Next useful evidence would be an actual factory paired-row operation trace showing the private operation and genuine module replies, or a independently verified extension hosted by the existing Bluetooth owner. The current package should continue to mark pairing/selected-phone connection as unavailable and keep genuine source/transport confirmation separate from saved-phone display.
