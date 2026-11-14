# Manual headunit startup bundle

This development bundle starts the standalone UI and a separate resident
CarPlay service. It does not install a boot hook, replace HGAMedia, register a
USB driver, provision an identity or establish working CarPlay projection.

Keep these files together in one directory on the CE device:

- `AzeraHeadunitStart.exe`: starts the service and `GMarket.exe` using its own
  directory. A service launch failure does not prevent the UI launch attempt.
- `GMarket.exe`: existing standalone headunit UI.
- `AzeraCarPlayService.exe`: starts only the resident publisher; independent of
  the UI lifetime. Duplicate instances exit without replacing its authority.
- `AzeraCarPlayStop.exe`: requests cooperative service shutdown. It does not
  close the UI. A live USB owner must retire its lease before the service exits.

Run `AzeraHeadunitStart.exe` manually. The service defaults to disabled readiness,
so the rest of the UI can run while CarPlay configuration is incomplete. The
bundle does not change the factory startup path or vehicle services.

Configuration is read from the CE registry, not the PC registry:
`HKLM\Software\AzeraHeadunit\CarPlay\v1`.

| Value | Type | Meaning |
| --- | --- | --- |
| `Version` | DWORD | Must be 1. |
| `Enabled` | DWORD | 0 or 1; missing configuration defaults to disabled. |
| `BackendFlags` | DWORD | Bit 0 declares the USB receiver configured; bit 1 declares its authentication provider configured. Both are required to enable readiness. |
| `StoreDirectory` | UTF-16 REG_SZ | Existing absolute CE path to the private persistent pairing store. Required when enabled. |

These flags are configuration declarations, not proof of installed driver
functionality or successful accessory authentication. The actual receiver still
enforces its protocol and authentication boundaries. Stop the host before
changing configuration; configuration writers must acquire
`AzeraCarPlay.Host.Configuration.v1`. The host holds that mutex for its lifetime.
The service publishes a bounded, pointer-free configuration descriptor tied to
its resident session. The receiver joins that generation, reads the descriptor,
loads the existing store at its configured path, then activates the same backend
bus. Stale sessions and disabled configuration cannot authorize activation.
The descriptor is withdrawn before cooperative shutdown. Production driver
installation remains unfinished; this bundle does not contain a USB driver.

When enabled, the host validates the path, loads the existing two-slot pairing
store, obtains its controller count, then erases loaded identity material before
starting the publisher. Missing, corrupt, conflicted or inaccessible storage
leaves readiness disabled. It never creates replacement identity files. Use
private persistent storage that is excluded from removable-media and PC exports.
Fresh service sessions use the ROM's `CeGenRandom`; hardware entropy quality is
not established by the emulator tests.

The original-ROM test covers actual executable launches, default-disabled mode,
duplicate refusal, UI restart with the service retained, cooperative stop,
missing identity without provisioning, valid stored trust, and invalid-version
and corrupted-store rejection. A separate synthetic CE backend exercises the
private bus. A combined native USB test now uses the actual service executable
and the configured private store for touchscreen Pair, one enrollment and two
trusted reconnects. That run uses a private emulator USB host/ROM, explicit
fixture identity seeding and a synthetic authentication provider. It starts the
UI and service independently; the directory-relative launcher is tested in the
separate original-ROM startup run. Real accessory authentication, video/audio,
production driver installation and physical acceptance remain unfinished.

The stop helper uses CE's named `CreateEvent` behavior and signals only an
already-existing event. Stopping an absent service cannot leave a stop request
for its next launch. See [Microsoft's CE CreateEvent documentation](https://learn.microsoft.com/en-us/previous-versions/ms959948(v=msdn.10)).

Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI).
See the included GPL licence, NOTICE and Monocypher licence. The source and
build scripts are in the private [AzeraHeadunit repository](https://github.com/matteo101man/AzeraHeadunit). Bundle manifests bind
the exact source and executable hashes; local SDKs, firmware and credentials are
not included.
