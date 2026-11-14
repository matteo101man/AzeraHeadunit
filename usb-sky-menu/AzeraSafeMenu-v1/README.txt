Azera Safe Menu v1 - October 7, 2026
Car feedback update: animated station heading, guarded unmute, main-frame popup,
no duplicate-wake cooldown, additional voice and window diagnostics.
Bluetooth routing update: explicit factory source-start request and confirmed
OEM state/timeout diagnostics. Audible car playback still needs testing.
Bluetooth menus update: Music, saved Phones and Details inside Homebrew.
Saved phones are read by one background worker; a slow file read does not
block menu controls. The UI publishes names only after the worker exits.
Full pairing / choosing a phone and remote play/pause are NOT implemented.
Installer launch fix 1: process functions now resolve from toolhelp.dll.
The previous installer could be rejected by CE before showing a dialog.

Use this package instead of the old v7/v10 large startup hooks.
The damaged v7 quarantine remains in DiskA3\Isv.

INSTALL
UPDATING THE INITIAL SAFE MENU YOU JUST TESTED:
On the special CE desktop where UComH_New and HGAMedia are absent, run
AzeraMenuInstall.exe. Choose NO at the install/remove prompt, then YES
to confirm removal. This same installer recognizes the exact initial,
car-feedback, Bluetooth-routing, both previous Bluetooth-menu, diagnostics, live-status, heron-splash and current safe loaders.
No separate removal EXE is needed.
Wait for removal success. Run AzeraMenuInstall.exe again and choose YES.
Restart normally. The installer preserves the damaged-v7 quarantine and
refuses altered/unknown loaders. Stop and preserve the log on any failure.
Simply changing USB files is insufficient: the internal loader verifies the
exact scene size/CRC. For later removal of THIS updated version, use the new
AzeraMenuInstall.exe, NO then confirm YES.

Verify normal Hyundai display and reversing camera after a normal restart.
Enter the special CE desktop where UComH_New and HGAMedia are absent. Run
DiskB\AzeraSafeMenu-v1\AzeraMenuInstall.exe and select YES. The installer
refuses running factory processes or existing active/pending/failed files.
It writes an inactive file, flushes/closes/compares it, renames to active,
then verifies it again. Preserve the new install log/message on failure.
Restart normally. Tap Homebrew in the factory header to open the app.

Only a tiny 10 KB button loader is installed internally. The Homebrew scene, audio and voice remain manual.
The optional branded splash runs in its own USB-loaded process at startup. The large scene stays on USB and is size/CRC
checked on a manual Homebrew tap. Keep this entire folder/name on USB (DiskB).
Hyundai can start without USB; the Homebrew button then reports missing data.
Close Homebrew and stop the car before removing USB.

HEY JARVIS
Mic rhythm and the private factory-Nuance listener start automatically when
Homebrew opens, only with known idle factory voice/call status. They share
one microphone stream. Voice pauses for factory voice/calls and exits when
Homebrew closes. Car ASR/RealSpeak resources are read, never modified.
The USB RealSpeak backup does not need installing or moving.

Say "Hey Jarvis" and wait for KK's typewriter bubble. Five text replies rotate:
"Yes?", "How can I help you?", "My name's not Jarvis, but.. okay..",
"You rang?", "I'm listening." These are visible replies, not spoken TTS.
The animated title shows the actual FM/AM frequency, or the reported source.
There is no separate station bar. The animated title hides during the bubble.
Each complete exact Hey Jarvis result opens attention; there is no separate
two-second wake cooldown. Factory end-of-speech detection and initialization
can still delay/miss a phrase; no sensitivity/acceptance threshold was weakened.

The recognized wake opens a 10-second attention window with six tap commands:
  Stop music: say "stop music" or "stop the music".
  Resume music: say "resume music" or "play music".
  Volume up: say "volume up" or "turn it up".
  Volume down: say "volume down" or "turn it down".
  Next: say "next track" or "next station".
  Previous: say "previous track" or "previous station".
The first accepted spoken/tapped command ends attention. KK says in text:
"Okay. Request sent!" OEM status determines whether the request takes effect.
Opening preserves already unmuted audio; known mute gets one toggle request.
Unknown status is queried without blind toggling. Stop/resume use guarded
factory mute toggling and do nothing if already in the requested state.
Next/previous uses connected Bluetooth track control, otherwise radio seek.
Pair your phone through Hyundai first. In Homebrew, the Bluetooth button now
sends the original factory C9 01 01 source-start request through PComh/UComH.
The factory Bluetooth process establishes/starts its stream after source
activation. The app does not require music already connected to request it.
It requires affirmative module OR music connection and known idle voice/call state, sends once,
then waits up to six seconds for valid Hyundai Bluetooth authority32 and
music connection1. Unknown status, disconnect, calls and timeout are logged.
The app never marks success from sending alone or writes sound authority.
Song metadata remains unresolved. Audible output requires the car test below.
Tapping KK manually previews a varied reply without arming voice commands.
Waiting 10 seconds restores the display; say Hey Jarvis again to arm.

LOGS / PARKED TEST
USB-root Azera-menu-runtime-XXXXXXXX.txt records mic readiness/data summaries,
fuel availability, voice states and wake/command dispatch. Azera-voice-XXXXXXXX.txt
records private engine initialization, semantic selections and cleanup.
VoiceDiagnostic values are hexadecimal: dialog_ms, pcm_dropped,
semantic_slot_count, wake_accepted, command_accepted and command_ignored_not_armed.
Runtime logs now print readable hexadecimal engine errors, periodic capture,
pending samples, dropped buffers, dialog count, window activation and close cause.
Existing logs are preserved; no microphone audio is saved or transmitted.
Listener states: 1 initializing, 2 listening, 3 paused, 4 error, 6 exited.
Missing/busy microphone never simulates a wake. Fuel still shows unavailable.

Parked: open Homebrew, wait for listening, say Hey Jarvis, then a command.
Try unrelated speech/silence, wait past 10 seconds, close/reopen and test a
factory voice/call transition. Return the NEW runtime and voice logs if it fails.
Button sound audibility and human/cabin recognition need car testing.

Your returned car logs demonstrate real wake and volume-up recognition. They
also contain repeated no-speech timeouts and one initialization error 87602001.
The update addresses an unnecessary startup AudioOn request associated with
mute, and transient shot ownership associated with display loss. Its physical
effects, camera behavior and cabin recognition improvement need your next test.
USB can make Hyundai select USB media. The new Bluetooth request attempts to
switch from that source through the existing factory controllers. Its physical
effect has not been tested here; no Parrot audio peer is attached to the emulator.

BLUETOOTH CAR TEST / DIAGNOSTIC BUILD
Revision: bluetooth-responsive-status-20261007.
Update the small internal loader using the same installer as described above;
USB file replacement alone will fail the old loader's scene CRC check.

Keep USB inserted. Open Homebrew once to start a 30-minute read-only session.
Bluetooth > Details > Save BT report adds a timestamped test mark and starts
one background snapshot. A baseline snapshot is also attempted on opening.
Return closes mic/voice normally; the passive state logger continues while
you use Hyundai's original Bluetooth screens. Reopen Homebrew after 30 minutes
to start another session. No factory logger is enabled and no port is opened.

Parked test:
1. Save BT report before changing phone connection. Note your phone and music
   app, and whether it was already paired/connected.
2. Return to Hyundai. Disconnect/reconnect your phone with OEM controls.
   If you test pairing a phone, do that there too. Reopen Homebrew and save
   another report after each operation; note which operation each mark follows.
3. Start a known song on the phone. Select FM, confirm audible radio, then
   Bluetooth in Homebrew. Wait six seconds. Note displayed state and whether
   music is audible. Try previous/next, FM then Bluetooth, and close/reopen.
4. In Hyundai test play/pause and two track changes. Note song titles and
   approximate time or sequence, then reopen Homebrew and Save BT report.
5. Note unexpected mute/screens, failures/messages, and whether selecting
   Phone music in Hyundai works when Homebrew's request fails.

Bring back USB-root Azera-menu-runtime-*.txt, Azera-voice-*.txt and
Azera-bt-*.bin / *.log. Keep all new results even if a step fails.
Runtime lines have uptime milliseconds, build identity, state changes and
15-second heartbeat: module/music/authority/basic/voice/call/mute, foreground
window class/PID, tap/menu coordinates, transport requests and outcome.
Missing getter values are unavailable, never inferred connection success.
The report worker reads the 760-byte factory saved-phone backup and at most
64 KiB from the end of each existing factory Bluetooth log. Source path,
copy status/error, original size, tail offset, copied bytes and CRC are logged.
Snapshots use unique USB names and never overwrite prior test results.

Saved-phone snapshots contain pairing names/identifiers; they are not live
phone identity or proof of connection. No contacts or microphone/music audio
are collected. Factory log files may be absent, disabled, empty or stale;
these cases are recorded. Passive getters and queued packet observations do
not capture all traffic inside btNeo or all synchronous OEM messages.
Your action sequence and audible observations are needed alongside the logs
for further pairing/playback/metadata work. Full Bluetooth routing is still
unverified in the car; this build does not add per-phone connect/pair commands.

VERIFIED HERE
Original CE ROM/factory engine recognized synthetic Hey Jarvis and stop-the-music
PCM, produced no extra wake/command for unrelated speech, paused/resumed and
exited without private exceptions. Actual ARM UI callbacks verify rotating
replies, typewriter, six action taps, expiry and animated-heading restoration,
startup mute guards, main-frame ownership and foreign-owner rejection.
This does not validate physical microphone, human voices/noise or vehicle audio.
Original ARM Bluetooth request builder and both controller dispatchers were
executed through the MICOM WriteFile boundary without injecting phone/source
state. Original incoming source-notification and acknowledgement code were
also exercised with explicitly synthetic packets. Released scene ARM tests
cover pending/confirmed/timed-out/interrupted selection and unchanged transport.
These prove software contracts, not MICOM interpretation or audible car output.

REMOVE
In special CE with factory controller/media absent, run this same installer,
choose NO and confirm removal. It removes only a recognized exact small loader and
preserves damaged quarantine. No OEM file, ROM, driver, map, registry or boot
sequence is replaced. Do not reinstall old v7/v10 to the repaired headunit.
The staged small hook reduces risk; later storage corruption cannot be ruled
out. Original Hyundai startup without any optional hook has fewer dependencies.

BLUETOOTH MENUS / CURRENT LIMITS
Tap Bluetooth on the left to open Music and request the factory Bluetooth
source. Tapping the connection strip opens Music without changing the source.
Music shows live OEM music connection and active-source state, previous/next
and Use Bluetooth for explicit source retry. A request never changes a local
cache to claim success. Factory source activation retains its auto-play path;
explicit remote play/pause remains unavailable. Control remains on the phone.
Back closes only the menu; FM/AM/XM selections close it and select that source.
Return to Hyundai still closes Homebrew. A voice reply temporarily hides the
Bluetooth page so recognized command chips remain accessible.

Phones reads \DiskA3\Bluetooth\bt_backup.dat without writing or changing it.
It displays up to five saved pairing names, with a Refresh button. Saved
pairing history is NOT the currently connected phone; live music status is
shown separately on Music. Missing/busy/malformed files show unavailable.
While Reading saved phones is shown, Back/source changes/other pages remain
available. A slow-read message appears after 2.5 seconds. Refresh never starts
duplicate workers, and Homebrew never waits for or kills a file-read thread.
Pairing new phones and choosing/disconnecting a particular phone still require
the original Hyundai interface. No supported owner-process IPC for those
operations has been established; internal module command numbers are not
external C9 packet opcodes. There are no fake pairing/connection buttons.

Details shows module availability, raw OEM music/audio state and call/voice
arbitration, and identifies unsupported title/artist/play-state reporting.
The software checks cover these menus and saved-name decoding, but actual
Bluetooth streaming/routing still requires a car test with this USB inserted.

CAR FEEDBACK / LIVE STATUS UPDATE
The returned diagnostic log showed16 Bluetooth attempts blocked by module0,
although music connection1 was received. Eligibility now accepts that actual
music connection; it does not label source32 merely because a phone connects.
Bluetooth's sidebar highlight means its menu is selected and remains lit while
that menu is open. The Music page separately reports confirmed audio source.

Frequency and volume use a read-only observer of actual Media B003 protocol
ring notifications when available. Radio basic59 fields and sound59/B1/B2
fields are decoded with device/slot/length/range checks into Homebrew-owned
state. Normal Hyundai dispatch and its caches remain untouched. This avoids
reading a different radio-band record through the original cached getter.
Fallback remains the existing OEM getters before valid observed data arrives.
No notification is consumed or replayed; no new receiver or serial owner exists.

Parked retest: open Homebrew from Radio and from Sound/Clock. Seek both ways,
change FM/AM and use physical volume controls. Confirm displayed frequency
and volume change along with the audible result. Then with phone music
connected, tap Bluetooth and allow6seconds; note success or timeout. Save BT
reports and retain all new runtime/voice logs. Software checks prove decoding
and request contracts; this update still needs actual vehicle validation.

HERON STARTUP SPLASH
With this updated internal loader and USB connected before normal startup,
a single background worker prefetches AzeraHeronSplash.exe from this folder.
All helper/asset file access is off Media's UI callback. The helper verifies
HeronSplash.bmp before showing a standalone four-second branded animation.
The supplied heron/logo/lettering stay stationary and centered; blue trails
animate around them. It only targets the verified HMA2Navi CAU_000 Caution
window and its unique Agree button. Other screens are not replaced.

After four seconds it uses the normal button input, preserving the original
readiness/disabled checks. Confirmation requires Caution to disappear and
navigation foreground. If OEM readiness blocks the button, it reveals the
normal Agree screen and exits without retrying. No cache or acceptance flag
is written and no firmware image/resource is changed.

Missing USB, wrong/corrupt image, unavailable API, changed foreground or
unmatched window leaves OEM startup available. A watchdog terminates only
this helper if it stalls; the original Hyundai apps keep running. This is
an optional visual layer and does not guarantee elimination of hardware or
storage failures. The original damaged-v7 quarantine remains preserved.

To disable only the splash, create an empty DisableHeronSplash.txt file in
this USB folder before starting the car. Homebrew still works. Existing
installer NO/remove continues to remove the exact whole optional loader.
New USB-root Azera-splash-launch-*.txt and Azera-splash-runtime-*.txt logs record
launch, asset validation, target checks and handoff (if the USB is writable).
Install/update the new loader using the same removal-then-install procedure;
USB replacement alone cannot add startup behavior to an older loader.

Splash validation: 32 helper ARM cases, original Agree contract checks and
loader worker checks passed. Native CE verified automatic helper entry.
The visible native splash and final Agree transition were not confirmed in
the emulator; this feature still needs a parked car test. Keep both new
splash logs for that test, including when the normal Caution screen stays.

RESPONSIVENESS UPDATE (bluetooth-responsive-status-20261007)
Car runtime2 confirms Bluetooth audio authority32/music1 after4.526seconds;
previous source attempts timed out while radio stayed active. Source switches
remain factory requests; already-active Bluetooth sends no redundant request.
The visible status now says Connecting only during a pending selection.

Runtime diagnostics now enqueue into a bounded56-line RAM queue. One worker
opens/writes/flushes the USB log; Media's UI does no runtime-log file I/O.
If the USB stalls, lines may be dropped (count reported), rather than blocking
touch/status handling. Recent queued/unflushed log data can be lost if
power is removed; normal flush target is1second, longer on stalled storage. No application data is replayed.

OEM queued observations schedule one coalesced UI refresh after OEM dispatch.
Missed-event fallback is120ms instead of240ms. Foreground radio/sound/clock
restoration also checks on the existing UI timer; Navigation/camera/foreign
windows remain untouched. Physical-car latency is not measured for this build.
New Status refresh records show queued age; Bluetooth skip delivery records
show target PID, send return and duration, without claiming song-change success.

A background-connected phone no longer changes radio seek icons/actions.
Previous/Next appear when Bluetooth is the actual audio source; controls are
held during voice/call. Exact C9/52 skip packets match factory previous/next,
including original internal press/release. All returned saved-phone snapshots
have both relevant control-capability bytes zero. That is a clue only: live
receiver readiness/profile status is not exposed by our current getters.

Parked retest: compare physical volume/frequency response in Homebrew and the
factory screen. Start phone music, wait for Bluetooth music active, then try
Next/Previous. If Homebrew skips fail, try the factory Phone Music skip controls
with the same phone/song and connection. Retain the new runtime/voice logs.
Install the new loader with the same NO/remove-confirm, reopen YES/install
procedure; the loader verifies this changed scene's exact size/CRC.
