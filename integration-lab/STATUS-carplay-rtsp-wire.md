# CarPlay RTSP wire port — November 14

The endpoint reachability proof is now followed by a production C port of
request framing and response generation. `carplay-ce/rtsp.c/.h` follow the
unchanged LIVI `livi-cp/src/rtsp.rs` at commit
`dc1a302909f754c86be7c3e56bf36871f6aa382b`. The projection sources were retrieved
separately under `analysis/carplay-research/projection-reference`, with original
URLs and hashes in `manifest.json` (66 files, 777,532 bytes). Previous reference
archives and native proofs were not modified.

The codec supports RTSP/1.0 and HTTP/1.0/1.1 request prefixes, case-insensitive
header lookup for framing/CSeq/content type, arbitrary binary bodies, and
streaming header/body assembly with one retained complete request. Pipelined
input stops at the exact first-message boundary; its caller retains the suffix.
Request views contain offsets into owned/caller input rather than allocated
strings. Ready input backpressures further feed. Epoch checks, incomplete-frame
timeout (8 seconds, unsigned clock wrap), consume and terminal stop enforce
borrowed message lifetime. Consume/stop erase retained request bytes.

The CE profile limits headers to 4,096 bytes / 48 fields and bodies to 65,536
bytes, versus the reference's 16 MiB body allowance. This keeps control memory
bounded on the headunit; media data needs its separate transport. A stream owns
its fixed buffer and parsed view, and a response builder owns a separate fixed
buffer. No heap allocation, runtime image decoding, OS calls or crypto were
introduced.

The malformed policy is intentionally stricter than LIVI: explicit supported
protocol and full request line, ASCII token/header grammar, complete decimal
Content-Length, numeric bounded CSeq, no duplicate framing/CSeq/content-type
fields, no folded or injected headers, and bounded caller-provided response
fields. The response builder owns protocol/CSeq/Content-Length, preserves custom
field order, counts binary body bytes and erases failed/previous output. Status
reasons 200/400/404/470/500 match the reference. It also enforces the header
ceiling separately from the complete response ceiling.

`python carplay-ce/tests/validate_rtsp.py` passes against production ARMv4T code
under Unicorn and an independently compiled unchanged Rust module:

- 360 exact parsed-field and complete response-byte comparisons;
- all 360 requests fed through varied input fragmentation and retained-message
  backpressure, with erasure on consume;
- pipelined input exact-prefix consumption and stale-epoch refusal;
- exact 65,536-byte binary body and 4,096-byte header acceptance;
- 27 malformed request rejections, timeout across clock wrap, response injection,
  reserved/duplicate fields, invalid status and header/body overflow checks.

Report: `carplay-ce/build/rtsp-tests/validation.json` pins production sources,
test producer, original reference module/manifest and both executables. The
test is wire/stream execution, not a native socket/session proof.

Inspection of the recovered `stack/control.rs` confirms that OPTIONS precedes
pair verification, while SETUP/RECORD/TEARDOWN and feedback require the verified
encrypted control channel. `/info`, pairing and auth setup have separate
handlers. This codec does not implement those handlers, plist metadata,
pairing/security, encrypted records or projection media. In particular, a valid
request/response must not be treated as successful session establishment.

Next: connect the owned codec to the native USB/NCM listener, replace the lab's
echo with independently checked RTSP requests, then port receiver info and
pairing/session handlers with their actual backends. No normal application or
physical headunit was updated.

Primary source:
https://github.com/f-io/LIVI/blob/dc1a302909f754c86be7c3e56bf36871f6aa382b/native/crates/livi-cp/src/rtsp.rs
