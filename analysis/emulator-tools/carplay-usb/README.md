# Isolated CE USB enumeration lab

This adds a register-level MUSB endpoint-zero model to a separate CERF source
copy and executable. The original guest ROM, existing emulator executables,
normal headunit app and sealed package are preserved. The peer uses a synthetic
Apple VID/PID/release and serial, four captured baseline configurations, and a
clearly synthetic configuration6 with an NCM function. No phone identity or
accessory authentication keys are included. Bulk traffic STALLs by default.
The explicit `--bulk`, `--bulk-exact` and `--bulk-short-fix` modes enable a
synthetic packet loopback with integrated HSDMA and separate IRQ93. Only the
last boots a disposable candidate ROM with two receive instruction fixes.
None implements CarPlay traffic.
`--ncm` uses the candidate ROM, NCM class setup and NTB16 Ethernet-frame
loopback through the NCM data endpoints. It does not create an IP interface.
Details: `../../../integration-lab/STATUS-carplay-ncm.md`.
NCM setup now derives its plan from the production descriptor reader/union
parser and checks it against the live native cache. It uses no fixed NCM
interface, alternate or endpoint numbers. Discovery evidence:
`../../../integration-lab/STATUS-carplay-ncm-discovery.md`.
NCM mode also reads the reported MAC and uses an original-CE interrupt context
for link/speed reports, including a split speed payload and an idle timeout.
The private peer's link-down event is triggered by emulator command6 after the
data test; no such vendor request is added to the production receiver. Reported
speeds are synthetic, not measured throughput. Current evidence:
`../../../integration-lab/STATUS-carplay-ncm-link.md`.
Short-read and DMA limitations are recorded in
`../../../integration-lab/STATUS-carplay-hcd-short.md`.

The private CE DLL is an attach observer and controlled exposure/reset probe,
not the production CarPlay USB owner. It never installs on startup, requires an
emulator-only marker, and is registered only under PID12AF/release7FFE by the lab
app. The reset case retains one self-DLL reference until emulator shutdown,
retires the transfer context before reset and makes no further USB calls using
that old context. Unexpected unplug during a pending transfer is still open.

The original HCD/USBD reads the model's FIFO/CSR/interrupt registers, enumerates
the descriptors, selects the configuration and calls USBDeviceAttach. The lab
driver receives the original function table; its exposure request uses the real
`carplay-ce/ce-io.c` adapter, not a replacement USB API table. Native results and
wire logs distinguish this from the earlier function-table fixture tests.

Commands, from the workspace root:

1. `python analysis/emulator-tools/carplay-usb/prepare_descriptors.py`
2. `python analysis/emulator-tools/carplay-usb/test_model.py`
3. `python analysis/emulator-tools/build-carplay-usb-host.py`
4. `python analysis/emulator-tools/carplay-usb/run_native.py`
5. `python analysis/emulator-tools/carplay-usb/run_native.py --expose-reset`
6. `python carplay-ce/tests/validate_hcd_short_fix.py`
7. `python analysis/emulator-tools/carplay-usb/run_regressions.py`

Bulk diagnostics: `run_native.py --bulk` uses a large receive capacity and
currently fails on the original HCD's nonempty short-packet continuation.
`run_native.py --bulk-exact` requests known lengths and separately drains
boundary ZLPs. A pass there must not be presented as a fix for arbitrary short
reads. The current `verify.py` gate checks refreshed enumeration, exposure/reset,
known-length bulk, the explicitly failing original short-read diagnostic, and
the separate ARM fix-fragment and patched-ROM native evidence. Run all modes
with `run_regressions.py`, which calls the final verifier;
`--bulk` must exit1 for the recorded original-driver defect. All reports must
match current pinned sources. The candidate must pass those same 12 payloads
using the large receive capacity and natural short/ZLP termination. A green
checkpoint still does not establish CarPlay or physical-device acceptance.

Native runners serialize with other CE tests and refuse a live CERF host. Never
rebuild their pinned inputs during a run. Register-level model snapshots are
explicitly unsupported. The control-file environment variable is scoped to the
runner; no broad USB passthrough or physical device access is enabled.

Register references:

- [TI OMAP3530 documentation](https://www.ti.com/product/OMAP3530)
- [Linux v6.12 MUSB register definitions](https://github.com/torvalds/linux/blob/v6.12/drivers/usb/musb/musb_regs.h)
- [TI IRQ92 wiring](https://git.ti.com/cgit/ti-linux-kernel/ti-linux-kernel-next/tree/arch/arm/mach-omap2/omap_hwmod_3xxx_data.c?h=ti-linux-5.10.y-next-20220818)

The emulator/model additions use MIT licensing with CERF's existing LICENSE
retained in the isolated source. The CE probe executables combine GPL receiver
components; retain `carplay-ce/LICENSE` and `carplay-ce/NOTICE` when distributing
them. Their source and completion output retain attribution:

Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI)

The `--ncm-ip` mode now connects the production NDIS adapter and NCM bridge to a
synthetic ARP/UDP peer in the USB model. Real CE sockets exchange six payload
sizes before and after CDC link-down/up. The seven-mode regression suite also
checks the earlier modes and expected original-driver short-read failure.
Run `carplay-ce/tests/validate_ce_net_ncm.py` before the regression gate.
See `integration-lab/STATUS-carplay-ncm-ip.md` for exact scope and limitations.

This does not establish iPhone network configuration, native CarPlay, iAP2,
authentication, media or physical iPhone/car acceptance.

The additional `--ncm-ip6` mode forwards NCM Ethernet frames through the isolated
controller to a real Linux IPv6 TAP peer. The production CE IPv6 backend passes
DAD/neighbour discovery, six UDP echoes and two TCP sessions across actual CDC
down/up notifications. Run `carplay-ce/tests/validate_ce_ip6_net.py` before the
eight-mode regression gate. See `integration-lab/STATUS-carplay-usb-ipv6.md`.
The Linux namespace has no outside interface or route; its TAP is retired on
completion. Host file forwarding exists only in this explicitly selected mode.


The `--iap` mode now forwards raw vendor-bulk packets through the emulated
controller to the unchanged pinned Rust iAP2 engine. The guest uses production
`ce-iap` and `ce-io`, original USBD and the candidate receive-fixed HCD.
Ten exact echoes totaling 7,414 payload bytes cover three session types,
fragmentation and recovery after deliberate ACK/data loss. The nine-mode
regression includes this mode and retains the expected original short-read
failure. Run `carplay-ce/tests/validate_ce_iap.py` before the gate.
See `integration-lab/STATUS-carplay-iap-usb.md` for limits: link semantics are
implemented, while control messages, valid authentication, production unexpected
unplug ownership, and full CarPlay media/touch remain unfinished.


`--csm` adds full control-message interoperability over that USB link against
unchanged Rust CSM/link engines. The explicit provider fixture uses a split 6 KB
certificate and 128-byte challenge/response. Other session IDs, including an
empty event, are preserved. Run `carplay-ce/tests/build_csm_usb_peer.py` and
`carplay-ce/tests/validate_csm_iap.py` before the ten-mode regression gate.
See `integration-lab/STATUS-carplay-csm-usb.md`; fixture success is not actual
phone authentication or a complete CarPlay media session.

The `--receiver`, `--receiver-provider-fail` and `--receiver-network-fail` modes
run actual TCP provider jobs alongside native USB/control handling under the
production receiver coordinator. Failure modes verify cleanup without false
success or request replay. Run the 17-group receiver ARM suite before the
thirteen-mode regression gate. Exact scope and remaining work are in
`integration-lab/STATUS-carplay-combined-receiver.md`.
