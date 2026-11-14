# Original CE USB enumeration and controlled re-enumeration

Latest continuation: the model now has 1,218 checks and opt-in NCM control/OUT
data stages plus NTB16 frame loopback. All six native regression modes and the
current verifier pass. Current evidence/host identity: `STATUS-carplay-ncm.md`.
The earlier checkpoint identities and counts below are historical.

Historical endpoint-zero checkpoint below. The isolated controller now also
has opt-in bulk loopback and integrated HSDMA; its current standalone suite
passes 1,182 checks. The older native proofs remain historical and no longer
pin the latest model. Native bulk diagnostics found an original receive
continuation defect; an offline instruction-tested candidate is available.
Current continuation and limitations: `STATUS-carplay-hcd-short.md`.

The receive candidate now passes native cold boot with a large receive capacity,
natural short/ZLP completion and timeout/recovery. It changes two existing HCD
instruction spans in a disposable ROM and uses per-packet RX DMA. The original
ROM still reproduces the short-read failure on the same test. The current
checkpoint verifies both results, and does not claim CarPlay or physical speed.

Refreshed current-model native passes:

- Enumeration/idle disconnect: `carplay-hcd-1794643648897904000`.
- Exposure/reset/re-enumeration: see the current
  `analysis/emulator-tools/carplay-usb/build/native-reset-validation.json`.
- Known-length bulk data/timeout/recovery: `carplay-hcd-1794643570743635100`.

All run folders are under `analysis/prototypes/usb-startup/`. Current isolated
host SHA256 is `b0742d58f31c0a656ad819b0fab023cf839b59b9ad0da7934582fd079b6e9f0b`.
The original ROM and five normal hosts are still preserved. The candidate
short-read firmware fix is not used in these native tests.

The original Azera CE HCD/USBD now runs against an isolated register-level MUSB
endpoint-zero model. This removes the earlier need to load usbd.dll directly
into a user probe process (which failed with193). The real host stack enumerates
the synthetic peer and supplies its original function table to a lab client DLL.
There are no replacement USB API callbacks in these native tests.

The private model/host lives under `analysis/emulator-tools/carplay-usb/`,
`carplay-source/` and `carplay-host/`. The original ROM, five existing host
executables and normal application are preserved. Current private host SHA256:
`d4e284c695c752f2cf0f60171ea39acf9004807b805128434e7c7db48fe9c891`.
The model's80 standalone checks pass. It implements endpoint-zero FIFO/CSR,
interrupt masks/read-clear status, address/configuration status stages, reset,
descriptors/qualifiers, and the exposure request. Bulk endpoints explicitly STALL.
Snapshots and bulk/DMA/physical USB passthrough are not implemented.

Native tests, both terminal passes without post-connect exceptions/fatal errors:

- Already-exposed peer: run
  `analysis/prototypes/usb-startup/carplay-hcd-1794641279747191000`.
  CE selects configuration6 through the new scoped preference. The native cache
  reports6 configurations, active6,4 interfaces/5 alternate records, and usbmux
  interface1/alt0/2 endpoints/classFF-FE-02. USBDeviceAttach receives the172-byte
  original table, accepts whole-device control, and gets the real disconnect
  notification. Registry preference/driver registration are restored/removed.
- Initially hidden peer: run
  `analysis/prototypes/usb-startup/carplay-hcd-1794641156567752900`.
  Initial enumeration has4 configurations and selects1. Production `ce-io.c`
  sends C0/52/0000/0004/0001 through original CE USB control transfers and reads
  reply0. Its context closes before the lab driver calls original DisableDevice
  for the active default interface. CE re-enumerates, sees6 configurations,
  selects6, and calls USBDeviceAttach a second time with matching native cache.
  Both reset removal and final disconnect notifications are observed.

Wire order is independently logged: SET_CONFIGURATION=1, vendor exposure,
controller reset, SET_CONFIGURATION=6. The DisableDevice call returned0 despite
successful re-enumeration; the test relies on the new attach/cache rather than
blindly retrying an ambiguous reset. No USB API uses the retired old IO context.
The lab DLL intentionally retains one self-reference until emulator shutdown to
keep its diagnostic state across reset. It is not a production lifetime manager.

The peer uses synthetic VID05AC/PID12AF/release7FFE/serial, with four captured
baseline configurations and an explicitly synthesized NCM configuration6.
No authentication identity/keys or claims of physical-iPhone acceptance are
included. Setup requests3/values3,4 sent by CE are explicitly unsupported and
STALL; they do not prevent these enumeration checks from passing.

Reproduce using `carplay-usb/README.md`; gate:
`python analysis/emulator-tools/carplay-usb/verify.py`.
Reports are in `carplay-usb/build/`, with full source/executable/ROM hashes and
per-run copies. Prior fixture tests remain separate and correctly scoped.

This proves original-stack enumeration, exposure **control IO**, controlled
reset/reattach and clean-idle disconnect for this synthetic peer. It does not
prove original-HCD bulk transfers, unexpected detach with pending transfers,
production module/worker ownership, NCM/IP, iAP2, valid authentication, media or
an iPhone CarPlay session. Next implement native-cache-validated bulk ownership
and extend the isolated controller's endpoint/DMA behavior. Keep the full goal
and CE backend work item open. No physical car or phone was flashed/reset.
