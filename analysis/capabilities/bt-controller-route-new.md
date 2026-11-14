# Bluetooth controller route: receiver and acknowledgement

Original ARM images inspected read only. UComH_New.exe SHA256 `095aab6b9489ad367dc5ce612396f54862954aff3426f156c3e0c144faa6443e`; HGaPcomH.exe `8ce3f5f891eb45665ac440cd0dd0b2a6956e4b2e363327498e2f669add14bc59`; LibComm.dll `1a5eeb3b5b3c444f9f30a86855094d48d1214d6857e09166729fa60b75ef325f`.

## Positive source-state evidence

Incoming E0/function14 (power/source notification) is dispatched by btNeoP 0x7BCA8 to 0x7B344. That handler checks packet byte3 against C9 at 0x7B3B0. On a C9 notification it stores 1 in the main controller's +0x2408 field, calls 0x7970C, and eventually 0x78B04. The latter constructs **E0 02 04 C9**.

UComH's application dispatch table at 0x44768 is initialized at 0x39744, not a static populated pointer table. Function04 points to 0x1CCD0. This requires a four-byte packet, stores packet byte3 into +0x13C, updates LCD state through 0x1C840, and forwards the unchanged packet through 0x1A214 to the MICOM WriteFile handle at +0x500. Thus E0/04/C9 is a factory acknowledgement of a preceding hardware source notification; using it as an initiating selector would reverse the observed order.

LibSystem 0x10302C processes incoming power/source state and calls device-start mapping at 0x102F5C. Bluetooth C9 maps to mode/authority 0x20. At 0x103140 and 0x10320C it specifically skips its own generic E0/04 acknowledgement for C9; btNeo supplies that acknowledgement. Other sources emit E0/04/source through lCommSendData. This cross-image agreement is stronger evidence of a genuine source transition than a local authority setter or display label.

An end-to-end success criterion therefore includes an actual controller notification **E0 02 14 C9**, factory acknowledgement **E0 02 04 C9**, and resulting Bluetooth authority/stream state. The available emulator peer fabricates E0/14/71 radio state and supplies no real Bluetooth audio path, so fabricated C9 notifications cannot prove physical audio routing.

## Request receiver comparison

HGaPcomH 0x126EC receives WM_COPYDATA (window handler 0x1198C ->0x11A6C). For **C9 01 01**, comparisons at 0x12788..0x12794 route to 0x12AF8, which sets direction argument r3=1 and calls 0x120F4. That sends the unchanged bytes to its UComH window (+8). By contrast C9/function50 and52 take 0x12860 ->0x12BA8 (r3=0), sending to btNeo (+0x14). Those transport commands cannot be substituted for source selection.

UComH process parser 0x21C0C reads device and function from bytes0 and2. C9/functions07,1E,47,5E have special handling at 0x220F4..0x221CC. C9/function01 has no special handler and reaches 0x22298 ->0x1A214, forwarding to MICOM. This proves **C9 01 01 is transportable to the controller**.

Parallel sender tracing subsequently located btNeo's original builder0x77EB8. Independently inspected 0x77EE8..0x77F00 writes C9,01,01, computes strlen and records length at+0x228. It submits through controller+0x2CD0 using0x90D3C. This supersedes the earlier absence of a known factory sender. The sender investigation owns its virtual-caller mapping; the execution proof in `analysis/prototypes/bt-route-proof` owns original-ARM packet forwarding validation. Receiver semantics alone still do not emulate the MICOM amplifier or phone's actual audio.

LibComm's regular send implementation 0x101008 formats device, payload-plus-function length, function and payload then sends WM_COPYDATA to UComH; its separate implementation 0x1011BC selects PComh for device42 orC9. Both are message transport, not validation of source semantics.

## Ruled out display and lifecycle candidates

* D4/function81 dispatches UComH 0x1F05C. Payloadbyte4=4 maps to deviceC9 and calls 0x1D780. That constructs E0 02 1B 04 and broadcasts to application windows. The function does not write a source selector to MICOM. It changes display ownership.
* E0/function01/C9 dispatches 0x1C0A8 and clears an accessory-off acknowledgement bitmap at +0x508 using a device table at0x3D550. Incoming E0/function11 at0x1E394 initializes that bitmap and broadcasts shutdown. It is not a source-start request or readiness command.
* E0/function03 uses0x1C110, clears readiness bitmap+0x50A, and sends E0 01 03 to MICOM only after required applications acknowledge readiness. Keep it separate from E0/function01.
* E0/function0B acknowledgement reaches0x1F9E8, modifies display/submode bytes and ultimately forwards at0x1FED8..0x1FEE4. Its Bluetooth transitions include call/UI gates; they do not establish a radio-to-A2DP selector.

## MICOM firmware availability

UComH's updater probes `\\DiskB\\micom_sw.bin`, `\\DiskB\\micom_ep.bin` at0x1A118 and keyboard images at0x1A1AC. Workspace file inventory has none of these exact images. The Windows CE `omap2430_micommgr_cdp.dll` is the communications driver, not the controller firmware executing the source selector. Its UART framing and acknowledgement cannot substitute for MICOM command semantics.

Reproduce original address slices with `python analysis/capabilities/trace_bt_route.py <image> slice <start> <end>`. No controller commands were sent to a car and no app edits were made during this trace.
