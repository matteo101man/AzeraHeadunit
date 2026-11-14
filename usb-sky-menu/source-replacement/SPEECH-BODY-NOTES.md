# Navigation speech decoding

`runtime/speech-body.c` decodes the fixed 2,792-byte navigation speech body
separately from MCU packets. Header DWORDs are type, priority, and item count.
Normal guidance (type 0) has at most five 556-byte records starting at offset
12. Each record has variable count, message ID and submessage ID, followed by
three 100-byte UTF-16LE phrases at offset 12 and three 81-byte phoneme strings
at offset 312. The final byte of each record is outside those fields.

`gm_speech_record` copies a record into owned fields. It validates the exact
body length, guidance count, selected index, variable count (0..3), termination
of used strings and BMP text validity before publishing output. Outputs remain
unchanged on refusal. A count of zero yields no record. Message and submessage
IDs are preserved; successful decoding does not establish that a retained
SpeechPAK prompt exists for those IDs.

`gm_speech_utf8` matches the factory `0x137B0` helper for terminated valid BMP
text fitting the 128-byte output buffer, including the terminator. Unterminated
text, surrogate code units and output overflow are refused without truncation
or mutation. These refusals are Homebrew memory-safety policy: the factory
helper has no output-capacity parameter and encodes surrogate code units as
individual three-byte sequences. This is not a claim to support supplementary
Unicode characters.

`gm_speech_phonemes` reproduces the ordered mappings in factory `0x44004` for
ENU, FRC and SPM, with the exact engine-specific prefix and suffix. Languages
other than 2 (FRC) and 3 (SPM) use ENU, matching the worker's default. All 311
mapping entries are recovered from the preserved original image by
`extract-speech-tables.py`; the generated constant data and producer/image
hashes are recorded in `runtime/speech-tables-provenance.json`. Unknown phonemes
return unavailable, and overflowing or unterminated input returns invalid.
Unlike the factory size-query/partial-write API, this helper publishes only a
complete string fitting 128 bytes.

When phonemes are empty, the factory uses its UTF-16-to-UTF-8 helper. When
phoneme conversion fails but fallback text exists, it instead calls locale
`wcstombs` with a 50-byte limit. That locale-dependent fallback is not silently
replaced with UTF-8 here: the future retained-engine adapter must establish the
CE conversion contract. Missing detail returns -15 in the original decoder;
the factory worker then plays the message/submessage with zero variable
arguments. That policy, unknown-prompt behavior and engine error handling still
need integration into the replacement renderer.

Type 2 tone selection yields the original ENU `<navi1>` default, `<navi2>` for
kind 1, `<navi3>` for kind 2, and `<navi6>` for kind 3, using DWORD offset 16.
Types 1 (XM traffic text from separate persisted data) and 3 (recognition query
response) are identified by the header but have no guidance-record or tone
adapter. They remain unavailable for playback; their different formats are
not interpreted as ordinary guidance.

`validate-speech-body.py` passed 598 compiled ARM checks. It executes the
original phoneme converter and UTF-16 helper with CRT boundaries simulated.
It also executes the complete original TTS worker and variable decoder, with
OS, transport and Nuance callback fixtures, comparing guidance IDs, language,
tone tags and prepared variable strings. Tests cover every recovered mapping,
ordered combinations, default language, bounded error cases, all record slots,
malformed counts/lengths/strings, and refused-output immutability. Call helpers
assert actual ARM return rather than accepting an instruction-budget cutoff.

No Nuance engine is initialized by these tests. No voice endpoint, CE owner
integration, microphone, speaker, prompt asset lookup or physical interruption
behavior is proven. The full replacement and navigation prompt gates remain
false.
