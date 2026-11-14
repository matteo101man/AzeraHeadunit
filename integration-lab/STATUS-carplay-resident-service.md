# Resident CarPlay service foundation — November 14, 2026

The receiver has a new resident policy core, private CE bus and publisher worker.
It separates the service's lifetime from a USB lease. This enables pairing
before a backend attaches and preserves readiness after that backend detaches.
The new worker is a production component; moving the USB receiver onto it and
installing production startup are still pending.

`service-state.c/.h` keeps a pointer-free 128-byte state. It contains public
policy metadata and two separate heartbeats, without identities, pairing codes
or keys. The resident publisher owns its heartbeat; backend progress cannot
refresh it. Attach changes the USB epoch while preserving the original accepted
pairing deadline. Enrollment consumes that window once and retains the rate
budget across leases. A three-second backend timeout disables permission and
holds the lease until the backend cooperatively retires. Generations cannot wrap
or be reused. Stop withdraws readiness before waiting for backend retirement.

`ce-service-bus.c/.h` maps this state across CE processes under a separate named
mutex. It rejects unknown layouts, live duplicate publishers, expired publisher
heartbeats and stale sessions. A stale service with a held backend cannot be
overwritten. Handle/view creation, release and cleanup failures preserve caller
ownership. An abandoned mutex is refused. This is local process coordination,
not a security boundary against privileged CE processes.

`ce-service-worker.c/.h` owns the resident thread and existing public app
publisher. Claim starts with readiness disabled. Its caller must validate backend
configuration before enabling readiness; this does not establish accessory
authentication. No USB, crypto or storage work runs under the private gate.
Shutdown waits for the backend lease, withdraws the public publisher, disposes
private state and closes handles. Join is nonblocking and retains the context
until the thread actually exits and its handle closes.

Validation passed:

- 14 ARM groups cover pre-attach permission, original deadline preservation,
  one-time consumption, rate limits, stale generations, timeout/tick wrap,
  held-lease shutdown, duplicate/stale service claims and CE resource faults.
- The original-ROM native run uses the actual standalone app and the resident
  worker. Touch Pair succeeds before a backend process starts. A separate CE
  process joins the private bus, preserves that deadline, consumes permission
  once and publishes a synthetic verified state. After it detaches, the same
  publisher stays ready and the app can open/cancel a new window. Explicit
  service shutdown returns the app to unavailable and retires resources.
- All 13 native service/UI observations and eight backend observations pass.
  The existing app lifecycle/settings/restart suite also finishes `000003BF`.
- `carplay-ce/verify-service-state.py` checks current source hashes, actual raw
  flags, private native artifacts and the unchanged original ROM identity.

The native backend process is a lifecycle fixture. Its verified state does not
represent cryptographic phone verification or USB traffic. Those are covered by
the separate [app/USB checkpoint](STATUS-carplay-app-usb.md), which still uses
the earlier per-device publisher. The new resident service and the USB receiver
have not yet run together. No actual MFi authentication, media projection or
physical phone acceptance is claimed here.

Next: migrate the receiver's admission/status adapter onto this cross-process
bus, preserve its owner/USB cleanup rules, and repeat the combined app/USB test
with Pair before attachment. Production launch/configuration, actual accessory
authentication, video/audio, input forwarding and physical acceptance remain
open. Current small reports are preserved in `carplay-service/`.
