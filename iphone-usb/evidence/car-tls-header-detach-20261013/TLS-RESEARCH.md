# TLS research and local validation — 2026-10-13

We can advance the protocol implementation without another car visit. The compiled ARM CE driver now completes QueryType, StartSession and a mutually authenticated TLS 1.2 handshake against an independent local OpenSSL peer. This is simulated USB transport, not a physical phone or head-unit result.

## Similar work online

- [libimobiledevice's TLS implementation](https://github.com/libimobiledevice/libimobiledevice/blob/master/src/idevice.c) implements lockdown SSL using established TLS libraries and a stream BIO. Its OpenSSL path uses the pairing record's RootCertificate/RootPrivateKey. Our saved blob currently uses HostCertificate/HostPrivateKey. That is a future comparison if the phone rejects our client certificate; it does not explain the previous failure before ServerHello. No pairing identity was changed for this update.
- [usbmuxd's connection implementation](https://github.com/libimobiledevice/usbmuxd/blob/master/src/device.c) provides the packet, sequence, window and ACK reference. Importantly, upstream can ACK empty connected packets. Our bounded policy of consuming ACK-only packets without replying is an experiment tested locally, not an exact copy of upstream behavior.
- [usbmuxd's USB implementation](https://github.com/libimobiledevice/usbmuxd/blob/master/src/usb.c) uses asynchronous libusb receives and handles zero-length OUT terminators. Those desktop semantics do not establish how CE's host-controller driver completes a receive or cancellation.
- [QuickTime video protocol documentation](https://github.com/danielpaulus/quicktime_video_hack/blob/main/doc/technical_documentation.md) documents reverse-engineered USB capture negotiation and audiovisual packets. This is a useful reference after TLS and capture configuration succeed; it is not a verified Azera CE port.
- [Microsoft's CE CryptAcquireContext documentation](https://learn.microsoft.com/en-us/previous-versions/windows/embedded/ms884430(v=msdn.10)) supports the OS random-provider route. The new imports exist in the recovered CoreDLL export table. Actual provider availability on the running head unit remains untested and has an explicit failure diagnostic.

No verified public solution for this exact CE receive/detach/cancellation combination was found in the searches.

## Corrections proved locally

ClientHello is one 84-byte TLS record in one 120-byte v2 mux write. The receive starts with a 36-byte mux/TCP header, so a pure ACK need not satisfy a 41-byte or 512-byte request. Reads then follow the declared packet length. Empty ACKs update transport state without becoming TLS data; 65 consecutive empty ACKs fail explicitly. Payload packets remain acknowledged.

Independent TLS interoperability exposed additional bugs beyond framing: RSA carry/limb handling, P-256 field doubling and output aliasing, and the PRF's insufficient label/seed buffer. These are corrected. Private ECDHE scalars, RSA premaster material and encryption padding now use the OS cryptographic random generator rather than public ClientRandom-derived values. A failed random provider prevents ClientHello transmission.

The native core completes mutual authentication for c02f, c027, 003c and 002f. A deliberately corrupted ServerKeyExchange signature fails at stage 10, code 1013. The actual ARM DLL completes mutual authentication for c02f through simulated FACEFACE mux packets with interspersed ACK-only packets. Its RSA signing is slow under instruction emulation; these checks establish correctness, not acceptable timing on the head unit.

Results: `dist/tls-interop-results.json`, `dist/tls-arm-interop-results.json`, and 156 ARM transport/mirror/UI regression cases. Test credentials are generated temporarily; real pairing private keys are not printed or used in the OpenSSL interoperability tests.

## Next physical evidence

The new capture records full outgoing TLS records, write submission/completion, parsed mux flags/payload length, consumed ACK counts, port resets, handshake stages, incoming record lengths/alerts, pending USB state, detach timing and cancellation/ownership outcomes. Numbered attempt archives and the current-visit manifest remain enabled.

A real phone test must still establish CE receive completion, random-provider availability, client certificate acceptance, detach/cancellation behavior, SET_MODE completion, capture re-enumeration and video. Local success cannot prove those hardware results. Preserve the old logs before a new visit; generation numbers restart on reboot.
