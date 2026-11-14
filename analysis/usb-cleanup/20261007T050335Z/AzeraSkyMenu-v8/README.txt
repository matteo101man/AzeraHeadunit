AZERA HOMEBREW v8

Controls and animation
----------------------
Four source buttons: AM, FM, SAT, Bluetooth. MEDIA and OEM settings are removed.
Bluetooth highlights only confirmed music connection plus actual Bluetooth
sound authority; CD/USB never highlights it. Bluetooth source activation is
still unverified: choose Phone music in Hyundai first. The button reports the
real connection/source status. Previous/next replaces seek while connected.
Physical source/station/volume changes still refresh the Homebrew display and
light control icons. Opening requests audio enabled/unmuted once, then reads
OEM sound status; later physical mute/volume controls retain control.
KK holds his look toward pressed buttons for 1.6 seconds, then returns forward.
The expanding tap ring remains inside Homebrew only.

Microphone rhythm estimate
--------------------------
Microphone rhythm is enabled automatically whenever Homebrew opens.
No direct radio/Bluetooth music PCM feed is decoded. Per the owner's preference,
v8 attempts cabin-microphone beat estimation when the original voice/call
caches confirm idle. It queries the format before opening its own stream;
unavailable or already-owned input fails gracefully. Only this app's stream
is stopped/closed. Calls or recognition pause capture. No microphone samples
are saved to USB or transmitted. Speech and road noise can also trigger it.
Mic rhythm means capture started, not proof of music identification. Mic rhythm
waiting means unavailable, busy or unknown; the feature has not been switched
off. Sample-derived onsets move KK up/down
and nod his head; no timer is used as a substitute for detected beats.
Physical input/call coexistence and beat quality require an in-car test.

KK reply preview and voice commands
-----------------------------------
Tap KK to preview the cartoony Yes? speech bubble: it pops in, types the text,
holds briefly and fades away. RADIO and the station bar hide for its entire
visible duration, then return automatically. Hey Jarvis recognition is NOT
connected yet. The requested voice policy is automatic listening on opening,
once a real recognizer is available and OEM voice/call state is idle.
The original Nuance recognizer has a mutable LineSelUser grammar slot. An
isolated bridge can add the phrase and filter engine results, with ARM fixture
tests passing. Independent engine initialization and actual microphone
recognition remain unproved; this prototype is not installed by v8.
Ambient beat detection never fakes a wake
phrase or stops the music.

Experimental button audio
--------------------------
The physical v7 log shows PlaySound accepted its buffers despite no audible
sound. v8 uses the original speech output format/device: mono16 PCM at22000Hz
on waveOut device1, with original TTS START/END requests and acknowledgements.
Sounds are suppressed until a real OEM TTS END establishes navigation idle,
and while voice/call readiness is unknown/busy. Playing a normal navigation
prompt while the plugin is loaded can establish that observed idle state.
No OEM registrations are replaced and messages continue unchanged.
Playback remains experimental: acknowledgements have no request identifier,
so simultaneous factory prompts cannot be fully correlated. Physical audibility
is not established by the ARM tests. Do not describe this as a proven car fix.
Standalone preview still uses Windows PlaySound for the short button effects.

Car results and diagnostics
---------------------------
The supplied Wi-Fi report found zero active NDIS bindings and zero confirmed
WLAN adapters. It did not perform a wireless scan. Generic registry networking
components do not establish a fitted Wi-Fi radio.
Wi-Fi check still launches the unchanged helper at
\DiskB\AzeraSkyMenu-v8\AzeraWifiCheck.exe and saves fresh results beneath
\DiskB\Azera-wifi-results. Keep this folder name at the USB root.
Runtime logs now include real authority/band/frequency/volume/mute/basic status,
audio input/output capability queries, microphone state, and route observations.
Existing Azera-menu-runtime-*.txt reports are skipped and preserved.
Fuel level is not implemented. No verified native tank-level request was found.
See project fuel-level-access.md / fuel-obd-options.md for the external OBD
supported-PID test and captured-response decoder. Fuel economy is not tank level.

Install / upgrade
-----------------
Use the existing CE desktop entry method with the old DLL unloaded. In
PreviousVersionRemoval-v8 run the tool matching your old plugin and choose
NO, then YES. RemovePrevious-v7.exe also removes v7.1 (same plugin bytes).
After successful old removal, run AzeraSkyMenu-v8/AzeraMenuInstall.exe and
choose YES. It creates a fresh DiskA3/Isv folder, verifies the exact payload,
and refuses to overwrite an existing/foreign plugin. Restart normally.
To remove v8 later, run the v8 installer and choose NO, then YES.
USB-log collision repair and short Stage/Error diagnostics are retained.
Keep previous packages. Do not rename files to install.exe or use Hyundai's
firmware updater. No ROM, maps, driver or registry changes are part of this app.

Validation
----------
Compiled ARM execution checks UI, live status, microphone sample onsets and
cleanup, explicit opening enable, experimental route handling, standalone
failure paths and exact-payload installer behavior. Reports live in the project
usb-sky-menu/v8-*-validation.json and analysis/tests/v8-*.json.
The supplied car test covers v7; v8 hardware behavior remains to be tested.
