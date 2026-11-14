# SDK result-to-owned-frame mapping

Factory HGAVoiceHandler 0x45730 uses the matched QDC row to derive result keys.
For >s.NAME< it queries s.NAME. For >s1.NAME< it queries s.NAME and s1.NAME,
then copies the first value from each returned array. Dynamic choice aliases
are matched before key construction, so their raw prefixes are not slot keys.
The reviewed non-navigation partition contains 19 slotted rows; the generated
key manifest pins the factory source, partition, generator and header hashes.

The adapter requires a live, armed, epoch-matching owned SDK result after
worker join. It borrows/copies the actual choice through the result owner,
creates the canonical non-navigation plan, then queries the exact matched-row
keys through the bounded slot copier. It selects the first copied value as
HGA does, fills argument presence bits and lengths, and clears slot scratch
after each query. Successful empty arrays leave the argument absent; a present
empty first string remains present. Partial slot errors, stale authority and
navigation/unsupported choices clear both the entire frame and scratch.
UNKNOWN result or session ownership returns UNKNOWN without SDK calls. The
frame retains owned bytes after SDK result close. Allocate frame and scratch
off the CE worker stack, keep them distinct and serialize result owner calls.

The 261 compiled ARM checks cover the entire 251-row factory partition,
matched aliases, exact keys, first-of-many selection, empty arrays versus
present empty strings, second-query failure, revocation and stale epochs.
SDK choice/slot exports are fixtures here; populated recognized native slots
are not claimed. The key rules come from recovered factory source rather than
an original helper ARM replay.

The separate native probe passes all 283 checks. It invokes this adapter
on the actual cancellation
result before close. It requires an owned canonical frame or explicitly
cleared unsupported choice, and cleared slot scratch. The existing native
capture, result, transitions, Back/Repeat, renderer and explicit fixture
PlayPrompt/SpeakText sequence continues through full cleanup. This verifies
adapter invocation/lifetime with a cancellation result, not populated speech
slots. Audio playback fixtures remain distinct from actual SDK result data.

Recognition input, populated native slot evidence, subsequent Phone/DialNumber
Run, SDK dynamic slot/provider preparation, main-app worker integration and
controller action delivery remain pending. Navigation remains excluded;
startup takeover is disabled. The private native probe executable and original
SDK/resources are excluded from the development ZIP.
