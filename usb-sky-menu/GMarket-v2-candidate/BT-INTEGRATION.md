# Bluetooth integration: current capabilities

October 13: Calls > Contacts now includes Contacts, Outgoing, Received and Missed lists. Each uses a bounded private snapshot of the selected phone's database, checks journal/WAL and phone identity, and requires an explicit Call after selecting an entry. `capture-updates-validation.json` verifies the actual captured schemas against the compiled UI/worker. Bluetooth song metadata is deferred. The Music page warns when USB is connected because the owner observed it interfering with Bluetooth speaker playback; test using the separate internal recorder with USB removed.

Homebrew supplies its own music, pairing, contacts and calling controls while keeping
the original factory Bluetooth service and serial owner underneath.

The main screen exposes AM, FM and Bluetooth; SAT, fuel/music-sync labels and
Wi-Fi check are removed. While Bluetooth is open, its cached sky replaces the
main controls, title and K.K. Background taps and source keys are consumed;
Back restores the main view. The Phones page keeps pairing controls visible
when the service is offline, with disabled actions and an unavailable status.
Pairing and choosing a saved phone use the Homebrew controls when the factory
service is ready; the older Hyundai-only fallback message has been removed.

| Capability | Before owner integration | Current build |
|---|---|---|
| Bluetooth source selection | Original OEM request/confirmation | Retained |
| Previous / next | Original OEM transport | Retained |
| Play / pause / stop | Unavailable on Music page | Worker-based original factory requests |
| Saved phone list | Persisted history | Live owner names and identities; history fallback if adapter absent |
| Select phone | Required factory UI | Connect with fresh identity validation; no silent replacement of a connected phone |
| Add / cancel pairing | Required factory UI | Discoverability requests and live status polling |
| Pairing PIN | Factory UI only | Validated four-digit factory PIN while pairing requested |
| Startup | Adapter not installed | Manager installs at existing owner path; unchanged supervisor starts exactly one owner |
| Recovery | Homebrew hook only | Also verified Bluetooth original backup and restoration |
| Dial / answer / hang up | Factory UI | Homebrew dialer and state-gated factory call requests |
| Contacts | Factory UI | Paged selected-phone saved contacts, mobile/home/work numbers; explicit Call after selection |
| In-call keypad / microphone / audio transfer | Factory UI | DTMF, mute/unmute and original audio-transfer requests |
| Disconnect / delete / held-call switching | Factory UI | Still factory UI; not exposed by adapter |
| Song title / artist / confirmed remote play state | Unavailable | Still unavailable |
| Internal PCM / K.K. music sync | No verified feed | Still unavailable; test tones are simulated |

## Installation and rollback

The manager embeds the exact original, the three-byte import-name variant and
the current HMI forwarding proxy. Install / Repair refuses unknown owner/proxy
or backup bytes and refuses live Bluetooth/supervisor processes. It stages,
flushes and reads back an original backup under
`\DiskA3\GMarketRecovery\btNeoP.original-v1.exe`, then the proxy and owner at
`\DiskA\application\BT`, before activating the Homebrew boot hook. It does
not change the supervisor, startup XML or registry, and never launches a second
owner. Quarantine/Uninstall restore the original before disabling Homebrew.

DiskA must be writable. Native tests use disposable RAM DiskA/DiskA3; they do
not establish permissions or power-loss durability on physical storage. Keep
power on during maintenance. If activation or restoration fails, preserve all
messages/files and stay in CE recovery until the original owner is verified;
do not infer success from an opened dialog. Quarantines and original backup are
retained. A missing owner is repairable only with the exact original backup.

## Verification and remaining work

The current compiled GMarket UI is tested against the compiled owner and
original ARM command paths: music controls, bounded live UTF-8 names, stale
identity rejection, discoverability/cancel, PIN validation, unavailable owner,
source/call guards and unknown timeout without retry. Synthetic parsed OK
events execute the original discoverability callback; OS locks/timers and
terminal module submission are fixtures. This is not a real phone pairing.

The unchanged factory supervisor starts the adapted owner in the original CE
kernel at its unchanged executable path. Cross-process IPC and a process count
of exactly one owner pass. That test supplies a synthetic UComH window, not
MICOM/Parrot replies. Native installation separately checks owner/proxy/backup
bytes, app scene loading, internal recovery and original-owner restoration.
Fault-injected ARM recovery tests cover unknown/live owners and failed proxy
writes, owner activation/readback, and interrupted absent-owner repair.

Call tests execute the original call dispatcher and serial formatter and verify
`ATD<number>;`, `ATA`, `AT+CHUP`, `AT+VTS`, `AT*PMMU` and `AT*PATR`. Dial IPC
contains a fixed 40-byte inline number buffer, never a foreign-process pointer.
Dial requires an idle phone, no voice/call activity and the matching selected
phone identity. Answer requires incoming/waiting state; tones/mute/transfer
require active state. Unknown timeouts are reported without retry.

Contacts use a bounded private copy of PBDB.dat, refuse an observed rollback
journal/WAL, and query only the table matching the live selected phone's
12-digit address. SQLite opens the private copy only. Names and numbers are
validated; selected identity and address are checked again after reading.
Switching phones invalidates a selected contact for dialing. These are saved
factory contacts; synchronization completion and caller-name display are not
provided by Homebrew. The factory service and its prompts still run beneath it.

Typing and selecting a contact do not place calls. Review the number and tap
Call. At least three digits are required: the factory maps shorter numbers to
speed-dial slots. Dialing accepts digits and an optional leading +; USSD and
arbitrary command strings are rejected. The in-call keypad sends DTMF.

Emulated music PCM and stereo duplex call PCM test signals validate simulated
play/pause, mute/unmute and hang-up behavior. They are not car audio captures.
SQLite and filesystem contact interfaces are host fixtures, with generated SQL
executed against SQLite; native phonebook synchronization is unverified.

Physical speaker/microphone output, complete phone pairing/profile negotiation and car
startup remain unverified. Disconnect/delete, held-call switching, caller-name display and metadata remain factory features. This is
an emulator-tested candidate, not a verified replacement for every native
Bluetooth feature. No physical USB or headunit was modified.

Build: `python usb-sky-menu/source-local/build.py`. Run its `validate.py`,
`validate-bluetooth-install.py`, `validate-regression.py` and `run-native.py`.
UI test: `python analysis/prototypes/bt-owner-bridge/validate-homebrew.py --local`.
Call dispatch/audio test: prototype `validate-calls.py`; actual GMarket dialer
and contacts test: `validate-call-ui.py`.
Supervisor test: prototype `build-probe.py --supervisor` then `run-startup.py`.
Seal with `python usb-sky-menu/source-local/package.py` after copying current
owner evidence into the `BluetoothOwner` folder.
