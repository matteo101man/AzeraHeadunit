# OEM cached state used by Homebrew v7

Homebrew polls already-loaded OEM libraries. It neither opens a second hardware controller nor updates displayed source/frequency from a request. The normal Hyundai MICOM handlers own these caches; physical events therefore become visible on the next poll when the OEM process receives them. Physical vehicle testing remains outstanding.

Verified authority mapping: radio1, XM6, CDP0xA, USB/media0x13..0x16. LibUSB routine0x10FF58 assigns default0x13 to object+0x30 and submits it to the Sound setter at0x10FF8C. Alternate media selections assign0x14/0x15/0x16 at branches0x110090/0x1100B4/0x1100F4 and submit through0x110110; no unsupported subtype labels are inferred. XM constructor0x101438 writes6 to object+0x14; mode routine0x1033CC..0x103418 submits that field to lSoundSetSoundAuthority. CDP explicitly submits0xA at0x101FA0. AUX0x12 is also proven but has no matching source button, so it is not incorrectly labeled USB. Unverified authority values stay unavailable instead of retaining the last local highlight.

| API | Actual ARM implementation | Meaning |
|---|---|---|
| lRadioGetBand | Export 0x101098 → 0x102300; byte at radio object+0x18 | Native reported radio band |
| lRadioGetRadioStatusData | Export 0x1010A4 → 0x102308 | Pointer: object+0x28 array base + (object+0x1C index ×128) |
| lSoundGetSoundAuthority | Export 0x101014 → 0x1014D4 | 32-bit sound authority at sound object+8 |
| lSoundGetVolumeValue | Export 0x1010DC | 32-bit volume cache at sound object+0x3C |
| lSoundGetMuteValue | Export 0x1010CC | Signed state at sound object+0x2C; not boolean |
| lSoundGetBasicStatusReceived | Export 0x10102C | Received flag at sound object+0x50 |

All these APIs take no arguments. Preferred DLL image base is 0x100000. Radio embedded object is 0x10708C; Sound embedded object is 0x104060. Original-machine-code getter tests verify the scalar and pointer contracts.

Radio status record offset0 is a 32-bit decoded frequency; offset4 is its band. The status decoder 0x1035B4 receives function0x59 and writes the record. At 0x10382C..0x103858 FM band0x80..0x83 computes `(1750 + four times channel + half-step) times5`, whose base8750 denotes87.50MHz. AM decoding computes `(53 + channel) times10`, whose base530 denotes530kHz. Homebrew uses AM0x71 and FM0x81/0x82, requires recordband to agree with currentband, and rejects zero/out-of-range frequency. It formats FM hundredths of MHz and AM kHz without floating point.

Record offset5 is the cached operation state. LibRadio0x1035FC..0x103608 extracts the high nibble of basic-status payloadbyte2 to object+0x19;0x10387C..0x103880 copies it to record+5. HGAMedia0x5C654 reads record+5 and maps states4 and5 to language-string index3. Original English language file `My Device/DiskA/application/AV/0x0409.txt` defines `003.Seek`. State6 selects string12 (Preset Scan), state7 string1 (Scan), and state8 string4 (Auto Store). Independent ARM execution of the original UI selection instructions confirms those label indices.

Homebrew therefore exposes `controller_seek_active` for states4/5, gated by radio authority and matching record/current band. It clears on other sources and operation states, even if the old radio cache still contains seeking. No evidence established which state means up versus down; `controller_seek_direction` deliberately remains-1. The UI can indicate seeking before a changed frequency arrives, while a later frequency change can provide a direction hint. That hint is not a proven physical-button event identity or a guarantee at band wraparound.

Sound constructor initializes volume and received flag to zero. Thus zero volume is not evidence of received hardware state. Basic decoder 0x101D88 marks the received flag, writes volume, and decodes mute. Volume-event handler0x1015A4 masks the eventbyte with0x3F;0..63 is the encoding range, not an assertion about Hyundai's displayed maximum.

Mute decoder0x101510 maps code1 to-1 (audio on), codes0/2 to-2 (off or mute), code0x99 to-3, and initializes explicit state to-1. Codes0 and2 share-2, so the cache cannot distinguish audio off from mute. Opening sends audio-on once when a confirmed radio, satellite, or media authority and transport are available, preserving reported-2/-3 or any unexpected state. Polling sends no commands and never resets volume/mute. App buttons continue to submit native requests and wait for cached status rather than changing it locally.

Validation: `validate-controller-sync.py` compiles the actual controller source to ARMv4T and executes it with changing cache getter fixtures. It also executes recovered OEM getter instructions independently. Results are recorded in `v7-controller-sync-validation.json`; these are firmware/ARM tests, not physical radio reception proof.
