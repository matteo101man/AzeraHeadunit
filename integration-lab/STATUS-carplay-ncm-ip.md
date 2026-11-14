# CE network traffic over USB NCM

Current seven-mode regression and combined verifier pass. Native IP run:
`analysis/prototypes/usb-startup/carplay-hcd-1794650563316445200`.
The original-HCD short-read failure remains reproduced at
`carplay-hcd-1794650712398588600`. Private USB host SHA256:
`2397969e1d3f618c6dbab343cf844ee2bb6ef3b4346bb032e167293ac0ed4427`.
The last comparison leaves the private host on original ROM bytes.

`carplay-ce/ce-net-ncm.c/.h` connect the NDIS4 Ethernet adapter's bounded mailbox
to negotiated NCM framing and owned CE USB transfers. Real CE Winsock/TCP/IP
traffic now crosses the original USBD and receive-fixed HCD into the isolated
register-level MUSB peer, then returns through the same path. This extends the
earlier independent adapter and NCM loopback tests into one native path.

The private test performs ARP and two sets of six UDP exchanges, with payloads
17, 440, 441, 952, 1000 and 1472 bytes. The 440/952-byte cases make complete NTBs
land on 512/1024-byte boundaries and exercise a separate padding-byte packet;
the larger cases span multiple USB packets. Every returned payload and remote
socket address is checked. No guest-side ARP/UDP responder runs in this mode.
The peer replies only in the host USB model.

Between sets, the host sends actual CDC NETWORK_CONNECTION down/up reports.
The production notification parser, bridge online flag and original NDIS media
indications carry that change to TCP/IP. After recovery, every payload succeeds
again. Cleanup deregisters the NDIS adapter and joins its worker, stops the USB
bridge, closes both bulk and interrupt contexts with no pending handles, then
disconnects the emulated device and restores the private USB registry state.

## Bounds and failure behavior

The bridge owns complete transmit/receive NTB storage. Received multi-datagram
NTBs remain intact while a full 16-slot mailbox drains; borrowed datagram
offsets never outlive that storage. Successfully copied datagrams advance once.
TX errors are not automatically retried because transfer completion can be
ambiguous. Normal empty-read timeouts preserve established link status.

Epoch mismatches and abandoned locks stop transport work. Link loss retires
queued frames and pending received datagrams so they cannot be replayed after
recovery. Failed attachment does not switch off an already active adapter's
mailbox. Invalid negotiated layouts fail before opening shared objects. The
current adapter requires a 1514-byte Ethernet frame limit / 1500-byte IP MTU;
other negotiated maximum frame sizes are explicitly refused.

The 18-invariant ARM suite tests these paths using explicit CE/USB API fixtures,
including 32 frames in one NTB across the 16-slot receive queue. The independent
host model suite passes 4135 checks and includes fragmented network transfers.
The seven-mode native regression suite retains enumeration, exposure/reset,
known-length bulk, candidate short-read fix, NCM framing/notifications, this IP
path, and the expected original-HCD short-read failure.

## Reproduction

```
python carplay-ce/tests/validate_ce_net_ncm.py
python analysis/emulator-tools/carplay-usb/test_model.py
python analysis/emulator-tools/build-carplay-usb-host.py
python analysis/emulator-tools/carplay-usb/run_regressions.py
```

For only this native integration mode:

```
python analysis/emulator-tools/carplay-usb/run_native.py --ncm-ip
```

The current hash-pinned proof is
`analysis/emulator-tools/carplay-usb/build/native-ncm-ip-validation.json`;
the combined regression gate is `build/checkpoint.json` in that same lab.
The first run completed network work but the host waited until its deadline
because the runner expected the wrong completion text. That failed run is kept;
the corrected runner uses the probe's actual completion marker.

## Remaining receiver work

The peer is synthetic and the lab uses private static IPv4 addresses. This
proves transport integration, not iPhone network configuration or CarPlay.
The pinned LIVI Linux NCM backend configures IPv6 link-local addressing with
EUI-64. CE IPv6 capability/binding, corresponding link-local discovery and actual
phone addressing must be verified next; IPv4 UDP proof cannot substitute for
them. See `analysis/carplay-research/livi/native/crates/iap2-usbmux/src/ncm/linux.rs`
and `src/ether.rs` for the upstream path.

The receive-fixed ROM is only a disposable emulator copy; the original ROM and
all five other emulator hosts are preserved. No physical phone, headunit or
ESP32 was accessed. Unexpected unplug with pending transfers, the enclosing
production USB owner, iAP2, valid accessory authentication, media decoding,
audio/touch routing and full app integration remain incomplete.

Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI).
Receiver components are GPL-3.0-or-later; retain LICENSE and NOTICE.
