# Real-phone TLS check on Windows

## Real phone result — 2026-10-13

The phone enumerated after reconnecting. The saved lab pairing blob matched its PC pairing record. QueryType and StartSession succeeded, the phone required TLS, and the native iPhoneLab TLS core completed TLS 1.2 with ECDHE-RSA-AES128-GCM-SHA256 (c02f), including client CertificateVerify and server Finished verification. No pairing or USB mode was changed. See `real-phone-tls-passed-20261013.json` for the preserved result.

This establishes that the existing HostCertificate/HostPrivateKey are accepted by this real phone; replacing them with root credentials is unnecessary for this handshake. The remaining head-unit uncertainties include CE receive/ACK handling, random-provider availability, execution timing and detach/cancellation behavior.

The existing Apple Mobile Device Service exposes the USB mux connection on this PC. Connect the unlocked phone with the normal USB data cable, then run from the workspace:

```powershell
python iphone-usb/tools/pc_tls_test.py
```

The default uses the local `dist/AzeraIPhone.host` and `.pair` copies from the flash-drive payload, allowing the flash drive to be removed while connecting the phone. To explicitly read the flash-drive files, add `--pair-dir E:\IPhoneLab`.

The script requires the connected USB phone to match the local Apple pairing record's HostID, HostCertificate, HostPrivateKey and DeviceCertificate against the saved lab blob. It sends QueryType and StartSession, then runs the native build of iPhoneLab's TLS core over the existing Apple USB tunnel. It closes the tunnel after the handshake. It does not pair again, update pairing records, open additional services, send SET_MODE or change USB configuration.

`latest.json` records discovery, mux connection, session acceptance, TLS requirement, handshake stages, cipher, errors and transfer sizes. It excludes private keys, pairing identities and phone serial numbers. The complete test is bounded by socket timeouts and a TLS subprocess watchdog.

The live-test executable was separately checked against a local OpenSSL peer for all four offered cipher suites and rejection of a tampered server signature (`dist/pc-tls-client-selftest.json`). The initial PC run found no connected USB phone and therefore did not reach StartSession or TLS.

A successful phone result establishes saved identity/certificate acceptance and TLS interoperability through Apple's PC transport. It does not establish CE USB receive behavior, cancellation, head-unit timing or video.
