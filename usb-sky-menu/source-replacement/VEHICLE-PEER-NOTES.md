# Private queued Vehicle UART fixture

The fixture is isolated under `CERF_AZERA_VEHICLE_PEER`. It extends only the existing UART1 control-file parser and receive-pop accounting. The ordinary Micom preview handshake, wire ACK generation, status behavior, and other control actions remain unchanged when the new macro is absent.

Build with `analysis/emulator-tools/build-vehicle-cerf.ps1`. Separate output/object directories are `vehicle-host` and `vehicle-obj`. The build retains `CERF_AZERA_OAT` and `CERF_AZERA_BRIGHTNESS_PEER`, including the original-display-driver initialization bootstrap and validated display model. The script verifies that both normal and brightness host executables remain byte-identical. It does not boot CERF.

Set `CERF_AZERA_MICOM_PREVIEW=1` and `CERF_AZERA_CONTROL_FILE` to the host path of the shared command file. The existing `CERF_BRIGHTNESS_BOOTSTRAP_PE` path enables the preserved original-display-driver bootstrap. Every command requires a decimal uint64 sequence greater than the last accepted control sequence:

- `<sequence> VEHICLE <first-byte 0..255> <second-byte 0..255>`
- `<sequence> VEHICLE_SHORT <first-byte 0..255>`
- `<sequence> VEHICLE_RESET`

Signs, overflow, nondecimal characters, missing arguments, extra arguments, duplicates, and stale sequences are rejected. Full actions enqueue `Reply(E0,{95,first,second})`; shortened actions enqueue `Reply(E0,{95,first})`. These use the existing actual Micom sequence/XOR framing and UART receive vector, followed by the existing IRQ72 update. There are no automatic Vehicle replies.

The complete path is UART1 RHR/IRQ72, original retained Micom stream driver, real MIM1 ReadFile, production reader/stream assembly/ring, production controller worker, decoder/snapshot, and Vehicle UI. No production application fields, receive rings, authority, or command results are assigned by this peer. Full hardware/initialization readiness remains zero.

Private queue accounting is bounded to32 outstanding fixture frames and512 queued wire bytes. The UART state serializes pending control sequences, remaining bytes, frame lengths, and cumulative queued/drained counts; restoration rejects inconsistent counters or queue distances. Each ordinary RHR pop advances that accounting, including any earlier ACK bytes. A drain log proves every byte of that frame reached the guest UART, but only the native guest probe can establish subsequent MIM/worker/UI delivery.

Log formats:

- `Azera Vehicle UART queued control=N truncated=0|1 bytes=<wire hex> rx=N queued=N delivered=N`
- `Azera Vehicle UART drained control=N bytes=7|8 rx=N queued=N delivered=N`
- `Azera Vehicle UART reset control=N discarded=N queued=N delivered=N wireSequence=N`

Reset is explicit and must occur only after the real guest transport has closed and before reopening. It refuses partial guest TX frames or undrained Vehicle frames. It clears residual RX bytes and resets only the external preview peer's handshake flags (`powered`, `announced`); the wire sequence continues to avoid original-driver duplicate suppression. It never sets application readiness or transport state. A fresh cold host process naturally starts with fresh peer state.

`analysis/emulator-tools/test-vehicle-peer.py` compiles and runs the actual production C++ header with32 focused cases covering strict parsing, actual Micom framing/XOR, ACK-before-frame accounting, exact drain milestones, full/short frames, counter/queue invariants, capacity limits, sequence wrap, and safe reset rejection. Reports stay under `vehicle-peer-tests`. Those host cases do not claim native CE or UI delivery.

The root-owned native fixture should require actual open/ownership/handoff and ordered status query writes, all four recovered reverse/illumination combinations, shortened-payload rejection without revision/timestamp changes, stale information after silence, real close/cancel, explicit peer reset, fresh second handshake, and actual reopen. Its evidence must match queued/drained logs against real reader receipt counts and rendered Vehicle labels. Silence alone establishes stale observations, not a transport disconnect. Physical vehicle wiring, camera video, and full hardware authority remain outside this fixture's claim.
