# Standalone service host and manual launcher — November 14, 2026

The resident service now has its own CE executable, stop-request helper and
directory-relative headunit launcher. `AzeraHeadunitStart.exe` starts the service
and the existing standalone UI as independent processes. Closing and reopening
the UI retains the same service session. A duplicate service instance exits
without replacing it. Nothing installs a boot hook or registers a USB driver.

`AzeraCarPlayService.exe` reads bounded, typed configuration from the CE registry.
It defaults to disabled readiness. Enabled configuration requires both backend
configuration declarations and an existing valid private two-slot identity
store. Unknown versions, malformed paths/values, missing storage and corrupted
identity data leave readiness disabled. There is no automatic provisioning,
fallback identity or store repair. Loaded identity material is erased before
starting the publisher. `CeGenRandom` supplies nonzero service generations, with
no deterministic or clock fallback; physical entropy quality remains unverified.

The host holds a configuration mutex for its lifetime. The stop helper signals
an existing stop event; it does not close the UI or force a USB owner to retire.
The host waits for cooperative lease/worker cleanup. A native compatibility issue
with the initial event-opening path was resolved using CE's named
[`CreateEvent` behavior](https://learn.microsoft.com/en-us/previous-versions/ms959948(v=msdn.10)), checking `ERROR_ALREADY_EXISTS` before signalling. A stop request
while absent does not leave a request for the next start.

Validation passed:

- Seven ARM configuration groups: default disabled mode, typed values, version
  and backend bits, path/string bounds, registry failures and retained key-close
  ownership.
- Three standalone ARM executables build with original-ROM exports verified:
  current host 342,528 bytes; stop helper 3,072 bytes; startup launcher 3,584 bytes.
- All 14 native original-ROM startup observations pass: launcher, absent-stop,
  duplicate refusal, UI restart with service retained, clean stop, missing store
  without provisioning, valid stored trust, pre-backend Pair, invalid version,
  corrupted store, restored configuration/data and test-owned handle cleanup.
- A separate CE backend process passes eight private-bus lifecycle checks. Its
  verified state is synthetic; this run does not contain actual USB traffic or
  cryptographic phone verification.
- `verify-service-host.py` checks source/artifact hashes, actual raw flags,
  existing fixture store bytes and the unmodified ROM identity. The local ZIP
  contains the exact tested executable bytes plus licence, notice, instructions
  and a source/file hash manifest. It contains no SDK, ROM, identity files or
  credentials.

The manual development ZIP is
`carplay-ce/build/service-host-package/AzeraHeadunit-startup-dev.zip`.
Build it with `build-service-host.py`, test with `tests/run_host_native.py`, then
verify/package with `verify-service-host.py` and `package-service-host.py`.
See [startup/configuration instructions](../carplay-ce/STARTUP.md).

The backend configuration bits are operator declarations, not proof of working
drivers or accessory authentication. The newer
[standalone-service USB test](STATUS-carplay-host-usb.md) now connects the actual
host executable, session-bound configuration and private store to native USB
enrollment and reconnects. That combined test starts the UI and service
independently; this original-ROM run covers the directory-relative launcher.
Automatic startup/installation, real accessory authentication, video/audio,
CarPlay input and physical phone/car acceptance remain unfinished. Android,
ESP32, PC access and native vehicle-service work remain open too.

Current small reports are preserved in `carplay-host/`. The original firmware
and factory startup path are unchanged; the bundle starts manually with CarPlay
readiness disabled until configuration and existing storage pass validation.
