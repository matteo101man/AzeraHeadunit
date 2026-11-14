# Owned non-navigation dialogue history

Factory HGAVoiceHandler 0x468c0 pushes a row index and ten copied strings into
an allocated stack node. 0x46978 transfers or frees the strings when popping.
In 0x45730, Repeat pops then re-pushes the same frame; Back pops twice and
re-pushes the predecessor. Their final stack effects are respectively current
frame unchanged and current frame removed with predecessor restored.

The maintained runtime implements those final effects with an eight-frame
bounded owner. Each frame owns a complete canonical non-navigation plan and
ten bounded argument strings, lengths and presence mask. Push revalidates the
plan and arguments before changing count or existing frames. Navigation,
unresolved history references and control-only plans cannot be stored. Repeat
copies the current frame without mutation; Back copies the predecessor and
then erases/removes the current frame. The initial frame is retained; a Back
at the root refuses atomically instead of partially mutating history. Overflow
refuses without discarding older frames. Clear erases all frames and revokes
the history epoch. Store history off the CE worker stack and serialize calls;
output frame storage must be distinct from the history owner's storage.

The 34 production ARM checks cover root/empty behavior, owned slot retention,
malformed/stale/tampered frames, navigation/history denial, full capacity,
Back/Repeat sequencing and complete clear. Original history ARM functions are
not executed by this validator; the recovered factory sequence is the semantic
reference. No exact factory allocation/failure behavior is claimed.

The private native probe passes all 269 checks. It retains the default
entry/capture/result sequence,
then pushes explicit fixture plans for MainMenuVAD, Phone and DialogDialNumber.
Back returns Phone and replaces the actual SDK dialogue using the existing
next owner. Repeat returns Phone again and permits another SDK replacement.
Each result is checked through the actual borrowed-name export before final
history/dialogue/engine/module cleanup. These are explicit choice fixtures,
not speech recognition; slots in the native history frames are empty.

Argument-to-SDK-slot mapping, template expansion, arbitrary dialogue[-0]
resolution, subsequent Phone/DialNumber Run, main-app integration and controller
commands remain pending. No physical headunit/car readiness is claimed.
Navigation remains excluded; startup takeover is disabled. The private probe
executable is excluded from the development ZIP.
