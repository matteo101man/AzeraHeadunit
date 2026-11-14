# Screen receiver over native TCP — November 14, 2026

`screen-stream-ip6.c/.h` now connects the encrypted screen receiver to an
accepted connection in the headunit's lwIP IPv6 stack. A serialized owner
retains raw TCP suffixes across screen-record boundaries, limits each step to
four IO/parser passes and pauses reads while its consumer holds an output.
The owner context is 4,416 bytes, including a 4,096-byte receive buffer; screen
payload buffers remain caller-owned and explicitly bounded.

Connection lifetime follows the higher-level generation lease. A stale owner
erases its own state without aborting a replacement socket. Clean EOF drains
the final frame and closes TCP; partial records, authentication failure, invalid
IO and timeouts abort only the owned generation. Close backpressure has a
deadline. The listener remains a separate resource and rearms after retirement.
A future asynchronous/DMA decoder must finish or cancel borrowed buffer reads
before the higher-level owner stops this adapter.

Validation passed:

- Nine ARM groups cover a 131,328-byte authenticated frame through partial TCP
  reads, retained output and stale-token rejection, coalesced config/frame
  suffixes, clean/truncated EOF, tampered frames, stale generation cleanup,
  close timeout, read failures/impossible lengths, output timeout and
  lease/buffer overlap. These use explicit TCP API mocks.
- An actual executable in the original CE ROM accepts two connections from a
  real Linux TCP sender inside an isolated network namespace. Ethernet frames
  cross a file bridge into CE's actual lwIP stack; no Winsock substitution or
  direct file delivery of screen payloads is used.
- The first connection sends 97,756 screen-wire bytes containing a config,
  ignored side record and six independently encrypted 800x480 Baseline H.264
  frames. Actual CE frame/config outputs match exactly. PC decoding reproduces
  the same 3,456,000 YUV420 pixel bytes as the source.
- The native consumer holds the first picture for at least 200 guest
  milliseconds while the network continues pumping. Its borrowed pointer,
  length, token and contents remain stable, and application TCP reads stop
  until consume. This is a backpressure check, not a real-time performance test.
- A second 354-byte stream uses a different stream-ID-derived key and a
  deliberately tampered encrypted picture. It exposes no picture, returns the
  authentication error and sends a reset observed independently by Linux.
- The native listener rearms and is then explicitly removed. Network/adapter
  state, keys and complete payload buffers retire. Both Linux sockets and the
  client thread close, and only loopback remains after the temporary TAP closes.
- Source/artifact hashes, original-ROM imports and raw native observations
  pass; no post-dispatch CE exception occurs. The original firmware hash is
  unchanged. Independent verification re-derives both keys, authenticates the
  positive wire, rejects the negative tag and re-decodes the actual CE outputs.

The first run recovered video and rejected tampering but failed its test cleanup:
the test expected an unused slot where an armed listener correctly reports
listening, and attempted to delete a TAP after closing its last descriptor had
already removed it. These fixture checks were corrected; the subsequent full
run, including peer cleanup, passes.

Reproduce with `tests/validate_screen_ip6.py`,
`tests/run_screen_ip6_native.py --isolated-host` and `verify-screen-ip6.py`.
Current small reports are in `carplay-screen-tcp/`. The previous
[screen protocol checkpoint](STATUS-carplay-screen-stream.md) covers its
independent cryptographic framing and larger declared-body bounds.

The two connections use explicitly generated fixture shared secrets/stream IDs,
with a native file sink and PC decoder. RTSP screen setup, unique stream-ID
reservation within a verified control session, paired-control key handoff,
USB media integration, timing/events, CE hardware decoding/display, audio and
CarPlay input remain unfinished. No screen capability is advertised yet. Real
accessory authentication and physical phone/car acceptance also remain open.
