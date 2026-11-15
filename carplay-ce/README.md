# Windows CE CarPlay receiver port, in progress

New components and actual iOS alternative-capture tests:
[PC/audio/iPhone continuation](../integration-lab/STATUS-pc-audio-iphone.md).
This does not mark production CarPlay, native CE live iPhone mirroring, factory
audio acquisition, full A/V synchronization or physical acceptance complete.

Visible emulator demo: [recognizable dashboard preview](../integration-lab/STATUS-carplay-phone-preview.md)
replaces the unlabeled rainbow decoder pattern in new visible integration runs.
It uses the existing Aero artwork and clearly says **SIMULATED PHONE**.
On this computer, [Start-CarPlay-Preview.bat](../integration-lab/Start-CarPlay-Preview.bat)
runs the native USB/H264 preview. Real iPhone projection remains in development.

Latest lifecycle: [queued audio ownership loss and USB detach](../integration-lab/STATUS-carplay-usb-audio-lifecycle.md)
passes paired audio withdrawal while screen/RECORD stay active, and real native
buffers still queued at unplug. Independent PCM/DMA checks and cleanup pass;
the visible scenario uses the labeled dashboard preview.

Latest transport milestone: [negotiated audio and video over USB](../integration-lab/STATUS-carplay-usb-audio-live.md)
passes three native CE reconnect cycles with 36 PCM packets, 18 displayed frames
and encrypted touch/events. Independent audits verify 25,344 signed samples and
226 post-driver DMA reads. Factory authority is an explicit lab grant; shipping
audio advertisement, microphone capture and physical iPhone/car acceptance remain open.

Latest USB integration: [audio coordinator in the USB worker](../integration-lab/STATUS-carplay-usb-audio.md)
binds native audio admission, the write gate and atomic ownership handling to
the real network loop. Three screen/touch reconnect cycles pass with factory
audio and microphone grants absent. Negotiated audio over USB is still pending.

Latest ownership: [paired audio resources and local authority](../integration-lab/STATUS-carplay-audio-resource.md)
require both phone ownership and a separate factory grant. Native tests verify
audio withdrawal with queued buffers while screen ownership/RECORD persist.

Latest coordinator: [nonblocking playback admission](../integration-lab/STATUS-carplay-audio-receiver.md) holds SETUP
for native driver warmup, delivers negotiated PCM and retires revoked output.
Native audio and the three-cycle screen/USB transport regression pass.

Latest native audio: [negotiated session through CE playback](../integration-lab/STATUS-carplay-audio-session-native.md)
passes pairing, encrypted setup/RECORD, 36 UDP packets and original-driver DMA
checks in one run. Control transport remains a synthetic TCP/file boundary.

Latest admission: [authenticated audio session router](../integration-lab/STATUS-carplay-audio-session.md) passes
18 ARM groups, including negotiated-key Ethernet/UDP and final-reply-byte gates.
Combining this router with native CE playback remains the next step.

Latest audio transport: [native IPv6/UDP to CE audio](../integration-lab/STATUS-carplay-audio-ip6.md) passes
36 encrypted Ethernet packets through the original driver and DMA capture.
Authenticated RTSP audio binding remains the next integration step.

Latest admission work: [audio SETUP parser and shared stream-key ledger](../integration-lab/STATUS-carplay-audio-offer.md).
Eleven ARM groups pass; RTSP/UDP integration remains open.

Latest: [native DMA audio verification](../integration-lab/STATUS-carplay-audio-dma.md)
checks original-driver half/frame timing and every captured post-driver buffer.
The deliberate wrong-interrupt control detects stale audio despite successful callbacks.


The [audio clock checkpoint](../integration-lab/STATUS-carplay-audio-clock.md)
now passes original-ROM waveOut delivery/cleanup on an emulator matched to the
original driver. The audit verifies 36 encrypted voice/stereo packets, native
callbacks and cleanup, with unchanged production timing limits. RTSP/UDP audio
admission, codecs, microphone capture and factory routing remain unfinished.

The earlier [audio port](../integration-lab/STATUS-carplay-audio.md) now has native C
playback/microphone RTP packets and a bounded CE PCM playback owner. Nine packet
and six playback ARM groups plus 20 upstream Rust packet tests pass. That checkpoint
recorded native playback failures, now addressed by the private clock model
above. Audio is not advertised yet.

The [first screen activation checkpoint](../integration-lab/STATUS-carplay-admission.md)
now lets the verified UI request the screen before video starts. Three native
USB connections start native-owned and wait for actual UI Untake requests;
35 typed commands, video, touch and final unplug are independently audited.
Audio/microphone, factory arbitration, real MFi and physical acceptance remain
open. The phone side is an independent open-source model, not Apple iOS.

The earlier [permanent screen checkpoint](../integration-lab/STATUS-carplay-permanent.md)
now uses Take/Untake for normal native UI leave and CarPlay reopen. Seven new
ARM groups, three native USB sessions and the independent audit pass against
an unmodified MIT phone resource model. Existing temporary transfers remain
supported; permanent ownership alone never grants current video/touch access.
Audio/microphone, factory priorities and physical acceptance
remain open.

The earlier [screen startup checkpoint](../integration-lab/STATUS-carplay-startup.md)
adds explicit screen resource policy and authenticated RECORD. Start state
commits at the final reply byte and never grants screen ownership by itself.
Seven RECORD and twelve profile ARM groups, sixteen affected regression suites,
three native USB sessions and the independent audit pass. Audio/microphone
routing, runtime Take/Untake, real MFi and physical compatibility remain open.

The earlier [normal page handoff](../integration-lab/STATUS-carplay-navigation.md) now
routes actual footer leave and Phone/CarPlay reopen through the native screen
mailbox. Seven navigation and ten core ARM groups, the existing UI/touch suites,
three native USB sessions and the independent audit pass. The CE heartbeat
remains fresh while screen requests wait for touch cancellation to drain.

The earlier [public screen request channel](../integration-lab/STATUS-carplay-screen-control.md)
connects local UI actions to typed native screen borrow/return requests through
a bounded CE mailbox. Request acknowledgment and authenticated ownership remain
separate. Its fixture replaces command marker files with the production named
mapping. The normal navigation checkpoint above now uses that channel.

Recent [screen focus](../integration-lab/STATUS-carplay-screen-focus.md),
[screen requests](../integration-lab/STATUS-carplay-screen-transfer.md),
[input mode](../integration-lab/STATUS-carplay-hid-mode.md) and
[USB touch](../integration-lab/STATUS-carplay-usb-main-touch.md) checkpoints
connect actual main-window input to paired event encryption and withdraw input
and video on ownership loss. The entries below describe earlier component work.
Startup policy, audio/microphone arbitration, real MFi, shipping installation
and physical iPhone/car acceptance remain open.

The earlier [main-window touch checkpoint](../integration-lab/STATUS-carplay-main-touch.md)
adds a bounded input worker tied to the displayed frame identity and viewport.
Native CE window tests verify drag/release, focus/capture cancellation, page
changes, stale geometry and a stalled-UI watchdog. Nine raw input messages and
all video pixels verify. Encrypted phone HID delivery is covered by the newer
USB touch checkpoint above.

The [live USB main-page checkpoint](../integration-lab/STATUS-carplay-usb-main-video.md)
now feeds the actual interface through native CE USB, pairing, timing/events,
ARM decoding and the frame writer. All 18 main-window captures across enrollment
and two trusted reconnects match independent pixels; unplug clears a held
nineteenth picture. This remains an explicit integration fixture. Shipping USB
startup, actual touchscreen/HID, audio, real MFi and physical acceptance remain open.

The [main CarPlay page](../integration-lab/STATUS-carplay-main-video.md) now
consumes decoded frames through a persistent worker and paints centered video
above the navigation icons. Its earlier original-ROM fixture checks frame
readback, page leave/reopen, withdrawal and shutdown. The live USB fixture
above now exercises this component with the paired receiver.

The [cross-process frame channel](../integration-lab/STATUS-carplay-frame-channel.md)
now transfers decoded RGB565 to a separate native CE viewer. Seven ARM groups
and an original-ROM run verify ownership/freshness, all six frame copies,
every pixel of a centered GDI viewport and cleanup. The main page above now
uses this channel; the live USB integration above also publishes it.

The [native USB video checkpoint](../integration-lab/STATUS-carplay-usb-h264.md)
combines the actual resident service/UI, paired control/timing/events and native
CE decoding/display across enrollment and two trusted reconnects. All 18
displayed frames and a nineteenth picture held at unplug match source pixels.
Protocol closure retires video windows; unplug clears decoder, GDI, socket and
USB ownership before the backend lease drops. Normal GMarket projection UI,
audio, real MFi and physical phone acceptance remain unfinished.

Earlier checkpoints below describe their scope at the time they were recorded.

The [initial-session checkpoint](../integration-lab/STATUS-carplay-initial-session.md)
composes encrypted session SETUP, timing UDP, separately encrypted event TCP and
screen setup. Twenty new ARM groups and a live original-ROM/Linux run pass
negotiation, timing synchronization, event/stream teardown and six video frames.
USB initial negotiation, event/HID application dispatch and native playback remain pending.

The [timing UDP owner checkpoint](../integration-lab/STATUS-carplay-timing-udp.md)
adds commit-gated, peer-bound timing traffic and per-session socket retirement.
Ten ARM groups and a live original-ROM CE/Linux UDP test pass two lifetimes,
request/reply exchange, invalid-peer rejection and shutdown with a blocked send.
Initial session SETUP binding and the event listener remain pending.

The [session timing clock checkpoint](../integration-lab/STATUS-carplay-timing.md)
adds the integer clock needed before screen negotiation. Nine ARM groups and
2,083 original-ROM CE results match an independent oracle, including delay
filtering, clock correction, expiry and rollover. UDP ownership, the event port
and initial encrypted session SETUP remain the next integration steps.

The [native USB screen checkpoint](../integration-lab/STATUS-carplay-usb-screen.md)
combines the resident service/UI, one enrollment and two trusted reconnects with
encrypted screen setup and 18 authenticated H.264 frames over CE USB/NCM/TCP.
The third unplug retires a still-active control connection and a borrowed seventh
frame. Independent PC decoding checks the recovered pixels. Actual MFi, initial
timing/events, native CE decoding/display and physical acceptance remain pending.

The [encrypted RTSP screen-setup checkpoint](../integration-lab/STATUS-carplay-screen-setup.md)
connects verified control, ID reservations and an actual screen listener. Ten
ARM groups and an original-ROM/Linux TCP run pass pairing, setup, real video,
replay rejection and teardown. The backend remains opt-in; production UI/USB
media, initial timing/events and native decoding/display remain unfinished.

The [validated screen-offer checkpoint](../integration-lab/STATUS-carplay-screen-offer.md)
adds bounded plist parsing and stream-ID reservations tied to verified control.
Ten ARM groups and an original-ROM pairing-to-screen-key/video test pass.
The newer setup checkpoint above covers the RTSP route and listener lifetime.

The [native TCP screen checkpoint](../integration-lab/STATUS-carplay-screen-tcp.md)
adds accepted-connection ownership, decoder backpressure and safe retirement.
Nine ARM groups and an original-ROM/real-Linux TCP run pass, including six exact
video frames and a fresh-key tamper/reset test. RTSP/key handoff, USB media,
native decoding/display and complete projection remain unfinished.

The [encrypted screen receiver checkpoint](../integration-lab/STATUS-carplay-screen-stream.md)
adds bounded native screen framing/key derivation/decryption. Eleven ARM groups
and original-ROM decryption of six real H.264 frames pass; host-decoded pixels
match the source. RTSP/TCP screen integration, native decoding/display and
complete projection remain unfinished.

The [standalone host/manual launcher checkpoint](../integration-lab/STATUS-carplay-host-launcher.md)
adds tested CE service/start/stop executables and a manual development ZIP.
[STARTUP.md](STARTUP.md) describes its default-disabled configuration and remaining
installation, authentication and media work. The newer
[standalone-service USB checkpoint](../integration-lab/STATUS-carplay-host-usb.md)
connects the actual service executable and its session-bound store configuration
to native USB enrollment and two trusted reconnects.

The [resident service foundation](../integration-lab/STATUS-carplay-resident-service.md)
adds a persistent policy/CE publisher worker and cross-process bus. ARM and
original-ROM UI/backend-process tests pass. The newer
[resident USB checkpoint](../integration-lab/STATUS-carplay-resident-usb.md)
passes pre-attachment touch Pair, real protocol enrollment and trusted reconnects
through the bus in the native USB lab. Production startup, actual accessory
authentication and media remain unfinished.

Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI)

This component translates portable parts of the public receiver to bounded C
for the headunit's actual CE ARM target. It is GPL-3.0-or-later; retain LICENSE,
NOTICE, attribution in documentation and appropriate legal notices when linking
or distributing it. The normal headunit app now links the public app-control
policy/client helpers, but does not yet link or start the USB/media receiver.
Its exported legal-notice string is available for the eventual About screen.

The [app pairing controls checkpoint](../integration-lab/STATUS-carplay-app-controls.md)
documents the 128-byte public mailbox, 60-second enrollment policy, rate budget,
ARM fault tests and native app/publisher proof. Receiver enrollment integration
in that earlier proof is a private fixture. The newer
[receiver policy checkpoint](../integration-lab/STATUS-carplay-receiver-policy.md)
connects permission to actual RTSP setup and native USB enrollment/reconnects.
The newer [combined app/USB checkpoint](../integration-lab/STATUS-carplay-app-usb.md)
passes actual touch-driven pairing and trusted reconnects with the app open.
Production startup, real accessory authentication and media remain unfinished.

The pinned upstream is f-io/LIVI commit
dc1a302909f754c86be7c3e56bf36871f6aa382b,
`native/crates/iap2-usbmux/src/ntb.rs`. The source and hashes are preserved under
`analysis/carplay-research/`. No upstream binary or authentication identity is
copied. This is a receiver implementation task, not an established CarPlay session.

`ntb.c` ports the USB network-transfer-block builder and parser. The builder
retains the original single-frame layout and512-byte boundary padding. The CE
parser also validates actual block/header/table lengths, all datagram extents,
nonoverlap, termination and bounded table chains. Malformed later tables reject
the whole block instead of leaking partially accepted frames. CRC-mode NDPs are
explicitly unsupported until their negotiation/implementation is added. There
is no allocation, OS import, Linux TAP/sysfs dependency or floating-point code.
The borrowed frame offsets require retaining the USB receive buffer until used.

Limits are32 datagrams/16 NDP tables per block and NTB16's65535-byte block
length, plus the optional zero padding byte. Oversized input fails explicitly;
it is not silently truncated. USB/NTB reassembly and negotiated alignment/MTU
limits belong in the upcoming transport adapter.

Remaining work includes CE USB configuration/claim/re-enumeration/bulk ownership,
NCM/IP attachment, iAP2 sessions, a valid accessory authentication provider,
video decoding, audio/microphone/touch routing and coupled iPhone testing. The
portable framing component alone does not enable native CarPlay.

`ce-config.c/.h` now implement CE's device-scoped enumeration preference for
configuration6, with a flushed recovery record and exact restoration. This is
the preference portion of the USB lifecycle; it does not change an active
configuration, install a driver or reset the phone. Actual original usbd.dll
selector code passes ARM fixture tests; the adapter passes native CE registry
tests. Loading original usbd.dll into that native probe fails with error193,
so that probe did not verify full native HCD enumeration. The later HCD lab
below now supplies separate enumeration evidence. See
`../integration-lab/STATUS-carplay-config.md` for scope and reproduction commands.

`ce-io.c/.h` add the real CE function-table adapter for owned bulk/control IO
and SET_INTERFACE. It copies the API table and all asynchronous buffers into a
fixed69,884-byte context, supports upstream's exposure request and packet-boundary
ZLP behavior, and retains all ownership after unresolved cancellation or closure.
Only successful, closed reads publish caller data. No partial-write retry occurs.
Tests chain the production NTB builder/parser through this transfer layer.

This is a transfer component, not the enclosing USB client driver. Its caller
must validate device identity, active native descriptors and pipe association,
own the whole device and pin the module/context until all work is retired. The
caller also supplies stop/join, reset/re-enumeration and disconnect notification
coordination before handles can be destroyed. The IO layer cannot make a freed
USBD handle safe, and its reaper must never be called after handle destruction.
Separate usbmux/NCM contexts require whole-device coordination in that owner.
Do not link it into an auto-claim driver until those boundaries are implemented.

Reproduce transfer tests with `tests/validate_ce_io.py`,
`tests/run_ce_io_native.py`, then `verify-io.py`. USB API calls use explicit
fixtures in both suites; only the second runs in the original CE loader/runtime.
Those fixture suites do not cover original-HCD enumeration or actual phones;
the later lab below supplies separate enumeration/control-transfer evidence.

Later native lab progress: original HCD enumeration and exposure **control IO**
now pass over an isolated MUSB endpoint-zero model, including controlled reset
and a second attach with native active configuration6. See
`../integration-lab/STATUS-carplay-hcd.md`. The earlier direct-usbd.dll load193
remains a separate probe limitation; it is bypassed by using the real HCD's
normal client-driver path. Original-HCD bulk, pending-transfer detach lifetime,
production backend integration and actual iPhone sessions remain open.

Bulk transport continuation: the isolated controller now models opt-in bulk
packet loopback and integrated HSDMA. Original CE HCD/USBD plus this production
IO adapter pass 12 known-length transfers from 1 to 4,096 bytes, three explicit
ZLP drains, empty timeout/no publication and recovery. These are synthetic-peer
tests. Large-capacity short reads expose an original HCD continuation defect;
an offline candidate fix passes 1,225 original-versus-patched ARM fragment cases.
The current two-span candidate also passes native CE cold boot with all 12
large-capacity short/ZLP reads by using per-packet RX DMA. It is a disposable
emulator ROM, not installed firmware. Physical throughput and the enclosing
production USB owner remain open. Current evidence and exact
commands: `../integration-lab/STATUS-carplay-hcd-short.md`.

The NCM USB control/data component is now implemented in `ncm.c/.h` and
`ce-ncm.c/.h`: negotiated sizes/alignment, NTB16 Ethernet framing and CE setup
with explicit stage/error handling. It passes 600 ARM wire-oracle layouts and
a native CE negotiation/12-frame loopback through the separate receive-fixed
ROM and synthetic NCM peer. Enclosing USB ownership, NCM notifications and
Ethernet/IP attachment remain open. Descriptor discovery is implemented below.
See `../integration-lab/STATUS-carplay-ncm.md`; USB readiness is not a CarPlay
or IP readiness claim. Run `tests/validate_ncm.py` and the lab `--ncm` mode.

NCM discovery is now implemented in `ncm-discovery.c/.h` and
`ce-ncm-discovery.c/.h`. It follows validated CDC unions, handles variable
interface/alternate/endpoint/configuration numbers and rejects ambiguity, then
compares the selected descriptors against the live original CE cache. The lab
uses its discovered plan rather than fixed NCM numbers, and passes native CE
discovery followed by negotiation/frame transfers. Whole-device ownership,
MAC retrieval, notifications and Ethernet/IP attachment remain open. Evidence:
`../integration-lab/STATUS-carplay-ncm-discovery.md`.

Reported-MAC retrieval and CDC link/speed notification state are implemented in
`ncm-link.c/.h` and `ce-ncm-mac.c/.h`. A dedicated CE interrupt IN context now
uses original table function30. Native CE reads the MAC, receives a fragmented
speed report, preserves link-up during notification silence, runs the data
tests with both pipe sets open, then receives link-down and closes cleanly.
Speeds are synthetic values, not hardware measurements. Whole-device ownership,
Ethernet/IP attachment and full phone sessions remain open. Evidence:
`../integration-lab/STATUS-carplay-ncm-link.md`.

`ce-net.c/.h` now implement the OS-facing NDIS4 Ethernet adapter. The original
CE stack binds TCP/IP, resolves ARP, exchanges UDP packets with a synthetic
Ethernet peer, receives link-down/up indications and exchanges UDP again after
recovery. Owned 16-frame queues separate NDIS packet lifetimes from the
USB worker. This standalone adapter proof isolates the OS-facing side; the
later USB integration is described below. An end-to-end phone IP or
CarPlay session remains open. Run `tests/validate_ce_net.py`,
`tests/run_ce_net_native.py` and `verify-net.py`. See
`../integration-lab/STATUS-carplay-net.md` for the ROM-specific ABI and evidence.

The next integration stage, `ce-net-ncm.c/.h`, connects the adapter queues to
negotiated NTB framing and owned USB IO. Native CE now passes ARP and 12 UDP
exchanges through the emulated USB peer, including multi-packet/boundary sizes,
CDC link-down/up recovery and ordered NDIS/USB shutdown. This uses lab static
IPv4; iPhone IPv6 link-local addressing and a phone session remain unverified.
See `../integration-lab/STATUS-carplay-ncm-ip.md`,
`tests/validate_ce_net_ncm.py` and the USB lab's `--ncm-ip` mode.

The original ROM rejects IPv6 sockets with error10047. `ip6.c/.h` now add an
independent IPv6/TCP/UDP receiver backend using unmodified BSD-licensed lwIP
2.2.1. It passes native CE interoperability with real Linux IPv6/TCP, including
EUI-64/DAD, six UDP exchanges, two TCP sessions (27,777 bytes total), bounded
queue/checksum tests and stop/restart cleanup. This does not enable ROM Winsock
IPv6, and its USB NCM integration is next. See
`../integration-lab/STATUS-carplay-ipv6.md`, `build-ip6.py`,
`tests/run_ip6_native.py`, `tests/validate_ip6.py` and `verify-ip6.py`.

`ce-ip6-net.c/.h` now connect that IPv6 backend to the production NCM queues.
The `--ncm-ip6` USB lab mode passes actual IPv6 neighbour discovery, six UDP
exchanges and two TCP sessions (27,777 bytes) against Linux through the emulated
controller and native CE USB stack. Actual CDC down/up notifications retire and
restart the backend, with ordered IPv6/USB cleanup. The 19-invariant ARM adapter
suite checks bounds/lifetime behavior separately. See
`../integration-lab/STATUS-carplay-usb-ipv6.md` and
`tests/validate_ce_ip6_net.py`. Actual iPhone discovery, iAP2/authentication,
media and production USB owner integration remain open.

`iap-link.c/.h` now port the pinned LIVI reliable iAP2 link engine: bounded
marker/SYN negotiation, checksums, ACK/EAK, sequence wrap, reordered/duplicate
delivery, retry timers and terminal cleanup. The ARM port matches1570 valid
Rust actions/768 exchanges and passes600 corruption cases plus queue/epoch
defenses. Native CE passes ten exact echoes against the unchanged Rust peer,
recovering a dropped handshake ACK and data packet with fragmented replies.
Its context is168,492 bytes with4096-byte frames and an eight-packet window.
This link proof uses a local byte bridge; vendor USB integration, control-session
messages and actual authentication remain open. See
`../integration-lab/STATUS-carplay-iap-link.md`, `tests/build_iap_peer.py`,
`tests/validate_iap_link.py`, `tests/run_iap_native.py` and `verify-iap.py`.


`ce-iap.c/.h` now connect that reliable iAP2 engine to production CE bulk IO.
The USB lab's `--iap` mode passes ten exact echoes (7,414 payload bytes) against
the unchanged Rust peer through register-level MUSB, original USBD and the
candidate HCD, including dropped ACK/data recovery and fragmented replies.
The adapter retains partially consumed input, stops after ambiguous IO without
transport replay, and clears borrowed references before owner-controlled USB
retirement. Its 16-invariant ARM fault/lifetime suite and native evidence are
in `../integration-lab/STATUS-carplay-iap-usb.md`.
Higher control messages, valid accessory authentication, production unexpected
unplug ownership and full CarPlay video/audio/touch remain open.


`csm.c/.h` and `csm-control.c/.h` now add bounded CSM framing, a wired USB-host
identification encoder and identification/authentication control state with
asynchronous provider jobs. They pass 512 Rust wire comparisons, 600 malformed
vectors, fragmented streams and 24 control/stream fault groups, including
native original-ROM execution. Native emitted messages also round-trip through
the unchanged Rust typed codec. Provider credentials/events are explicit
noncredential fixtures; no actual authentication is claimed. See
`../integration-lab/STATUS-carplay-csm.md` and `verify-csm.py`.
Connecting this control layer to the USB/iAP2 owner, implementing a valid provider
backend and CarPlay session/media support remain required.


`csm-iap.c/.h` now integrate that control layer with the reliable link. The
`--csm` USB lab mode passes native identification and certificate/challenge
fixture exchange through the emulated controller, with a split 6 KB certificate,
coalesced input, deliberate ACK/data loss and preserved non-control sessions.
The coordinator retains partial output across window backpressure, segments to
the negotiated size, commits only fully queued messages and retires matching
epochs on terminal failure. Its 16 ARM fault groups pass. See
`../integration-lab/STATUS-carplay-csm-usb.md` for reproduction and scope.
The fixture success is not real authentication; a valid provider backend,
production USB ownership and complete CarPlay session/media remain required.


`mfi-client.c/.h`, `mfi-ip6.c/.h` and `mfi-control.c/.h` now add the actual
nonblocking provider wire client, IPv6 transport and CSM job integration. Native
CE passes six TCP exchanges against the unchanged Rust mfid handler behind an
isolated Linux TCP proxy, including a6 KB certificate fixture, challenge replies,
remote failure without replay and two control/provider jobs. The client has
258 reference wire cases and16 ARM fault groups; the coordinator has another16.
See `../integration-lab/STATUS-carplay-mfi-provider.md` and `verify-mfi.py`.
No real credentials or actual accessory authentication were used. Combining this
backend with the USB owner and acceptance against a valid provider remain open,
alongside production unplug ownership and full CarPlay session/media support.

`receiver-control.c/.h` now combine the USB/control stack and TCP provider jobs
in one serialized owner. Native positive, provider-rejection and network-loss
modes pass; 17 ARM fault groups cover ordering, closed/failed state before IO,
epochs and retirement. See `../integration-lab/STATUS-carplay-combined-receiver.md`.
Provider Ethernet is a separate emulated channel. Actual credentials, production
USB ownership, shared USB NCM/provider handling and full CarPlay media/app
acceptance remain unfinished. The USB regression now contains thirteen modes.

The original USBD removal-order problem now has an exact-byte private ROM
candidate and native pending-read unplug evidence, including an actively polling
worker joined inside notification. Original ClosePipe also consumes its USBD
handle even when the HCD returns FALSE after unplug. See
`../integration-lab/STATUS-carplay-usbd-detach.md` and `verify-usbd-detach.py`.
`cp_ceio_quiesce` and `ce-usbd-detach.c/.h` now provide a distinct worker handoff
and guarded callback cleanup path. Seventeen IO ARM groups, six lifetime fault
groups and actual CE production-adapter unplug execution pass. Use
`tests/run_usbd_detach_regressions.py` for serial reproduction. The enclosing
production receiver module owner, reconnect and application integration remain
unfinished; an atomic cancellation flag alone is not safe removal ownership.

`ce-owner.c/.h` now implement reusable module/worker/device lifetime around that
adapter. Fourteen ARM fault groups pass, as does native stock-stack refusal.
The third native read failure was traced to an original HCD AbortQueue DMA leak.
A version-guarded private ROM patch now passes all three pending-read/unplug
cycles with the full DMA pool recovered each time. It has 180 original/candidate
ARM combinations and retains the original failure as a negative test. See
`../integration-lab/STATUS-carplay-owner.md`, `STATUS-carplay-hcd-abort.md` in that
folder and `verify-owner.py`. Full receiver/app and physical acceptance remain.

The production owner now runs the combined receiver in a private CE client DLL
for three complete USB/control/provider fixture epochs, each unplugged during a
pending read. All six provider TCP connections close, protocol references retire
before USB cleanup, and final module/mutex disposal passes. See
`../integration-lab/STATUS-carplay-receiver-owner.md` and
`verify-receiver-owner.py`. In-flight provider/partial-message unplug, shared USB
NCM, real credentials, full CarPlay media and normal-app integration remain open.

`session-wire.c/.h` now encode wired availability/start messages and decode
CarPlay availability, session metadata and transport notifications. The separate
ARMv4T test passes 326 typed reference byte comparisons and 279 malformed-frame
rejections. See `../integration-lab/STATUS-carplay-session-wire.md` and run
`tests/validate_session_wire.py`. This codec is not yet routed through the
receiver and does not establish a projection session or enable capabilities.

`session-control.c/.h` now provide the wired session readiness/output owner:
authenticated identification, positive phone offer, listener-scoped endpoint,
retained output, matching acceptance token and terminal revocation after lease.
Fourteen ARM flow groups pass with synthetic credentials through the production
authentication state machine. The newly retrieved pinned reference establishes
message direction. See `../integration-lab/STATUS-carplay-session-control.md`
and `tests/validate_session_control.py`. Reliable-link routing, OS listener,
native session proof and media integration remain unfinished.

`session-route.c/.h` now bind that controller into the optional `csm-iap`
route. The adapter preserves frame producer/token identity under fragmentation,
prioritizes base output when idle and retires session output on auth/link loss.
Eighteen ARM routing groups plus the existing sixteen adapter groups pass in
`tests/validate_session_route.py`; see
`../integration-lab/STATUS-carplay-session-route.md`. The route still needs an
actual USB-network listener and a fresh native CE/peer proof.

The IPv6 backend now has two bounded incoming TCP listeners sharing the existing
four connection slots. Native CE/Linux testing passes six connections, 56,220
bytes each way, busy rejection, half-close responses and listener re-arm across
two lifecycles. ARM pool checks cover 128 cycles. See
`../integration-lab/STATUS-carplay-listener.md` and `verify-listener.py`.
Joining this endpoint to the routed start request and USB-network lifecycle
remains the next integration step.

`session-listener.c/.h` now join the actual endpoint to the routed start request.
Three native CE USB epochs pass: the unchanged Rust schema independently decodes
each 98-byte start, Linux connects to its advertised endpoint and verifies a
513-byte echo, then pending-read unplug retires listener/protocol/USB ownership.
See `../integration-lab/STATUS-carplay-session-owner.md` and
`verify-session-owner.py`. Provider/projection Ethernet still uses a separate
TAP; real credentials, shared USB NCM, RTSP/media and app integration remain open.

The subsequent composite probe now carries both provider and advertised-endpoint
TCP over actual emulated USB NCM alongside iAP2, under one three-channel owner.
Three native reconnect epochs pass, including independent start decoding and
pending-read unplug cleanup. See
`../integration-lab/STATUS-carplay-composite-owner.md` and
`verify-composite-owner.py`. This supersedes the separate-Ethernet limitation
of the prior proof; real authentication, RTSP/media, failure-path promotion and
normal-app integration remain unfinished.

`rtsp.c/.h` now port bounded RTSP/HTTP request framing, owned stream assembly and
response generation. `tests/validate_rtsp.py` passes 360 comparisons against the
unchanged Rust reference, fragmented/pipelined input and malformed/boundary
checks. See `../integration-lab/STATUS-carplay-rtsp-wire.md`. Native endpoint
dispatch, receiver info, pairing, encrypted control and media remain unfinished.

`rtsp-ip6.c/.h` now own accepted TCP requests/responses with retained pipeline
input, exact completion tokens, bounded waits and retirement. Three native USB
epochs pass nine RTSP requests; responses match the unchanged Rust encoder,
including refusal of unpaired SETUP. See
`../integration-lab/STATUS-carplay-rtsp-owner.md` and `verify-rtsp-owner.py`.
The private OPTIONS/470 handler is not a full dispatcher; receiver info, pairing,
encrypted control and media still require implementation.

`bplist.c/.h` now encode bounded owner-built binary property lists without heap
allocation or target floating-point operations. Production ARM passes 389 exact
comparisons against unchanged Rust, including Unicode, nested dictionaries,
reference widths and exact size/depth limits. See
`../integration-lab/STATUS-carplay-bplist.md` and `tests/validate_bplist.py`.
Receiver-info capability policy/dispatch and untrusted plist decoding remain.

`receiver-info.c/.h` and `rtsp-unpaired.c/.h` now implement the control-only
identity/capability response and pre-pair dispatch. Three native shared-USB epochs
pass twelve requests, including exact reference-generated `/info` responses and
independent plist decoding. All unpaired SETUP requests remain unauthorized.
See `../integration-lab/STATUS-carplay-receiver-info.md` and
`verify-info-owner.py`. This closes the prior empty-body receiver-info dispatch
gap; query decoding, pairing/crypto, media backends and app promotion remain.

`tlv8.c/.h` now provide the bounded, heap-free pairing wire codec. Production ARM
matches 333 reference encodes and 336 reference decoded maps, with 305 truncated
inputs rejected and owned-buffer erasure checked. See
`../integration-lab/STATUS-carplay-tlv8.md` and `tests/validate_tlv8.py`.
This is the message codec only; pairing crypto/state, identity storage and
encrypted control remain the next dependencies.

`crypto.c/.h` now provide pinned Monocypher 4.0.3 pairing primitives, including
standard Ed25519, X25519, SHA-512/HMAC/HKDF and IETF ChaCha20-Poly1305. ARM
independent-reference checks and an original-ROM CE CPU probe pass, including
forgery rejection and erasure. See `../integration-lab/STATUS-carplay-crypto.md`,
`build-crypto.py`, `tests/validate_crypto.py` and `verify-crypto.py`.
Persistent identity, entropy integration, pairing protocol state and encrypted
control remain unfinished; primitive compatibility does not establish CarPlay.

`pair-verify.c/.h` now implement bounded verification state, M2/M4 output
ownership, trusted-controller lookup and key derivation. Eight independent phone
handshakes plus seven failure/lifecycle groups pass on production ARM. See
`../integration-lab/STATUS-carplay-pair-verify.md` and
`tests/validate_pair_verify.py`. RTSP upgrade, persistent identity, enrollment,
real entropy and native USB pairing remain required before phone acceptance.

`control-cipher.c/.h` now implement bounded authenticated record framing and a
one-time key transfer from committed pair verification. Fourteen ARM groups and
an original-ROM native pair/cipher probe pass against independent PC bytes.
See `../integration-lab/STATUS-carplay-control-cipher.md` and
`verify-control-cipher.py`. These CPU/file tests do not yet upgrade the RTSP
network connection or carry encrypted control over USB; that boundary and the
remaining enrollment, credential, media and app work are still required.

`control-channel.c/.h` and `control-channel-ip6.c/.h` now implement that RTSP/TCP
upgrade and owned stream policy. Three native shared-USB reconnects pass 21
requests, including actual pair verification and nine encrypted requests, with
independent Linux crypto and unchanged Rust wire/plist comparisons. See
`../integration-lab/STATUS-carplay-control-channel.md` and
`verify-channel-owner.py`. The prior CPU-only limitation is closed for the lab
USB path; real enrollment/credentials, media and normal-app/phone acceptance
remain unfinished.

`pair-store.c/.h` and `ce-pair-store.c/.h` add bounded accessory identity and
trusted-controller persistence with original-ROM file/RNG adapters. Seventeen
ARM test groups and native store reload, pair verification, revocation and
corruption-refusal checks pass. See
`../integration-lab/STATUS-carplay-pair-store.md` and `verify-pair-store.py`.
This backend still requires authenticated pair-setup enrollment, a private
production storage policy, target entropy/power-loss validation and normal-app/
USB integration; the database checksum does not protect against hostile edits.

`srp.c/.h` adds the bounded SRP-3072/SHA512 server needed for new-phone
enrollment. The unchanged pinned BearSSL i15 subset builds with no heap; eight
ARM groups and a native original-ROM exchange match independent Python proofs
and keys. See `../integration-lab/STATUS-carplay-srp.md` and `verify-srp.py`.
Pair-setup TLV M1–M6, durable enrollment and RTSP integration remain required;
the endpoint is not enabled by this arithmetic checkpoint.

`pair-setup.c/.h` now implements standard persistent M1–M6 enrollment around that
SRP backend. Twelve ARM groups and an original-ROM CE test prove independent
signed/encrypted messages, durable trust, store reload and subsequent pair
verification of the newly enrolled fixture phone. See
`../integration-lab/STATUS-carplay-pair-setup.md` and `verify-pair-setup.py`.
RTSP/USB and normal-app enrollment policy remain unintegrated; `/pair-setup`
is still disabled. MFi4/transient mode and physical phone acceptance are pending.

`control-channel.c` now supports explicit, once-per-connection standard
enrollment through `cp_channel_enroll` / `cp_channel_ip6_enroll`. Eleven ARM
groups exercise enrollment, durable trust, complete M6 queue ownership, pair
verification and encrypted info on one TCP connection; the updated receiver
also passes the prior three-reconnect native USB control regression. See
`../integration-lab/STATUS-carplay-enrollment-channel.md` and
`verify-enrollment-channel.py`. Enrollment remains disabled by default; enabling
it in the normal app and testing new enrollment through native USB are pending.

The native USB enrollment gap now passes in the private receiver lab: an unknown
fixture phone enrolls once into actual CE files, and two USB reconnects reload
that trusted key before pairing and encrypted control. The run verifies 24 RTSP
requests and nine encrypted requests with an independent live Linux phone peer.
See `../integration-lab/STATUS-carplay-native-enrollment.md` and
`verify-enrollment-owner.py`. Normal-app controls, target entropy/private storage,
MFi/media and physical phone acceptance remain unfinished.

`event-message.c/.h` and `event-service.c/.h` add bounded bidirectional
event commands and replies, including typed HID and night mode. Thirteen ARM
groups and an original-ROM TCP run pass independent AEAD, command plist,
out-of-order reply, pipelining, timeout and teardown checks while timing/video
remain active. See `../integration-lab/STATUS-carplay-event-service.md` and
`verify-event-service.py`. Native UI/HID advertisement, USB runtime integration
of this dispatcher, real accessory authentication and CE playback remain open.

The event dispatcher also passes the full resident service/UI USB test across
one enrollment and two trusted reconnects, including seven typed commands,
out-of-order replies and unplug with an unanswered command plus partial message
and video frame held. See `../integration-lab/STATUS-carplay-usb-event-service.md`
and `verify-usb-event-service.py`. This closes the USB dispatcher integration
step; native input routing, CE playback/audio and real-phone acceptance remain.

`hid-touch.c/.h` and `touch-input.c/.h` add explicit touch-device metadata,
integer viewport mapping, a bounded/coalescing pen queue and focus-loss release.
Eight ARM groups match unchanged Rust HID bytes. An original-ROM test routes
real CE window messages through this adapter into independently decrypted TCP
event reports while timing and video remain active. See
`../integration-lab/STATUS-carplay-touch-input.md` and `verify-touch-input.py`.
The normal projection UI and receiver display/HID capability wiring remain open.

`projection-input.c/.h` and `projection-input-owner.c/.h` provide the public
480-byte input mapping protocol for the separate UI and receiver processes.
They separate mutex-protected enqueue/snapshot/ack from backend work and retain
a release path through queue overflow, surface exit and stale input. Ten ARM
groups and a real CE named-mapping/window test exercise this path; normal
GMarket and actual cross-process integration remain pending. See
`../integration-lab/STATUS-carplay-projection-input.md` and
`verify-projection-input.py`.

`ce-projection-client.c/.h` adds the 64-byte native CE window-side input
client, nonblocking enqueue/cancellation/lease refresh and retryable cleanup.
Six ARM groups inject OS failures. The original-ROM cross-process test runs
separate UI and receiver executables, verifies graceful client close and
vanished-window lease release over the encrypted event channel, with video
and timing still active. See `../integration-lab/STATUS-carplay-projection-cross.md`
and `verify-projection-cross.py`. Normal GMarket/rendered-surface integration
and full CarPlay media/authentication acceptance remain open.

`h264-software.c/.h` adds a bounded plain-C ARM video decoder;
`yuv-rgb565.c/.h` and `ce-video-surface.c/.h` convert and display it on CE.
Six ARM groups match independent FFmpeg pixels and cover malformed input,
limits, pool exhaustion and borrowed-frame lifetime. Original-ROM standalone
and paired TCP tests now decode/display all six WVGA frames on CE, with exact
GDI readback. The paired run also keeps timing/events and separate-process
input active. See `../integration-lab/STATUS-carplay-h264-native.md`,
`verify-h264-video.py` and `verify-h264-session.py`. USB decoder and normal
projection UI integration, audio/MFi and physical acceptance remain open.

The native decoder also passes the complete resident USB test across three
connections, including protocol-close window retirement and unplug with a
borrowed decoded picture. See `verify-usb-h264.py` and
`../integration-lab/STATUS-carplay-usb-h264.md`.
