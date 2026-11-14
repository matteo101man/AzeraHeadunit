# Standalone service and USB receiver — November 14, 2026

The native USB receiver now obtains the private store path from the actual
standalone service executable. Its authority no longer comes from a resident
worker started inside the private test controller. The controller starts
`AzeraCarPlayService.exe`, the unchanged headunit UI sends Pair before USB
attachment, and the separate USB owner joins the current resident generation.

The service publishes a bounded 464-byte configuration descriptor through a
private named mapping and gate. It contains the resident generation, enabled
configuration, backend declarations and private store path; no identity or
controller keys. Disabled/invalid configuration cannot supply an enabled path.
The descriptor is withdrawn before cooperative service shutdown.

`ce-receiver-config.c` joins the private service bus, reads configuration for
that exact generation, and checks that the service remains ready. The receiver
loads the existing store from that path and activates the already joined bus.
A replacement or closing service cannot authorize that activation. Any failed
operation retains owned handles for cleanup; there is no fallback directory or
automatic identity provisioning. Backend configuration flags remain operator
declarations, not proof of real accessory authentication.

Validation passed:

- Eight ARM configuration-handoff groups cover absent/disabled publishers,
  exact generation matching, malformed descriptors, contention/abandonment,
  replacement, and failed release/unmap/close ownership.
- Nine receiver ARM groups cover actual RTSP admission, independent enrollment
  and encrypted control, live-channel retirement, stale publishers and the new
  joined-generation activation boundary. A service replacement or shutdown
  between configuration lookup and activation rejects the backend.
- The updated actual service passes the original-ROM startup suite, including
  disabled and valid configuration handoffs and wrong-generation rejection.
  The existing 14 startup and eight synthetic-backend observations still pass.
- The combined native USB run passes one unknown-phone enrollment, three pair
  verifications and two stored-trust reconnects. Its actual UI observes verified
  control and waiting readiness across all three epochs. The same service
  generation, original pairing deadline and one-attempt budget are retained.
- The independent Linux phone checks live proofs/signatures and exact wire
  bytes: 24 RTSP requests, nine encrypted requests, 2,369 request bytes and 3,928
  response bytes. All three USB channels retire before each backend lease.
- The private configured directory contains the exact expected two-slot store.
  No root-directory store appears, and the driver performs no provisioning.
  The test controller explicitly seeds only a deterministic empty accessory
  identity before starting the service; the phone is initially unknown.
- Service stop joins the actual executable, the UI loses readiness, test-owned
  registry configuration is removed, peers close and no post-dispatch CE
  exception appears. Six normal emulator hosts and the original ROM retain
  their recorded hashes.

The combined run uses the private USB emulator host and private abort-fix ROM,
an explicitly seeded fixture identity and a synthetic MFi provider. It does not
prove real accessory authentication, physical phone compatibility, power-loss
durability or working CarPlay projection. The service and UI start independently
in this USB run; directory-relative launcher behavior is covered separately by
the [original-ROM startup test](STATUS-carplay-host-launcher.md).

Reproduce with `tests/validate_host_binding.py`,
`tests/validate_service_receiver.py`, `build-service-host.py`,
`tests/run_host_native.py --isolated-host`,
`tests/run_host_usb_native.py --isolated-host`, then `verify-host-usb.py` and
`package-service-host.py`. Current small reports are in `carplay-host-usb/`;
the refreshed standalone startup reports and bundle manifest are in
`carplay-host/`. See [manual startup instructions](../carplay-ce/STARTUP.md).

The manual ZIP contains the tested service/start/stop/UI executables and no USB
driver, identity, SDK or ROM. Production driver installation and automatic boot
integration remain unfinished, along with real authentication, video/audio,
CarPlay input and physical acceptance. The original firmware and factory
startup path remain unchanged. Other headunit, Android, ESP32 and PC-access work
also remains open.
