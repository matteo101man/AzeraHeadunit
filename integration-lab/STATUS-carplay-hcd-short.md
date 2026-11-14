# CE short-packet fix and native emulator acceptance

The later NCM continuation adds a sixth native regression mode and refreshes all
proofs against the current 1,218-check controller model. It passes without
changing this two-span firmware candidate. Current index and host identity:
`STATUS-carplay-ncm.md` and `carplay-usb/build/checkpoint.json`.

Current checkpoint passed: `run_regressions.py` exited0 after all five modes
reached their expected terminal results and the final source/ROM/report verifier
passed. Current candidate run: `carplay-hcd-1794644179276020100`; unchanged-ROM
failure comparison: `carplay-hcd-1794644266500801200`. Both use the same controller
model, production IO adapter and large-capacity receive test. Indexed proof:
`analysis/emulator-tools/carplay-usb/build/checkpoint.json`.

The receive fix now passes a native CE cold boot with the production IO adapter:
all 12 payload sizes (1..4,096 bytes) arrive correctly into a 32,768-byte-capacity
read, including natural short/ZLP termination, unchanged caller-buffer tails,
an empty timeout that publishes nothing, a subsequent 17-byte recovery transfer,
closed handles and disconnect/registry cleanup. First passing patched-ROM run:
`analysis/prototypes/usb-startup/carplay-hcd-1794644073661146100/validation.json`.
There were no post-connect guest exceptions or fatal errors. This is a synthetic
USB peer and a disposable candidate ROM, not physical iPhone/car acceptance or
a CarPlay session. The original ROM, original HCD file and normal UI are intact.

The candidate changes two existing instruction spans (40 + 4 bytes), with no
extra section or allocation. The first accounts for the packet and continues
only when a full packet was received AND the requested buffer still has space.
The second forces RX DMA mode0 per packet, so CE observes every packet's actual
size. TX DMA is unchanged. This also avoids the original mode1 short-accounting
path; it does not claim that mode1 is repaired. Hardware throughput must be
measured before choosing the final performance policy.

Current candidate PE SHA256:
`9cd3d1bddca10d99959ff7d72faec4ff662ab98225c6af66707aba08f83e0c8e`.
Private emulator ROM SHA256:
`23bfd90faf6c03d5b6c439dbf4fc8037d5d571c70a65b4612e96a022d0ac809e`.
The builder pins the source HCD and ROM, matches unique surrounding instructions,
and verifies that ROM differences stay within those two spans. Outputs are under
`carplay-ce/build/hcd-short-fix/`; none is a vehicle installer or normal package.

Current commands:

```
python carplay-ce/tests/validate_hcd_short_fix.py
python analysis/emulator-tools/carplay-usb/run_regressions.py
```

The ARM suite checks 1,225 completion cases and 90 original-versus-candidate DMA
policy cases. The native regression runner serializes the patched short-read
test, original enumeration, original exposure/reset, original exact-length bulk
and the expected original short-read failure. Its final verifier pins all current
sources, the actual booted ROM bytes and all report artifacts. Completion of that
runner is required for the indexed checkpoint. The older evidence below records
discovery; its original small-section candidate has been replaced by the two
in-place spans above.

The original HCD receives a one-byte bulk packet into actual guest memory, then
requests another packet instead of completing the short read. Native evidence:
`analysis/prototypes/usb-startup/carplay-hcd-1794642616127729400/validation.json`.
The producer reached its private completion marker, restored its registry
changes, preserved the original ROM/normal hosts and reported failure honestly:
OUT succeeds; the 32,768-byte-capacity IN times out, with one byte accounted for
by the HCD. No synthetic successful CarPlay session is reported.

`analysis/carplay-research/export-ce-musbhcd.py` exports the exact original
musbhcd.dll to a separate Ghidra project. All 347 unwind seeds resolve; 405
functions export without decompilation failures. This is discovery coverage,
not a correctness proof. At original VA C08C9C34 the HCD checks that its request
is not full, then at C08C9C3C..44 requests continuation whenever the completed
count is nonzero. The shared receive path never compares that count with the
endpoint packet size. The observed extra IN request agrees with these actual
ARM instructions. Mode1 DMA requires separate interrupt/accounting work.

`carplay-ce/build-hcd-short-fix.py` produces an offline candidate only for source
SHA256 `0e496a0cae94b90eacbc0eed20f945917db2af962226f5562569d21d54fd5449`.
It refuses other source bytes and preserves the originals. The earlier candidate
branched to an added section; the current builder instead changes only existing
instructions and creates a separate emulator-only ROM. It is not installed in
the normal headunit app or written to a vehicle.

Reproduce:

```
python carplay-ce/tests/validate_hcd_short_fix.py
```

The test executes the original and patched decision fragments as ARM, with
explicit native-structure fixtures. All 1,225 cases pass: zero/nonempty short
packets, all supported bulk packet sizes, full-packet continuation, filled
requests, cumulative progress, randomized boundaries, unchanged other registers
and surrounding-memory guards. Original one-byte continuation is 1; candidate
is 0. Report: `carplay-ce/build/hcd-short-fix/validation.json`.
This ARM report is instruction-level evidence; native boot evidence is separate
and is recorded above. Neither test establishes a phone session.

The separate `run_native.py --bulk-exact` lab mode requests known receive
lengths and drains boundary ZLPs separately. It deliberately cannot prove
arbitrary-capacity short reads. Its first run passed eight lengths through
513 bytes, then failed at 1,024 with 1,016 bytes accounted for. This exposed the
controller model's stale RXCOUNT after partial DMA, rather than resolving the
original short-read defect. That failed run is preserved at
`analysis/prototypes/usb-startup/carplay-hcd-1794643368764637300/validation.json`.
The model now updates RXCOUNT after FIFO/DMA consumption, with an explicit
1,024-byte / 1,016-byte DMA / eight-byte remainder test. TI documents RXCOUNT
as changing with FIFO contents:
https://www.ti.com/lit/ug/sprugh3a/sprugh3a.pdf (section 4.64).
Current standalone model suite has 1,182 checks. The exact-mode native rerun
passed all 12 payload lengths (1 through 4,096 bytes), byte-for-byte comparison
and untouched receive tails, three separate boundary ZLPs, an empty-read timeout
that publishes no bytes, a subsequent 17-byte recovery transfer, closed handles,
native disconnect notification and registry cleanup. No post-connect exception
or fatal error occurred; original ROM and all normal emulator hosts stayed
unchanged. Terminal report:
`analysis/prototypes/usb-startup/carplay-hcd-1794643570743635100/validation.json`,
also indexed by `carplay-usb/build/native-bulk-exact-validation.json`.
This validates known-length bulk IO with a synthetic peer, not arbitrary short
reads or a CarPlay session. The report's emulator exitCode1 is its normal private
completion stop; stoppedOnPrivateCompletion is true and the enclosing runner
exited0 after checking all proof fields.

Remaining: physical acceptance/throughput, optimized DMA policy,
complete USB owner/unplug lifecycle, NCM/IP, iAP2/authentication,
video/audio/input backends, phone-emulator coupling and physical acceptance.
The whole replacement goal remains open.

Earlier checkpoint: `analysis/emulator-tools/carplay-usb/verify.py`
passed after fresh enumeration, exposure/reset and known-length bulk runs. It
also requires the original large-capacity short-read diagnostic to remain an
explicit failure: current run `carplay-hcd-1794643759276063300` reproduces OUT1
success, IN timeout, HCD count1, successful closure and cleanup, without guest
exceptions. The checkpoint verifies all source/artifact hashes and preserves
the original-HCD failed feature claim as false. The refreshed indexed report
also requires the candidate native proof described above:
`analysis/emulator-tools/carplay-usb/build/checkpoint.json`.
