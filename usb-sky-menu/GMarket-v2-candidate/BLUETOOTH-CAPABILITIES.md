# Bluetooth capabilities before and after owner integration

Historical comparison before startup integration. **The current build now
integrates startup and phone controls; see [BT-INTEGRATION.md](BT-INTEGRATION.md).**

The GMarket internal Homebrew build now contains the verified owner client and
Play/Pause UI. Its loader identity and embedded recovery/installer payloads were
rebuilt together. The archive includes the development owner runtime, but
factory startup is not changed: Play/Pause requires that endpoint to be hosted
by the single Bluetooth owner. App installation alone cannot enable it.

| Capability | Previous GMarket build | Current GMarket build |
|---|---|---|
| Select Bluetooth audio | Original OEM source request and observed confirmation | Retained |
| Previous / next track | OEM packet wrappers when Bluetooth is the active source | Retained |
| Play / pause | No controls on Bluetooth Music page | New worker-based factory requests; endpoint required |
| UI responsiveness | Background saved-phone reads | Also background owner IPC with unavailable/busy/timeout feedback |
| Request result | OEM source/transport feedback | Adds accepted-but-unconfirmed result and no automatic retries |
| Saved phone names | Read-only factory pairing history | Retained; history does not imply a live connection |
| Choose a saved phone | Requires Hyundai UI | Still requires Hyundai UI; guarded connect exists in backend only |
| Discoverability / pairing | Requires Hyundai UI | Still requires Hyundai UI; start/cancel discoverability exists in backend only; PIN/completion unfinished |
| Calls, disconnect, delete pairing | Requires Hyundai UI | Unchanged; owner adapter does not expose them |
| Song title / artist / confirmed play state | Unavailable | Unavailable |
| Bluetooth music PCM / K.K. music sync | No verified internal feed | Unchanged; generated test audio is a simulation |
| Real speaker output | Requires parked hardware test | Still unverified |
| Owner runtime packaging | No owner adapter | ABH.dll and derived btNeoP.exe included separately; no automatic startup/install |

The previous GMarket archive and file hashes are preserved under
`analysis/prototypes/bt-owner-bridge/GMarket-before-owner*`.

Verification uses the actual new GMarket scene DLL and matching ARM symbols:
four UI/worker-to-factory integration cases plus existing installer/recovery,
loader, voice, position and music-sync regressions. The earlier owner tests
cover 49 ARM cases and five native CE IPC checks, with generated PCM and real
factory AT command formatting. Native app installation is tested separately;
neither native test establishes phone acknowledgement or physical audio.

Build: `python usb-sky-menu/source-local/build.py`

Integration test: `python analysis/prototypes/bt-owner-bridge/validate-homebrew.py --local`

Other checks: `python usb-sky-menu/source-local/validate.py`,
`python usb-sky-menu/source-local/validate-regression.py`,
`python usb-sky-menu/source-local/run-native.py`.

Package after all checks pass: `python usb-sky-menu/source-local/package.py`.
No physical USB or headunit was modified.
