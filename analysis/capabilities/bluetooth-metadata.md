# Bluetooth music and current-song metadata evidence

Reviewed October 6, 2026. Read-only inspection of the supplied original BT applications and existing disassemblies; no CERF run, physical phone connection, Bluetooth service request, module update or original-file modification occurred.

## Result

The original firmware explicitly supports phone music/streaming audio and AVRCP transport control. A usable current-song title/artist/album interface has **not yet been established** in the supplied application layer. This does not establish that the Bluetooth module or a paired phone cannot provide metadata. It distinguishes an evidenced music/control path from an undecoded metadata path; claims that AVRCP is universally unsupported, or that song text already works, would both overstate the evidence.

| Feature | Evidence | What remains to prove |
|---|---|---|
| Phone music / streaming source | `btNeoP` UI strings and actual handling code; `HGaPcomH` serial controller | Connected-phone playback/audio in this car |
| AVRCP service / transport | Service test UI, error handler, streaming key-command path | Phone support, acknowledgments and functional next/previous/play/pause |
| Connected phone identity / pairing | Device/manufacturer and pairing strings; original phonebook controller | Read returned connected status rather than treating a request as success |
| Now-playing title/artist/album | No named BT getter/import/event or explicit metadata text found in reviewed layer | Decode module receive event and request/response fields, then verify actual phone payloads |

## Sources and provenance

`analysis/pe-inventory.json` records:

* `DiskA/application/BT/btNeoP.exe`: SHA256 `865589bf8d8014dbbde9c07253a125d4d368293c718197a70a4660971d31536b`, 221 imports, no exports.
* `DiskA/application/BT/HGaPcomH.exe`: SHA256 `8ce3f5f891eb45665ac440cd0dd0b2a6956e4b2e363327498e2f669add14bc59`, 98 imports, no exports.

These are native ARM executables at preferred base `0x10000`. Addresses below are preferred original VAs, not relocated runtime addresses. Use `.strings.json` for file offsets and `btNeoP.exe.arm.txt` / `.refs.json` for instruction references. Import inspection covers CE/HMI/BTDB and serial/controller code; there is no standalone exported BT metadata getter suite comparable to `LibRadio`/`LibXM`. Phonebook `BTDB` getters return contacts/recent calls, not music tags.

The configured Bluetooth launcher is `HGaPcomH.exe` in original `systemCfg.xml`; its strings name `COM4:`. The physical registry corroborates COM4 via `quart.dll`. `btNeoP` contains module literal `CK5050P` at file offset `0x8DE28` and Parrot bootloader/update filename references. This identifies a concrete investigation lead; no module version/profile/metadata support is inferred from product-family knowledge.

## Positive music/control anchors

Original `btNeoP` strings include:

| File offset | Text / code anchor |
|---|---|
| `0x896F0` | Disable streaming audio; reference `0x2056C` |
| `0x89720` | Enable streaming audio; reference `0x203F0` |
| `0x89750` | Streaming audio; references `0x20804`, `0x4F228` |
| `0x8A7D8` | Phone music |
| `0x8B8D4` | Failed to play phone music |
| `0x8D920` | Start AVRCP Service; reference `0x62754` |
| `0x8DABC` | Audio Inactive |
| `0x8E1A0` | Disconnected streaming warning; reference `0x69CB4` |
| `0x8E390` | AVRCP error warning; reference `0x6D4E0` |

`0x62754` is in construction of the OEM native test/service UI, not proof an AVRCP service was actually started in a run. Error handling `0x6D4B0–0x6D4E4` selects the AVRCP warning when its event/subcode is `0x15`. Streaming logic near `0x69BD8–0x69C14` submits key commands through command queue `0x88B04`, selecting command `0x33` (`*PKEV=`). This is positive transport-control implementation evidence; exact key values and press/release sequencing must remain grounded in the corresponding OEM handlers.

`0x4F1F4–0x4F234` populates a streaming-audio label through the original localization/text path; fallback text is the generic Streaming audio string. A dynamic localized label is not automatically now-playing metadata.

## Concrete module command table

The original command table starts at preferred VA `0xA2F80`. Records are 72 (`0x48`) bytes. Command id is the dword at record+`0x18`; ASCII literal starts at +`0x1C`. Lookup `0x914AC–0x914E4` starts at the id field `0xA2F98` and advances `0x48`, selecting id and argument-form bits. This supplies traceable request identifiers without guessing meanings from abbreviations.

| Literal | Numeric command id | Record VA |
|---|---|---|
| `*PATR=` | `0x21` | `0xA3A30` |
| `*PKEV=` | `0x33` | `0xA3F88` |
| `*PATR?` | `0x6D` | `0xA4CC0` |
| `*PATC=` | `0x70` | `0xA4D98` |
| `*PMEN=` | `0x7C` | `0xA54E8` |
| `*PSMP=` | `0x7D` | `0xA5530` |
| `*PMCS=` | `0x7E` | `0xA5578` |
| `*PMMU=` / `*PMMU?` | `0x81` / `0x82` | `0xA5650` / `0xA5698` |

These latter unexplained literals are investigation anchors, not metadata commands by assertion. Examples of command callers: `0x6E09C` selects `0x6D`; `0x73FE0`, `0x76810`, `0x7A5A8` select `0x70`; `0x63C6C`, `0x65688`, `0x656CC`, `0x6B840` select `0x7C`.

The parser also has unsolicited/result prefixes such as `*PATR`, `*PKEV`, `*PMST`, `*PMMU`, `*PBSV` and `*PPUS`, but their semantics must be decoded. Receive processing `0x88B2C` buffers incoming text; `0x889EC–0x88AEC` finds line delimiters and passes lines into parser `0x88588`. Thus a module-text receive path exists for further metadata investigation; knowing transport framing alone does not identify song attributes.

## Metadata search limits

Existing ASCII and UTF-16 string inventories were searched for title, artist, album, song, track, metadata, AVRCP and A2DP. Neither BT executable provided explicit song title/artist/album strings/getters in that survey. Both PE export tables are empty; imported `BTDB` access is phonebook/recent-call data. The `btGUI_lit.gcf` UTF-16 scan identifies `IDC_SHOT_BTAUDIOSETUP`, with no plain title/artist/album label in that scan. Resources can be compressed/encoded, so this is corroboration, not a completeness proof.

`HGAMedia` imports metadata getters for HD Radio, XM, CD, iPod and USB. Those must not be reused as though they describe the connected Bluetooth phone's song. The command table contains no explicit AVRCP element-attribute/title/artist/album literal in the reviewed commands. Metadata may use proprietary names or still-untraced numeric events; no protocol-wide impossibility follows from missing readable strings.

## Implementation implication

Use the already established OEM Bluetooth music/controller path for connect/source/transport actions. Display connection/playback state using actual returned state. A current-song panel must be fed by a decoded live metadata response; a phone name, generic Streaming audio text, a host-browser audio track, or Radio/USB cached title is not a substitute.

The next narrow experiment is a trace of the original controller/module receive path while a paired phone plays two known tracks and changes track, then match response fields to title/artist/album and status updates. Request capability/version status through understood OEM routines first. Decode any newly identified event with bounds/encoding checks before adding it to the Homebrew IPC bridge. Require actual phone response evidence before marking current-song display verified; CERF currently does not emulate a real paired phone or genuine BT music metadata.

This note is independent of the concurrent Bluetooth controller implementation. Its final validation report determines which controls and state/metadata paths were actually implemented and tested.
