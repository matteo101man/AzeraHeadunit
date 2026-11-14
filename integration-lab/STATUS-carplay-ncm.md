# CE NCM negotiation and native NTB16 data path

Latest continuation: reported-MAC retrieval and dedicated interrupt notification
reads now pass native CE alongside the NCM data path. Link-up, fragmented speed,
an idle timeout that preserves status, later link-down and dual-context closure
are covered. Current details: `STATUS-carplay-ncm-link.md`. Earlier MAC/notification
gaps below describe previous checkpoints.

Later continuation: NCM interface/endpoint selection now uses production
descriptor discovery and native-cache agreement. The hardcoded NCM plan in the
lab has been removed. The new component passes300 renumbered/reordered ARM
layouts,600 mutations and native CE descriptor reads followed by all12 frame
transfers. Current details: `STATUS-carplay-ncm-discovery.md`. The older fixture
plan/discovery limitation described below is historical.

Current checkpoint passed: the six-mode `run_regressions.py` completed with
exit0 and the final source/ROM/report verifier passed. Current NCM native run:
`analysis/prototypes/usb-startup/carplay-hcd-1794645299296824900`.
All reports are indexed in
`analysis/emulator-tools/carplay-usb/build/checkpoint.json`.
Isolated USB host SHA256:
`aff579d235abe22c4c66252ff639797b9a7a245967c76c1dcbcc81ad0496e739`.
The last regression boots the original ROM again, leaving the disposable host
on original bytes after the candidate experiment.

`carplay-ce/ncm.c/.h` implement bounded GET_NTB_PARAMETERS parsing, negotiated
single-frame NTB16 construction and complete received-block validation. They
honor NDP alignment, payload divisors/remainders and the 14-byte Ethernet header
before the aligned IP payload. The old fixed-offset portable NTB codec remains
available and unchanged. Received views borrow owned input buffers; no partial
datagrams are published after malformed input, size or alignment refusal.

RX prefers 16KiB, growing to the owned 32KiB buffer only when the negotiated
layout requires it; TX caps at 32KiB. Both maxima also respect the peer's limits.
The descriptor's maximum Ethernet segment must fit. Unsupported NTB32-only
peers, CRC-mode blocks and malformed/too-small parameters are refused rather
than guessed. A single-frame sender respects all positive maximum-datagram
counts; zero is accepted as the pre-erratum unspecified value. At a 512-byte
boundary, upstream-compatible one-byte padding is used when it fits; an exact
capacity can emit the unpadded block, leaving USB ZLP handling to the IO adapter.

`carplay-ce/ce-ncm.c/.h` translate setup to the owned CE USB adapter:

1. Put the validated data interface in alternate0.
2. Read/validate the complete 28-byte NTB parameters.
3. Disable CRC if the functional descriptor advertises that capability.
4. Select NTB16 if the peer also advertises NTB32.
5. Send the selected little-endian input size using the NCM1.0 four-byte form.
6. Activate the selected nonzero data alternate.
7. Set the Ethernet packet filter if the descriptor supports it.

Only complete success publishes parameters/readiness. Any failure stops at its
recorded stage without retrying a write or rolling back ambiguous device state.
The caller must retire/recover the device before a fresh attempt. `ready` means
USB negotiation completed; it does not mean IP, link notifications or CarPlay.
The production caller must own all interfaces, serialize calls, pin objects and
coordinate unplug. Descriptor and union validation are now supplied by the
separate discovery component described above; the setup component itself does
not acquire a whole-device owner.

ARM proof: `carplay-ce/tests/validate_ncm.py` compiles the production C for ARM,
with warnings treated as errors, and compares 600 negotiated wire layouts
(625,353 bytes) to an independent Python oracle. It covers exact-capacity and
padding behavior, sequence wrap, malformed/unsupported parameters and blocks,
alignment/size/overlap refusal, zero publication, optional capabilities, all
seven setup failure positions, retained IO errors, invalid plans/timeouts and
one-shot retry refusal. USB control APIs are explicit fixtures in this suite.
Report: `carplay-ce/build/ncm-tests/validation.json`.

Native proof: first terminal pass
`analysis/prototypes/usb-startup/carplay-hcd-1794645206379365700/validation.json`.
The private controller exposes the synthetic configuration6 NCM function with
capabilities0x11, control interface2 and data interface3/alt1, IN86/OUT05.
The lab checks the actual native cache/class/endpoints, using the known pinned
fixture's functional descriptors and plan; this is not general phone discovery.
The real CE HCD/USBD performs all class/alternate transfers, including the OUT
data stage and status-stage commit of input size16384. The new production
builder/parser and IO adapter roundtrip 12 Ethernet lengths (14..1514 bytes),
including a 512-byte NTB boundary, exact frame/sequence/byte comparisons,
untouched receive tails, an empty timeout and a subsequent 17-byte frame.
Pipes close, native disconnect is observed and registry changes are restored.
There are no replacement USB API callbacks in this native proof, no guest
exceptions/fatal errors and no changes to the original firmware source or normal
app/host executables. It uses the separate two-span receive-fix candidate ROM.

The synthetic controller supports EP0 OUT data and commits settings only after
the status stage. NCM data endpoints remain unavailable until setup completes.
The stand-alone model now passes 1,218 checks, including NCM setup/data routing,
reset state, malformed input-size refusal and the earlier DMA/endpoint cases.
An actual IP stack, Ethernet interface, NCM link/speed notifications, iAP2,
authentication, AirPlay, media routing and physical acceptance remain open.

Reproduce after building the isolated USB host:

```
python carplay-ce/tests/validate_ncm.py
python analysis/emulator-tools/carplay-usb/run_native.py --ncm
python analysis/emulator-tools/carplay-usb/run_regressions.py
```

The last command serializes NCM, candidate raw bulk, original enumeration/reset,
original exact-length bulk and the expected original short-read failure, then
verifies current source/ROM/report hashes. Its terminal result, rather than an
old green report, establishes the current checkpoint.

Primary protocol/implementation references (wire facts, no Linux code copied):

- Pinned LIVI `native/crates/iap2-usbmux/src/ncm/mod.rs`, source manifest
  `analysis/carplay-research/livi-sources.json`:
  https://github.com/f-io/LIVI
- USB-IF NCM1.0 document library:
  https://www.usb.org/documents?category%5B%5D=49&items_per_page=200&search=
  (direct ZIP retrieval returned403 here).
- Linux v6.12 CDC NCM capability-gated initialization and Ethernet payload
  remainder adjustment:
  https://github.com/torvalds/linux/blob/v6.12/drivers/net/usb/cdc_ncm.c

Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI).
Keep `carplay-ce/LICENSE` and `NOTICE`; normal-app integration must retain that
attribution in its legal/About UI. No native CarPlay session is claimed.
