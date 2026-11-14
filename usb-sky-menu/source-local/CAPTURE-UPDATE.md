# GMarket candidate update — October 13, 2026

The replacement UI now provides paged Contacts, Outgoing, Received and Missed
lists under Bluetooth > Calls > Contacts. Selecting a number opens the dialer
for review; only Call places a call. Each saved list is bound to the current
phone identity and read from a bounded private database snapshot. Active
database journal/WAL files block reading. These lists were tested using the
actual captured schemas/data, with unchanged source hashes.

The popup yields to the factory reverse-camera state and restores over an
eligible factory audio/settings screen afterward. During factory call/voice
activity it stops reclaiming the foreground. It retains the factory camera,
Bluetooth, MICOM and audio services. New vehicle camera visibility and speaker
audio still need a parked check; offline tests cannot confirm them.

The Music page explains the owner's observed flash-drive interference. Test
Bluetooth with USB removed. This update does not claim to fix the factory USB
source arbitration. Bluetooth song metadata and radio presets are out of scope.
The candidate makes no song-title request and has no radio-preset controls.

Install / Repair recognizes the exact startup hook recovered in the latest
capture, pinned to SHA256 d86d0b47bba1b67170257d581e08f103862d94d7307e8b19b883651cb3d42704.
An altered hook is refused. Full staging/readback and recovery rules remain.
Use the existing special CE recovery desktop for installation; the normal
CE Desktop button leaves OEM services running and is for recording, not repair.

The separate AzeraCarCapture v2 package has nine focused checks instead of the
old 32-step survey. Repeated factory steps, presets and Bluetooth song-text
checks were removed. All snapshot files get .azcap appended, preserving bytes
while preventing extension-based media playback. The InternalRecorder build
runs from DiskA3/GMarketCapture with USB removed, then results can be copied to
USB after Capture complete. Read AzeraCarCapture/README.txt for the one-time
Explorer copy and result collection. Existing saved captures were preserved.

Completed offline work: actual ARM request/UI/worker, private database and
camera-priority tests; exact-hook upgrade and corruption rejection; installation,
rollback, relocated-startup and loader/voice/position/spectrum regressions;
opaque recorder copy and internal storage/USB-gate checks. See the validation
files for exact hashes and test boundaries. The recorder's basic system and
Bluetooth logging are checked in the original CE emulator; optional media
logger discovery remains unproved on the physical car and is not required for
the focused session.

Unresolved beyond offline evidence: real incoming-call completion, camera
visibility/restoration over the new UI, Bluetooth speaker transport, in-call
microphone/audio transfer, private Nuance initialization and Bluetooth/radio PCM.
Private voice is not claimed fixed; historical initialization status 0x87602001
is still unresolved. Flash boot-logo replacement and CarPlay are separate work.
