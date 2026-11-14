# Requested UI, CarPlay and microphone continuation

Accepted user additions, 2026-11-13:

- Generate more artwork for buttons, settings and statuses in the existing
  sky/Dreamcast/Frutiger Aero style, with playful short bounce animations.
- Buttons should use icons instead of text. Error, unavailable and disconnected
  states should have animated icons too. Keep the touch hitboxes stable. Provide
  meaningful details for status errors on demand rather than hiding failures.
- Research native wired CarPlay receiver code and drivers from other vehicles
  and projects; attempt a suitable port and test it. A generic phone connection
  or mirroring app does not satisfy native CarPlay.
- Add microphone sensitivity settings with a live input-level bar, and select
  car microphone, connected Android microphone or connected iPhone microphone.
  Exercise both phone senders, transport, CE receiver and source handover.

Seven generated RGBA assets are saved in `assets/aero-v1/` under the replacement
source, along with prompts and tool provenance. The user found that first
glossy artwork inconsistent with the K.K. home page. The matching `assets/aero-v2/`
set replaces it with cel shading, warm ivory, muted mint and blue outlines.
40/56-pixel premultiplied resources use 132,608 bytes of constant pixel data;
cached native DIBs AlphaBlend over matching puffy button highlights. Native CE
renders the alpha path successfully. Main hubs/footer and common actions use
icons; error, unavailable, disconnected and waiting status badges animate and
open actual details when tapped. Short bounce behavior is preserved. Remaining
legacy controls and any inconsistent icon sizes still need review against the
user's icon-only requirement; preserve actual data labels and keyboard glyphs.

The SSD browser changes underway add 64-entry batches, backward navigation,
empty-folder recognition, cancellation and retained failed-close ownership.
ARM tests reach 1,025 files; native CE first revealed NO_MORE_FILES (18) for an
empty folder, now handled only after confirming that the directory exists.

## CarPlay research boundaries

Native wired CarPlay is an implementation deliverable, explicitly confirmed by
the user after the initial feasibility findings. Work list:

- [ ] Port and test bounded portable wire code on the actual CE ARM target.
- [ ] Implement CE USB configuration/claim/re-enumeration and bulk transport.
- [ ] Implement NCM/IP integration and iAP2 session lifecycle.
  - CE-side NDIS4 Ethernet adapter implemented and native-tested with real
    TCP/IP, ARP, UDP, link-down/up recovery and joined cleanup. USB NCM queue
    wiring now passes native socket traffic over the private controller; phone
    IP configuration and iAP2 remain open. Evidence: `STATUS-carplay-ncm-ip.md`,
    `STATUS-carplay-net.md` and `../carplay-ce/build/net-tests/checkpoint.json`.
  - The original ROM rejects IPv6 sockets. A native CE IPv6/TCP/UDP backend now
    passes real Linux interoperability, EUI-64/DAD and restart cleanup. Its USB
    NCM integration also passes real Linux TCP/UDP and CDC down/up recovery.
    Evidence: `STATUS-carplay-usb-ipv6.md`, `STATUS-carplay-ipv6.md` and
    `../carplay-ce/build/ip6-tests/checkpoint.json`.
  - The bounded iAP2 link engine now passes ARM/Rust wire comparison and native
    CE peer negotiation, fragmentation, ACK loss and data retry. Vendor USB
    attachment, control messages and authentication remain open. Evidence:
    `STATUS-carplay-iap-link.md` and `../carplay-ce/build/iap-tests/checkpoint.json`.
- [ ] Integrate a valid accessory authentication provider and verify its results.
- [ ] Port the video path, bind a usable decoder, and measure 800x480 playback.
- [ ] Route playback audio, car/phone microphone input and touch events.
- [ ] Test the complete receiver with the iPhone VM, including reconnect,
  malformed input, disconnect and source handover; keep unsupported VM features
  separate from physical-phone acceptance.
- [ ] Integrate the working receiver into the headunit interface and package.

The first portable framing port now exists in `carplay-ce/ntb.c`: NTB16 builder
and bounded parser translated from pinned LIVI Rust, with GPL license/NOTICE and
required attribution retained. Its actual ARM implementation matches76 upstream
Rust builder vectors, passes all5 upstream Rust tests,26 named malformed cases,
500 mutation cases and an original-CE-ROM private probe. This is partial progress
on portable wire code; USB backend, iAP2, authentication and video remain open.
It is not linked into the normal app and has not established a CarPlay session.

CE USB lifecycle progress: `carplay-ce/ce-config.c/.h` implement the original
stack's exact device/release enumeration preference for configuration6, with
durable backup, conflict detection and restoration. Original selector machine
code passes ARM fixture tests; the adapter passes real CE registry tests.
Native original-driver loading into the probe fails with error193. Expose/reset,
full HCD re-enumeration, active-cache validation and bulk ownership remain open.
Current evidence and limitations: `STATUS-carplay-config.md`.

The transfer portion now exists in `carplay-ce/ce-io.c/.h`: fixed-buffer CE
control/bulk operations, the exposure vendor request, SET_INTERFACE, exact
packet-boundary ZLPs and retained cancellation/closure ownership. Production
NTB framing is exercised through its read/write path. USB APIs remain explicit
fixtures in its ARM/native-runtime tests; this does not provide whole-device
attach/claim, native-descriptor validation, reset/re-enumeration or the detach
notification/worker lifetime. The USB lifecycle checkbox therefore remains open.
Current evidence: `STATUS-carplay-io.md`.

Original-stack continuation: an isolated MUSB endpoint-zero host now passes
native CE enumeration, native cache/configuration6 validation, disconnect
notifications, and an initially-hidden configuration test. The production IO
adapter sends the real exposure control transfer, retires its context, and the
lab client triggers original-HCD reset/new attach. The peer is synthetic and
bulk deliberately STALLs. Production attach/lifetime management, original-HCD
bulk/NCM and iPhone sessions remain open. Evidence: `STATUS-carplay-hcd.md`.

Bulk continuation: opt-in packet loopback and HSDMA now exercise original-HCD
data transfers. Arbitrary short reads expose an original receive-continuation
bug. The current candidate passes 1,225 ARM completion cases, 90 DMA-policy cases
and native CE cold boot with all 12 large-capacity short/ZLP reads. It uses
per-packet RX DMA and two in-place instruction spans in a disposable emulator
ROM. It is not installed in a vehicle; hardware throughput and complete phone
sessions remain unproven. Evidence: `STATUS-carplay-hcd-short.md`.

NCM continuation: `ncm.c/.h` and `ce-ncm.c/.h` now implement negotiated NTB16
Ethernet layout and CE class setup. The production C passes 600 independent
ARM wire-oracle layouts and a native CE NCM negotiation/12-frame loopback using
the receive-fixed private ROM. General descriptor discovery/device ownership,
NCM notifications and an Ethernet/IP interface are still required before a
phone network or CarPlay session can be established. Evidence:
`STATUS-carplay-ncm.md`.

Descriptor discovery continuation: the production CE backend now reads the
active configuration descriptors, validates CDC union/function relationships
and cross-checks selected endpoints with the live native cache. Its native lab
no longer uses a fixed NCM plan; discovery, negotiation and12 frame transfers
pass together. Evidence: `STATUS-carplay-ncm-discovery.md`. Complete USB owner,
MAC/notification handling and Ethernet/IP attachment remain required.

MAC/notification continuation: the CE backend now retrieves the reported MAC,
uses a dedicated owned interrupt context, and parses epoch/interface-scoped link
and fragmented speed reports. Native CE passes those events, preserves status
during an empty notification timeout, and closes data/interrupt contexts cleanly.
The rates are synthetic test values. Pending-unplug ownership, Ethernet/IP and
full phone sessions remain required. Evidence: `STATUS-carplay-ncm-link.md`.

`analysis/carplay-research/livi-sources.json` pins a public LIVI commit and 53
downloaded source files. Its native receiver supports wired CarPlay but depends
on platform USB configuration/claiming, NCM/IP, iAP2, authentication, media and
input paths. Its Linux backend uses sysfs, nusb and TAP/cdc_ncm; its application
uses Rust 2024, Slint, GLib and GStreamer. Those binaries and backends cannot be
copied directly into Windows CE. Portable wire-code experiments and CE-specific
adapters are the next implementation work. No CarPlay session is proven yet.

Primary references:

- https://developer.apple.com/carplay/ — vehicle integration links to MFi.
- https://github.com/f-io/LIVI — native receiver, supported systems, dependencies
  and authentication requirements. Read source and licensing notices before reuse.
- https://developer.android.com/reference/android/media/AudioRecord
- https://developer.apple.com/documentation/avfaudio/avaudioengine

The public MockMFI project also makes software-identity claims; these are not
evidence that this headunit or iPhone VM can establish CarPlay. No identity or
credential has been imported from another vehicle.

## Microphone implementation boundaries

The existing maintained `runtime/pcm-in.c` and `pcm-in-ce.c` provide fixed-buffer
CE wave capture, with separate native synthetic-input evidence and explicit
ownership requirements. They are a starting point, not an integrated microphone
settings feature. A gain control must distinguish software speech-input gain
from a real hardware input gain; do not label a software multiplier as changing
the microphone's analog sensitivity. The live meter must consume actual frames,
show stale/missing input honestly, and stop when the settings session ends.

Phone apps need explicit microphone capture permission and foreground stream
controls, bounded framing, freshness and sequence checks, and measured transport
capacity. Switching must stop/join the previous source, discard old queued audio
and prove which source is active. Never display simulated movement as real mic
input. Native iPhone VM Bluetooth is unsupported, so its available transports and
emulated microphone behavior require separate validation.

The full replacement and these additions remain in progress. The SSD/icon unit
now passes its refreshed ARM/native/visual checkpoints and ZIP readback. The
current lab bundle is recorded in `phone-bridge/network/dist/network-package-validation.json`;
it includes the v2 PNGs and prompts. CarPlay porting and microphone settings
remain implementation deliverables, not features supplied by that bundle.

Microphone continuation: `runtime/microphone.c` now implements bounded in-place
PCM16 software gain (0.25x..4x), raw/processed peaks, mean absolute level and
clipping counts, plus source/epoch/sequence rejection and a 250-ms stale meter.
`validate-microphone.py` passes 43 ARM cases and compares 299,536 samples to an
independent oracle. Original `audioin.dll` volume exports are verified ARM no-op
stubs (28 cases). An isolated nonzero ADC emulator, private original-wave-driver
probe and native runner are added; this work is described in
`usb-sky-menu/source-replacement/MICROPHONE-NOTES.md`.

The settings page is now integrated in the current normal application candidate.
It has icon source cards, software-gain controls, a real capture-driven bar,
clipping indication and detail icons. Explicit Play starts capture; source change,
Stop, Back, footer navigation and shutdown cancel/join it. The normal app passed
the original-ROM synthetic-ADC UI test, including all three measured gain levels
and unavailable Android/iPhone microphone choices. The phone audio transports
and speech-input routing remain implementation work. The previous sealed lab ZIP
does not contain this new page. Current evidence: `STATUS-microphone.md` and
`microphone-ui-checkpoint.json`.


CarPlay backend continuation: the bounded iAP2 engine now negotiates and echoes
all three session types through actual CE bulk APIs, original USBD and the
candidate HCD in the private controller emulator. Dropped ACK/data recovery,
fragmented reads, maximum frames and controlled close pass; 16 ARM adapter fault
invariants pass separately. Current scope and reproduction:
`STATUS-carplay-iap-usb.md`. Higher control/authentication/media and production
unexpected-unplug ownership are still required before this becomes phone support.


Control-message continuation: bounded CSM framing, wired identification encoding
and asynchronous certificate/challenge job state now pass independent Rust and
native CE checks. Stale jobs, premature success, partial messages, pending output
and provider failures are covered. See `STATUS-carplay-csm.md` for exact scope.
This is not yet connected to USB/iAP2; real provider credentials, full CarPlay
session/media and phone acceptance remain required.


USB control integration: `csm-iap` now connects the bounded control layer to the
reliable link and native CE USB adapters. Split 6 KB certificate/challenge
fixtures, fragmented/coalesced messages, dropped ACK/data recovery, and retained
non-control sessions pass against the unchanged Rust engines. Current native
scope and remaining provider/session/media work: `STATUS-carplay-csm-usb.md`.
No real credentials or actual phone authentication were used.


Provider backend continuation: the bounded asynchronous mfid client and IPv6
transport now complete real CSM provider jobs in native CE over Linux TCP against
unchanged Rust protocol handling. Remote failure cannot trigger automatic replay;
reply caching, stale jobs/generations and cancellation are tested. Current scope:
`STATUS-carplay-mfi-provider.md`. Test credentials are noncredential fixtures;
valid-provider acceptance and combined USB/provider ownership remain required.

Combined receiver continuation: USB/control and TCP provider jobs now run
together in one native owner. Positive exchange, provider rejection and injected
network loss pass with ordered retirement. See
`STATUS-carplay-combined-receiver.md`. Provider Ethernet remains an independent
emulated channel; actual credentials, production USB ownership and full
phone/media/application acceptance remain open.

USB lifetime continuation: original USBD retires transfer storage before its
removal callback. A private early-notify ROM candidate now passes original ARM
lifecycle checks and actual CE pending-read unplug tests, including a polling
worker joined before callback cleanup. ClosePipe's FALSE-after-consumption
behavior is also verified. See `STATUS-carplay-usbd-detach.md`. Migrate the
production receiver/CE IO owner to this ordering and verify reconnect before
claiming unexpected-unplug support; physical and full CarPlay acceptance remain.

The CE IO worker handoff and version-guarded callback cleanup helper are now
implemented and tested with an actual pending read in the original CE runtime.
Fault cases preserve unresolved ownership and prevent consumed-handle replay.
The normal IO context size is unchanged. The production receiver's enclosing
DLL/module owner, reconnect and application wiring are still required; see the
production handoff section in `STATUS-carplay-usbd-detach.md`.

Device owner continuation: `ce-owner.c/.h` now own the module pin, worker,
notification and callback cleanup, with fourteen ARM fault groups passing.
Native testing completes two pending-read reconnect cycles and cleans all three
connections, but the third native bulk issue is refused. Its strict acceptance
gate remains red; see `STATUS-carplay-owner.md` for current evidence and the
next investigation. Full receiver/app ownership integration is still required.

The third-read refusal is now traced and fixed in an emulator-only ROM: original
HCD AbortQueue omitted the active transfer's deleting destructor, leaking its
32 KB DMA buffer on unplug. The patch passes 180 ARM combinations and all three
native pending-read reconnect cycles, with zero allocated DMA bytes between
connections and after final cleanup. `STATUS-carplay-hcd-abort.md` and the owner
checkpoint preserve the original failure alongside the candidate recovery.
Full receiver/protocol/app integration and physical acceptance are still open.

Combined receiver/owner integration now passes three complete native CE
USB/control/provider epochs with pending-read unplug and reconnect. The actual
worker retires protocol/network state before the production owner closes USB;
all six provider TCP connections and the final module/mutex close. Evidence:
`STATUS-carplay-receiver-owner.md`. These are noncredential fixtures on separate
provider Ethernet; in-flight job/partial-message unplug, shared USB NCM, real
phone/media acceptance and normal-app lifecycle still need work.

Session-message port: `session-wire.c/.h` now provide bounded availability,
start-session and transport-identifier codecs against unchanged pinned LIVI
definitions. ARMv4T validation passes 326 typed reference byte comparisons and
279 malformed-input rejections. Packed multi-address list encoding was checked
against the reference's list macro. See `STATUS-carplay-session-wire.md`.
This is wire-format groundwork: receiver routing, lifecycle/message direction,
readiness policy, endpoint selection and media establishment remain open.

Session readiness continuation: recovered the missing pinned LIVI helper-stack
flow in a separate hash manifest. It confirms phone availability -> receiver
start request after identification/authentication. `session-control.c/.h` now
implement readiness, one listener-scoped owned output, token/generation commit,
revocation and retirement; 14 ARM groups pass with production control and
synthetic credentials. `STATUS-carplay-session-control.md` records the policy
and evidence. Adapter routing, actual listener/native peer and media remain.

Reliable routing continuation: `session-route.c/.h` connect the readiness owner
to optional `csm-iap` callbacks. The adapter preserves the selected output
producer across fragmentation/backpressure and commits only after full queue
acceptance. Eighteen new ARM groups and the existing sixteen bridge groups
pass, including revocation, auth restart/failure and link/epoch retirement.
See `STATUS-carplay-session-route.md`. Actual listener provisioning and a fresh
native CE/independent-peer proof remain next; older native reports predate this
optional-route source change.

Incoming TCP prerequisite: the production IPv6 wrapper now exposes two bounded
listeners, with existing-slot reservation, one accepted owner per listener and
re-arm/stop handling. Native CE versus Linux clients passes six connections and
56,220 bytes each way across two lifecycles, including busy reset and half-close
responses. Close/abort also invalidates unread prior-client bytes. Outbound
UDP/TCP regression and ARM reservation/pool checks are recorded separately in
`STATUS-carplay-listener.md`. The routed CarPlay start still needs to be joined
to this actual listener and independently checked by the native USB peer.

Native start/endpoint integration now passes three full fixture-auth USB epochs:
the production session-listener owner derives the bound address, the unchanged
Rust schema decodes each 98-byte request, and Linux connects to that advertised
port for a 513-byte echo/close. Listener/session/network/USB ownership retires on
pending-read unplug, including final module/mutex disposal. Fourteen new ARM
binding/failure groups pass; `verify-session-owner.py` checks raw/current
evidence. See `STATUS-carplay-session-owner.md`. This establishes endpoint
reachability through the start message, not projection or real authentication;
shared USB NCM, RTSP/media and app integration remain required.

Shared-USB preparation: the existing synthetic descriptor already contained
iAP2 and NCM, but the private host modeled only one transport at a time. A
separate composite model now routes both endpoint pairs and notifications with
independent queues. All 4,410 baseline plus 1,038 composite C++ checks pass.
`STATUS-carplay-composite-model.md` records its separate host builder and next
native multi-channel owner/NCM/session proof. This is model progress, not yet
native shared-USB acceptance.

Native shared USB now passes: the composite probe discovers/configures NCM,
opens iAP2/NCM/interrupt pipes and gives all three contexts to the production
owner. Provider and advertised-endpoint TCP both traverse USB NCM to Linux.
Three fixture-auth/start/endpoint/unplug epochs pass, with 94/108 NCM frames,
three independently decoded starts, 1,539 endpoint bytes each way and complete
three-channel USB cleanup. `STATUS-carplay-composite-owner.md` records scope,
the initialization-order correction and remaining failure/app/media work.
The strict `verify-composite-owner.py` checkpoint checks current raw/native/ARM
evidence. Real credential/phone and projection acceptance remain unfinished.

RTSP wire continuation: recovered the pinned LIVI projection sources separately
and ported request framing, owned partial/pipelined input and safe response
generation to C. Production ARM passes 360 parsed-field/response comparisons
against the unchanged Rust module, all 360 fragmented streams, exact header/body
ceilings, 27 malformed requests and injection/epoch/timeout/erasure checks.
`STATUS-carplay-rtsp-wire.md` records scope and stricter CE limits. Replacing the
native endpoint echo with real RTSP requests, then receiver info/pairing/media,
remains next; this wire codec alone establishes no session.

Native RTSP continuation: `rtsp-ip6.c/.h` now own accepted TCP request tokens,
retained pipelines/partial output, deadlines, half-close and generation-safe
retirement. Sixteen ARM fault groups pass. The native composite USB probe now
replaces echo with fragmented OPTIONS plus pipelined SETUP/OPTIONS over NCM:
all nine replies across three epochs match unchanged Rust-generated bytes,
including three unpaired SETUP refusals. Buffers erase and USB owner cleanup
passes. `STATUS-carplay-rtsp-owner.md` / `verify-rtsp-owner.py` record evidence.
Receiver info, pairing/crypto, real media and normal-app promotion remain open.

Receiver-info format prerequisite: `bplist.c/.h` now encode trusted owner-built
metadata trees to the reference binary-plist format. ARM passes 389 exact Rust
comparisons, Unicode/nested types, 64 KiB output, 1,024 objects and depth 32,
plus malformed-tree/overflow/cycle rejection and temporary pointer erasure.
`STATUS-carplay-bplist.md` records scope. Actual `/info` identity/capability
policy and RTSP dispatch remain next; no media capabilities were enabled.
