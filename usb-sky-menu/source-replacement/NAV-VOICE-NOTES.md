# Navigation speech boundary

Navigation speech is a shared voice dependency. Original HMA2Navi routines
`0x1FF4C` and `0x49D34` find `VoiceHandlerClass` and send WM_COPYDATA with tag
zero, a 2,796-byte buffer, and wParam zero. The four-byte prefix is
`60 00 FC B1`, followed by a 2,792-byte structure. The body comes from navigation
model offset `0x7740` through the original copy helper `0x2E924`. Sound-disabled,
navigation-state/permission, and missing-window branches suppress the request.

This format does not use the MCU packet length byte. It must remain separate
from the 257-byte MIM/LibComm parser. The factory voice handler `0x33F58` removes
the extended FC marker, recognizes navigation operation B1, and copies the body
to its speech buffers. It can suppress requests while booting, USB resetting or
recognizing, and preempt or queue based on priority. The waiting-buffer helper
`0x30FA0` permits two pending bodies and preserves FIFO order. These facts do not
mean an arbitrary copied body is safe to execute or synthesize.

`runtime/nav-voice.c` implements only the dedicated exact-prefix/size admission
and two-slot copied queue. Admission requires an authorized navigation origin
and a nonzero session. Its metadata has monotonic internal sequence numbers;
original navigation supplies no request IDs. Queue saturation and sequence wrap
refuse admission without mutation. Disconnect erases queued bodies and session
authority. No caller pointer survives admission.

The queue stores the raw body. Separate bounded header, guidance-record, text,
phoneme and tone decoding now has original ARM comparison evidence; see
`SPEECH-BODY-NOTES.md`. There is no live voice window, public speech endpoint,
priority/preemption engine or synthesis adapter yet.
WM_COPYDATA wParam zero does not itself authenticate an original navigation
sender; origin binding still needs a concrete retained-process integration.
Accepted means copied into this queue, not spoken or ready. The normal app has
not been wired to the new component and cannot claim working navigation prompts.

`validate-nav-voice.py` passed 61 compiled ARM checks. Both original navigation
senders and their model-copy helper execute unchanged, with OS permission,
mutex, log, CRT memory operations and send boundaries simulated. The test compares
complete frames for four body patterns and both senders, checks suppression
branches, and compares FIFO/body output with the original voice waiting-buffer
helper. It also verifies malformed sizes/prefixes, untrusted origins, full queues,
copy lifetimes, sequence wrap and disconnect. There is no native endpoint or
physical speech evidence.

Further original voice evidence is exported under
`analysis/bluetooth-re/corpus/HGAVoiceHandler.exe`. Speech worker `0x31258`
requests MCU sound use with `D0 02 FD 02`, waits for the start event, and releases
with `D0 02 FD 03`. The receiver's D0:12 and D0:13 branches set the corresponding
start/end flags and events. The factory worker attempts each request up to three
times with one-second waits. The handshake and bounded timeout implementation
now have compiled ARM comparisons with the original worker and receiver; see
`SPEECH-USE-NOTES.md`. Controller integration, synthesis/codec, priority and
interruption behavior remain implementation dependencies. This evidence does
not establish actual amplifier, microphone or speaker behavior.

`LibSound`'s SetSoundAuthority export only updates its process-local cache via
`0x1014AC`; loading the library or setting that cache cannot recreate factory
sound ownership. Preserve the original ASR/Nuance assets and reusable voice
libraries while replacing the companion's non-navigation process duties.
