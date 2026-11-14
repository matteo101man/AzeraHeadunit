# CarPlay receiver enrollment policy — November 14, 2026

The receiver now has a production policy adapter at the actual RTSP
`POST /pair-setup` boundary. It replaces the unconditional enrollment switch in
the native USB lab. Permission is consumed when the complete request reaches
dispatch, before SRP entropy or persistence. Ordinary info requests and trusted
phone verification do not consume it. Default channels still have no enrollment
gate; their previous behavior is retained.

`app-channel.c/.h` borrows a policy, channel and setup configuration from the
serialized receiver worker. Its session and USB epoch must match. The adapter
installs a channel admission callback, so callers cannot bypass it with the
manual enrollment API. The channel owns the hook until it stops; adapter cleanup
refuses to free a live hook. Sync publishes waiting, enrolling, verifying,
verified or offline/error from real protocol state and the store's trust count.
Channel shutdown withdraws pairing capability. The adapter does no IPC, USB or
file work under a lock. The worker retains the policy across reconnects.

Nine new ARM groups passed on the actual policy, adapter, RTSP/TCP, setup,
store, pair verification and cipher code:

- Missing, cancelled and expired permission sends 470 without setup entropy or
  a save. A fragmented request cannot retain permission past its deadline.
- Info does not arm SRP or consume the window; manual enrollment cannot bypass
  an installed hook.
- Authorized M1–M6 consumes once and persists trust, followed by verification
  and encrypted info matching 1,637 independently generated response bytes.
- EOF retires the channel and borrowed hook. A trusted phone reconnects without
  Pair, additional setup entropy or another save.
- Pair can authorize a retry on the same connection after initial refusal.
  Cancel after admission leaves the ongoing handshake intact.
- A live hook cannot be freed, and an obsolete publisher session cannot grant
  admission.

The existing 14 channel, 11 TCP adapter and 11 enrollment ARM groups also pass.
The optional hook adds eight ARM bytes: channel 484,424; TCP owner 485,520.

The private native USB emulator run passes one explicit mailbox Pair command,
one enrollment, two CE trust reloads, three verifications and nine encrypted
requests across three USB epochs. The rate counter stays at one throughout;
only the first publisher generation acknowledges a Pair command. Each epoch
records actual pairing/verification states and retires the adapter, named
publisher and its handles before reuse. CE trust files match the independent
phone's expected bytes. The independent Linux phone checks the SRP proof,
signatures and encrypted requests. The existing USB control regression is also
rerun after changing the channel core.

Before Pair, the native controller injects one malformed mailbox operation. It
receives an invalid-command acknowledgement; USB control continues and the next
valid command succeeds. Policy rejections do not become network-loop failures.

This native test queues the same public command as the app from its private CE
controller probe. Fixture scheduling delays the first phone exchange while the
controller opens permission; it is not production admission code.
The touchscreen app and USB receiver have **not yet run together**. The previous
[app/publisher test](STATUS-carplay-app-controls.md) remains separate. A persistent
production receiver service must expose pairing before a phone starts sending
requests, then bind this adapter after accepting a connection.

All credentials and entropy are fixtures. The native USB run uses the private
emulator and a private copy of the ROM with the previously documented USB abort
fix; the original firmware is unchanged. No actual MFi credential, media
projection or physical phone acceptance is established. Receiver startup/app
integration, real accessory authentication, video/audio and CarPlay touch
forwarding remain required. Unplug during active setup/provider/save operations
and physical timing are still open acceptance work.

Sources and tests are under `carplay-ce`; `verify-enrollment-owner.py` checks
current source hashes, ARM artifacts, actual CE policy records and the native
wire/store evidence. Small current reports are preserved in `carplay-policy/`.
