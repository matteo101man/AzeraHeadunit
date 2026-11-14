# Native configured prompt-library creation

The guarded original-ROM probe creates the retained SpeechPAK root, plain PPL
and configured PPL through maintained engine steps and closes all three through
production cleanup. Its exact completion is
`PASS PPL native T117 S0 E0 K0 R1 N0 P1 A0 I0 O0 F0 B4096 Z4096`.
Partial-root name lookup remains refused. The experiment stops before VAD/VDE/CNC.
No synthesis, recognition, native name invocation or speaker output occurred.

The previous 0x87602013 failure changed to 0x87602003 after staging RealSpeak and
prerecorded resources. The RealSpeak headers reference external DiskA2 voice
fonts. The two original font files are present under workspace RealSpeakSolov4
and total 117,210,240 bytes. With read-only access to copies of those fonts,
configured PPL creation and cleanup succeed. Original files and headers remain
unchanged. Failed runs are preserved in `speech-ppl-native-runs`.

`prepare-speech-ppl-fixtures.py` generates the exact 91-file copy table for the
factory RealSpeak tree, ENU prerecorded audio and four configured pronunciation
dictionaries. The table and manifest carry current hashes. The CE probe copies
these files into disposable RAM at the factory paths; it also stages the same
config/prompts/models used by the root probe. It reserves a private 16 MiB CE
object store while retaining at least 32 MiB RAM. No application storage policy
or original headunit storage was changed.

Large fonts are copied into the private host fixture's ASR_DB directory and
exposed through the emulator's existing read-only external-volume resolver.
The boot harness now accepts this read-only ASR root for private USB probes.
Only disposable headers adapt `DATA.FILE:\DiskA2\ASR_DB\` to
`DATA.FILE:\DiskB\__maps_DiskA2\ASR_DB\`; the report records both hashes.
The full boot log confirms that the slow Samantha font was opened through the
read-only resolver. Both external copies and originals are hashed before/after.
The production path-resolver checks pass for reads, write/EOF rejection,
alias mutation denial, normalized paths and traversal bounds.

Native checks include resource copies, original SDK loading, callback tables,
root/plain/configured handles, early unload and asset-release refusal, callback
revocation, native handle close, asset unpin, reference release and owner cleanup.
The runner seals source, build, producer, resource generator/manifest, boot
harness, ROM, emulator and fixture bytes and checks the full exception log.
Package gates reject stale evidence. Probe executables, original DLLs, models,
audio and voice fonts are excluded from the installation ZIP.

The audio authority is a synthetic grant. Full VAD/VDE/CNC construction and
cleanup now pass the separate engine probe. Recognition execution, live
dialogue/name borrowing, worker/controller composition, actual
audio arbitration and physical acceptance remain unimplemented or unverified.
This passing dependency probe does not mark the voice feature complete or
enable startup takeover.
