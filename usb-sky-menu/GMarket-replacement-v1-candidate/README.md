# G Market standalone development candidate

Full factory replacement: UNFINISHED. Startup takeover: DISABLED.

GMarket.exe is a standalone native CE UI/controller candidate. It opens without
HGAMedia, preserves the sky/K.K. design and adds Sources, Phone, Settings and
Vehicle pages. Live hardware adapters are unavailable. It does not provide
working replacement radio, camera, phone or media yet. The target is all HGA
features except navigation; route guidance and navigation startup are excluded.

Settings includes a manual local clock editor and system information page.
Editing and Cancel leave the clock unchanged; Apply writes and verifies the CE
clock, within the OEM driver's 2000-2099 year range. An unset clock displays an
editable draft and requires explicit Apply. The original-ROM UI test uses a
supported private clock fixture and restores it after checking the controls.
System information reads actual CE version and RAM, with an explicit Refresh.
The time-zone page preserves existing custom rules until explicit Apply, offers
US presets and fixed UTC, and verifies CE readback. The 12/24-hour display
preference uses a standalone-owned registry DWORD, explicit write/flush/readback,
and original-ROM process-restart loading checks. Private fixture values are
restored after tests. Automatic synchronization, automatic seasonal transition
behavior, reboot/power-loss retention and complete hardware diagnostics remain
pending. See Source/CLOCK-NOTES.md, Source/TIME-ZONE-NOTES.md,
Source/CLOCK-FORMAT-NOTES.md and Source/SYSTEM-INFO-NOTES.md.

Vehicle displays fresh reverse and illumination observations only while the
controller transport is attached. Missing, stale and disconnected values are
shown unavailable. The normal candidate keeps transport disabled; its native
test verifies that unavailable state. A separately built private fixture tests
queued simulated MCU packets through the original MIM driver, production
reader/worker/snapshot and actual page, without granting hardware readiness.
This does not establish physical vehicle signals, ignition, camera routing or
automatic dimming. Private fixture executables are excluded from this package.
See Source/VEHICLE-STATUS-NOTES.md and Source/VEHICLE-UI-NATIVE-NOTES.md.

Saved brightness stores a standalone manual preference. Save verified level
saves the last display-driver readback; Use saved selects a draft, and explicit
Apply changes the display. Loading or missing/corrupt preferences never writes
hardware. Registry flush/readback and actual app-restart loading pass the
separate original-ROM UI fixture; reboot/power-loss durability remains pending.
The separate Dimmer page offers Day, Night and Auto with explicit Apply and
Disable. Auto follows only fresh attached illumination observations, writes
through the shared asynchronous display worker and requires original-DDI
readback. Stale/disconnected inputs retain the last verified brightness without
queuing fallback writes; manual brightness editing disables following. The pure
target algorithm has 156 ARM checks/66 original combinations, and the integrated
controller has 52 ARM checks. The final private original-ROM MIM/SPI UI run
passes all16 scenarios (maskFFFF), with exact writes/readbacks and zero
readiness; package acceptance requires its current app/host/source pins.
Selective native readback failure remains untested. Dimmer mode/level are
process-local, with no restart-persistence claim.
Physical automatic dimming, LCD-off and preference durability remain pending.
See Source/BRIGHTNESS-SETTINGS-NOTES.md and Source/DIMMER-NOTES.md.

Radio is integrated into the worker with a source/mode coordinator reimplemented
from original LibSystem (19,202 differential cases against the original ARM),
896 radio ARM checks plus 87 original-library checks, and 153 integrated worker
checks. The radio grant is event-driven (ended by ModeEnd, source change, power-off
or transport loss) and an explicit local policy re-queries basic/preset status
while radio mode is active. A Radio presets page recalls and stores six presets.
A private original-ROM run with a synthetic tuner peer covers source-on,
coordinator ACK, OEM startup writes, readback, a real Seek tap, capability
sustained past 3s, preset recall/store taps, a non-radio source and power-off.
Outcomes are observations, never confirmations. Normal startup keeps transport disabled.
It has no physical tuner or audible-routing acceptance. See Source/RADIO-NOTES.md
and Source/MODE-NOTES.md.

Settings now opens centered Sound controls for volume and mute. Lower/Higher
edit a local draft, Apply sends one request, and Back cancels the draft. The
worker requires current radio ownership and fresh sound observations; voice,
observed reverse, source loss and stale status deny mutations. A private
original-ROM synthetic amplifier test verifies exact packets and readback,
lost-reply UNKNOWN without automatic retry, read-only recovery and joined close.
The maintained module passes 1,261 ARM checks against 1,110 original LibSound
checks, plus six integrated ARM UI groups. Full call/camera/audio arbitration,
EQ, balance/fader, ASL and physical amplifier/audio acceptance remain pending.
Normal startup transport remains disabled. See Source/SOUND-NOTES.md.

Main menus and common actions now use matching pastel icons and puffy buttons,
with real alpha compositing and short bounce feedback. Animated status badges
open their diagnostic details when tapped. The fixed-memory storage browser
crosses 64-entry batches, handles empty/removed folders and retains failed-close
ownership. Current ARM/native/screenshot checks and the lab bundle cover these
changes; see Source/STORAGE-AERO-NOTES.md. Native wired CarPlay porting and the
new car/Android/iPhone microphone controls remain implementation work.

Phone opens maintained saved-phone, music, dial/call and saved-contact pages.
The normal-app private test exercises absent and synthetic unmanaged endpoints,
draft editing and close during a real pending read-only IPC worker. All11 steps
pass with capability/readiness and endpoint mutations held at zero. Full07FF
also requires actual app exit0 and joined worker cleanup. Pairing, phonebook
synchronization, calls and Bluetooth audio are still unavailable. The separate
289-check Bluetooth foundation and seven original registration checks do not
enable a backend. See BluetoothContract/STANDALONE-REUSE.md.

Original LibSystem source/mode/power traces pass92 ARM checks at explicit import
fixture boundaries. No native tuner or audio authority follows from those traces.

GMarketManage.exe stages/repairs this candidate and an independent recovery copy,
quarantines or uninstalls only exact managed app bytes, and preserves unknown
files and evidence. Activate replacement is locked. It does not replace the
factory startup chain or applications.

For development inspection from the existing CE recovery desktop, open
GMarket.exe manually. Close it before running GMarketManage.exe. Stage / Repair
verifies the known original startup configuration and all candidate bytes.
If staging succeeds, manual launch is available at
\DiskA3\GMarket-replacement-v1\GMarket.exe. Later maintenance is available at
\DiskA3\GMarketReplacementRecovery-v1\GMarketManage.exe. Startup remains factory.

The active CNC/QDC voice-menu runtime passes private original-ROM capture,
cancellation, result and cleanup checks with synthetic zero input. Recognized
commands and controller integration remain pending. The default factory
entry prompt now submits audio before capture starts; expert-suffixed playback
is tracked separately.
See Source/SPEECH-ENTRY-NOTES.md for the exact scope.

The reusable Run/Stop worker now uses a CE thread adapter with nonblocking
terminal-handle checks. It passes 28 worker ARM checks, 13 CE API ARM checks,
and 291 private original-ROM checks with synthetic input and joined result
collection. Main-app worker activation, spoken recognition and command delivery
remain pending. See Source/SPEECH-WORKER-NOTES.md.

The standalone UI now compiles the coordinated voice lifecycle and routes its
portrait tap, timer and ordinary close requests through the maintained owner.
The current app remains unbound and reports voice initialization pending; its
original-ROM test verifies an actual tap handler invocation and unavailable
status without starting factory owners. Live backend bootstrap, authority and
SDK teardown remain pending. See Source/SPEECH-UI-NOTES.md.

COVERAGE.md is the feature acceptance report. replacement-contract.json records
all 70 original application binaries and 28 required non-navigation feature
groups. Prior navigation compatibility work remains reference evidence. Source and
build instructions are included under Source. None of the reports establishes
physical-car readiness; complete replacement and full factory rollback are
still pending implementation and validation.
