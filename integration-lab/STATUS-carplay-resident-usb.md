# Resident service and USB receiver — November 14, 2026

The native USB receiver now uses the resident service's cross-process bus for
pairing admission and status. The headunit app can open Pair before a phone
attaches. A new USB lease preserves that original deadline instead of reopening
or extending it. The resident publisher remains ready after unplug, retaining
the saved-phone count and attempt budget across reconnects.

`service-receiver.c/.h` provides the receiver-side bus client and channel hook.
It claims a lease before negotiation, maintains its heartbeat between bounded
IO steps and admits setup at the actual RTSP request boundary. Ordinary info and
trusted pair verification do not consume permission. A stopped, stale or replaced
service cannot admit a new handshake. No USB, storage or crypto runs under the
private bus gate. A live borrowed channel prevents client retirement.

The receiver stops and erases its protocol/store state before returning its USB
worker. Only after the USB owner joins that worker and retires device callbacks
and all three IO contexts does its completion path release the service lease
and client mapping/handles. A dedicated retired-backend cleanup API checks the
gate, layout, session and epoch while permitting a stale publisher heartbeat.
It cannot admit work or refresh authority; it prevents a crashed publisher from
trapping an already retired lease. A replacement generation is left untouched.

Eight new ARM groups pass actual RTSP/TCP setup, persistent trust, pair
verification and encrypted info through this adapter. They cover missing
permission, ordinary info, manual bypass refusal, trusted reconnects, service
stop/death/replacement, live-hook retirement and gate contention. The response
wire is the same 1,637 bytes independently checked in the enrollment tests.
The 14 resident state/bus groups also pass with the stale-publisher cleanup API.

The combined native test passes:

- Actual app touch Pair before the emulated phone USB connection is created.
- Exact equality between the accepted pre-USB deadline and the deadline seen by
  the receiver after acquiring its lease.
- One unknown-phone enrollment into actual CE files, two trust reloads, three
  pair verifications and nine encrypted requests. Independent Linux phone crypto
  and unchanged Rust wire/plist oracles check all 24 requests: 2,369 request bytes
  and 3,928 response bytes.
- One resident session and one consumed attempt across all three USB leases.
  The app observes verified control, then returns to ready/waiting after each
  detach. A malformed mailbox command remains a rejection without dropping USB.
- All USB owner, callback, handle and key retirement checks pass before each
  private bus lease is released. Final service shutdown withdraws app readiness
  and closes its worker and mappings.

The first attempt ended its UI observation while pairing was still underway;
the UI observer now allows the receiver's full startup window. Subsequent
testing exposed a teardown race when ten-millisecond idle polling reached link
removal before the USB removal callback. The idle read after the exchange is
now bounded at one second, preserving the established pending-IO cancellation
and retirement sequence while remaining within the three-second heartbeat
window. Existing protocol and permission deadlines are unchanged.

`carplay-ce/verify-service-receiver.py` verifies current source and ARM hashes,
native raw flags, the original deadline, persistent trust, captured traffic,
cleanup ordering and resident-service retirement. Small current reports are in
`carplay-resident-usb/`; the refreshed service-only reports are in
`carplay-service/`.

This uses the private USB emulator and the private ROM copy with the previously
documented USB abort fix. The original firmware and normal hosts are unchanged.
Readiness configuration, credentials and entropy are fixtures. The resident
worker is launched by the private test controller; production installation and
startup/configuration remain unfinished. No real accessory authentication,
CarPlay video/audio projection or physical phone/car acceptance is claimed.
Unplug during active setup/provider/store work is still a separate acceptance
task. Android, ESP32, PC access and native vehicle-service work also remain open.
