# 2026-10-08 — CE decoder spectrum

Owner-supplied embedded ARM/Windows CE application and recovered driver study.
Authorization: own system; offline/lab only. Lead, code reverse engineering
and documentation were performed in one chat.

The useful route was to decompile the decoder's wave output queue, execute
its unchanged ARM setup/queue code, then test a read-only PCM observer and
fixed-point FFT against the original buffers. A labeled mixer input selection
proved misleading: the ARM setter returned success while doing no writes.
Native testing then exposed a second trap: CE HMODULE was an opaque kernel
handle, not a base address. An original export plus signature checks supplied
the verified image base. Dependency loading also required a fixture preload.

Evidence: input inventory and decompilation corpus; real CE addressing probe;
compiled candidate ARM spectrum/fault tests. Path: decoder queue → existing
output buffers → bounded copy → FFT → independent character motions.

Reusable lesson: distinguish capture labels from executable routing, opaque
handles from image addresses, and audio/control test boundaries from actual
streaming PCM. Decoder music support does not establish Bluetooth/radio
loopback. Preserve those source gates and state the physical-test boundary.

Animation refinement: interpolate a normalized stroke with zero-velocity
endpoints, preserve the current position when an onset retriggers, and move
the wrist on a fixed-radius arc around the elbow. A decorative sine head
loop pivots around the neck independently of spectrum attacks; the torso
and guitar stay planted. ARM geometry tests cover joint length, interpolation
continuity and the head cycle. Bitmap-blit fixtures must replace prior pose
commands and preserve clipping instead of accumulating obsolete geometry.
