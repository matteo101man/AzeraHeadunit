# Binary property-list encoder port — November 14

`carplay-ce/bplist.c/.h` now implement the binary-plist output format used by
the receiver-info and later control handlers. This ports the encoder behavior
from the unchanged LIVI `livi-cp/src/bplist.rs` at commit
`dc1a302909f754c86be7c3e56bf36871f6aa382b` (separate projection-reference archive).

The synchronous API takes a trusted immutable owner-built tree. It supports
booleans, unsigned 64-bit integer bit patterns, raw IEEE754 binary64 values,
UTF-8 strings, data, arrays and ordered dictionaries. ASCII strings remain
ASCII; other strings become big-endian UTF-16, including surrogate pairs.
Integer/length/reference/offset widths and dictionary keys-before-values object
ordering match the reference. Repeated values are serialized independently.

The fixed builder uses no heap or target floating-point runtime. It has a
65,536-byte output ceiling, 1,024 object/reference slots and depth limit 32.
Cycles, malformed UTF-8, inconsistent scalar/tree fields and resource overflow
fail with no output. Temporary nodes and references (including borrowed
pointers) erase on success/failure. Caller trees/payloads remain alive through
the call and must not alias the builder. This is **not** a decoder or pointer
validator for arbitrary untrusted phone input.

`python carplay-ce/tests/validate_bplist.py` passes 389 exact reference comparisons
using production ARMv4T code under Unicorn. A small test-I/O wrapper constructs
values for the unchanged Rust encoder and verifies its decode/re-encode round
trip. Tests cover mixed nested metadata, ASCII/Unicode/embedded NUL, integer
and floating bit patterns, count/reference-width boundaries, 1,024 total objects,
the exact 32-level depth boundary and exact 65,536-byte output. Additional cases
reject malformed UTF-8, self-cycles, excess depth/objects/output and invalid
tree/scalar layouts. Every valid case checks temporary pointer erasure.

Report: `carplay-ce/build/bplist-tests/validation.json`, with current production,
test and reference source hashes plus ARM and Rust executable hashes.

This completes the output-format prerequisite for `/info`. Receiver identity,
display/HID/audio capability policy and actual RTSP `/info` dispatch still need
to be joined to it. The reference info builder advertises several media/touch
features; copying its entire capability mask would claim backends that have not
yet been implemented here. The next handler must describe the actual runtime
profile and keep unfinished media capabilities unadvertised.

No normal application, native USB client, prior proof input or physical car was
changed by this port. Pairing, encrypted control, media setup and untrusted
binary-plist decoding remain unfinished.

Primary reference:
https://github.com/f-io/LIVI/blob/dc1a302909f754c86be7c3e56bf36871f6aa382b/native/crates/livi-cp/src/bplist.rs
