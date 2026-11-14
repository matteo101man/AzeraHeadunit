# Retained MIM transport evidence

Original driver: `analysis/firmware/os-extracted/fs/Windows/omap2430_micommgr_cdp.dll`
SHA-256: `e6071c5dc29e7ede995395bf6cc9747a747ed13a0cb9fd6711aa45860d262243`.
`recover-mim.py` reproduces annotated export-range assembly under
`build/mim-evidence`. Assembly ranges also contain literal pools and internal
functions; they are not decompilation or proof of physical operation.

The original UCom owner opens `MIM1:` with access `0xC0000000`, share zero,
OPEN_EXISTING (3), no extra flags (`0x14470`). It reads application protocol
bytes, not UART framing (`0x13C14`). The retained OS driver remains responsible
for UART sequence, checksum, ACK and serial settings.

MIM_Open `C0934B0C..C0934B30` refuses another read/write owner of channel 1 when
device+`0x254` is occupied. Channel 2 has its own owner check at
`C0934B3C..C0934B4C` using device+`0x258`. This is evidence of driver ownership
checks, not permission to assume all factory owners have disappeared.

MIM_Read `C0932E6C..C09330D0` can split a single application packet across reads.
It computes packet length as byte 1 + 2 (`C0932F0C..C0932F10`), limits a copy to
the caller's buffer (`C0933064..C0933074`), and retains an offset at global
`C09390D4`. It advances the queue only when the packet is fully consumed. The
original UCom reads 256 bytes, while this one-byte-length format can represent
257. A replacement must assemble bounded partial reads before decoding and must
not assume that every successful ReadFile returns one complete packet.

Empty reads wait indefinitely at `C0932EE8` (timeout `0xFFFFFFFF`). The close
path must therefore wake the reader before joining its thread. MIM_PreClose
`C0932B24..C0932B54` clears the channel ownership flag, sets cancellation state
and signals the receive event; MIM_Read checks cancellation at `C0932EC4` and
returns `0xFFFFFFFF` (a failed driver read), as confirmed by executing the
original ARM branch. Exact CE close/read behavior still requires an original-ROM
integration test. Forced thread termination is not an acceptable substitute.

`validate-stream.py` now executes the original Read/PreClose branches with
bounded fault fixtures and feeds the actual returned fragments into production
ARM packet assembly. This verifies split lengths, cancellation flags and
disconnect invalidation; locks, waits and events remain simulated boundaries.

`runtime/mim.c` now implements exclusive open, a dedicated reader, bounded
packet ring, validated writes, close-before-join cancellation and failure handle
retention. The original-ROM integration test passed exclusive open, cancellation,
reopen and ALIVE/ACC handshake. Its MCU peer is explicitly synthetic. The probe
requires an emulator-only marker, refuses original application owners, and is
excluded from the headunit development ZIP. The ordinary app has not attached
this backend and does not issue transport writes.

Next implementation: implement the `CStateStandBy` duties, retained library initialization,
navigation notifications and arbitration. The bootstrap handoff alone does not
make the full factory replacement ready.
