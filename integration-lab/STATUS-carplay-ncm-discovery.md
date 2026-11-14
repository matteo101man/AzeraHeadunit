# NCM descriptor discovery and native-cache agreement

Later continuation adds native reported-MAC reads and interrupt status while
preserving discovery/cache agreement and all frame tests. Current checkpoint
and host identity: `STATUS-carplay-ncm-link.md`. Its newer reports also pin the
shared IO interrupt-mode extension.

Current checkpoint passed: all six native regression modes reached their
expected terminal outcomes and `verify.py` passed the refreshed source/ROM/report
checks. Current NCM discovery run:
`analysis/prototypes/usb-startup/carplay-hcd-1794646418981410000`.
The original-ROM short-read failure was separately reproduced at
`carplay-hcd-1794646543054545200`; the candidate receive fix still passes.
Current index: `analysis/emulator-tools/carplay-usb/build/checkpoint.json`.

`carplay-ce/ncm-discovery.c/.h` now discover NCM functions from a complete USB
configuration descriptor rather than assuming adjacent/fixed interface numbers.
They validate bounded descriptor lengths and endpoint/interface counts, unique
interface alternates, zero alternates, the CDC header, one-control/one-data union,
Ethernet and NCM functional descriptors, protocol/version profile and endpoint
directions/types/sizes. The union determines which data interface belongs to a
control interface. Eligible alternatives or functions that are ambiguous require
explicit hints; they are never selected by descriptor order. Shared union slaves
and endpoint collisions with active zero alternates are refused.

The output copies control/data/alternate numbers, capability bits, Ethernet frame
limit, MAC string index and notification/bulk descriptors. A missing optional
notification endpoint remains absent. Data does not borrow the configuration
buffer. Input and output are separate owned objects. All metadata clears on
failure. The parser bounds configurations to4096 bytes and64 alternate records,
NCM versions1.0/1.1, protocols0/1, one union slave and USB2 bulk packet sizes.
Other profiles return failure rather than an inferred endpoint association.

`carplay-ce/ce-ncm-discovery.c/.h` connect this to the bound original CE APIs:

1. Validate the exact device identity and active native configuration.
2. Read at most8 configuration headers, checking unique configuration values.
3. Read only the full descriptor whose value matches the active configuration.
   A configuration value is not treated as a zero-based descriptor index.
4. Reject a changed/short/full descriptor or unsupported selected length.
5. Discover the selected NCM function and recheck device identity/configuration.
6. Cross-check data/bulk descriptors through the existing native cache extractor,
   and control/notification descriptors through original FindInterface/cache.
7. Publish copied metadata and endpoint descriptors only after complete agreement.

No configuration/alternate write occurs during discovery. IO/retained failure
codes and a request count remain diagnostic; partial discovery does not escape.
The caller still owns/serializes the entire live device and module, and must
coordinate unplug before cache/USB handles can be destroyed. This component is
not a complete USB client owner and does not solve pending-transfer detach.

`carplay-ce/tests/validate_ncm_discovery.py` executes the production parser,
wrapper and native cache extractor as ARM with explicit original-CE ABI and
USB API fixtures. It passes:

- 300 randomized interface/configuration numbers, interface/endpoint orders and
  addresses, alternates, protocols, capabilities and Ethernet limits.
- Explicit multi-function/alternate selection and ambiguity refusal.
- Every prefix truncation, duplicate/missing/malformed descriptors, shared union
  slaves, active endpoint collisions, the64-record boundary and600 mutations.
- Header-only scanning, exact selected-body read, changed identity/configuration,
  mismatched native control/notify/bulk descriptors, short/changed/oversized
  replies, IO failures and retained transfers, without partial metadata.

ARM report: `carplay-ce/build/ncm-discovery-tests/validation.json`.

First native terminal pass:
`analysis/prototypes/usb-startup/carplay-hcd-1794646213981319600/validation.json`.
The lab's hardcoded NCM plan and endpoint selection have been removed. The lab
still attaches only to its explicitly synthetic device identity. Its worker now
uses the production discovery output to construct the NCM plan and open pipes.
The wire trace shows six header reads and the selected139-byte body after native
configuration6 activation. Discovery independently reports descriptor index5,
value6,7 control requests and verified native-cache agreement, deriving
control2/data3/alt1/capabilities0x11/frame1514/MAC-string4/notify87/IN86/OUT05.
The same run then negotiates NCM and passes all12 NTB16 frame roundtrips, timeout,
recovery, handle closure and registry/disconnect cleanup. No private/post-connect
exceptions or fatal errors occurred. The original firmware and normal hosts/UI
are unchanged; the separate receive-fixed ROM is used only for that emulator
test. MAC string contents, notifications, Ethernet/IP attachment and an actual
iPhone/CarPlay session are not established by this result.

Reproduce:

```
python carplay-ce/tests/validate_ncm_discovery.py
python analysis/emulator-tools/carplay-usb/run_native.py --ncm
python analysis/emulator-tools/carplay-usb/run_regressions.py
```

The last command refreshes all six native modes and verifies source/ROM/report
hashes, the descriptor-read order, native discovery metadata, NCM transfers and
the expected original short-read failure. Its terminal result is the current
checkpoint, indexed at `analysis/emulator-tools/carplay-usb/build/checkpoint.json`.

Primary field definitions used as wire references, without copying Linux code:
https://github.com/torvalds/linux/blob/v6.12/include/uapi/linux/usb/cdc.h
The pinned LIVI source and licensing context are in
`analysis/carplay-research/livi-sources.json` and `carplay-ce/NOTICE`.

Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI).
Keep LICENSE/NOTICE and the attribution when integrating the receiver.
