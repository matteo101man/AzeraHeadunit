# CarPlay screen reception over native CE USB — November 14, 2026

The optional screen backend now runs inside the complete emulated USB receiver.
The test starts the actual resident service executable, taps Pair in the actual
headunit UI before attachment, enrolls an initially unknown synthetic phone once
and loads that trust for two later USB connections. Each verified connection
negotiates a screen port through encrypted RTSP and receives independently
encrypted H.264 through CE USB/NCM, IPv6 and TCP. The CE network driver performs
the transfers; the guest does not use the earlier Ethernet file bridge.

Across the three connections the test handles 29 RTSP requests, including 14
encrypted requests, three screen setups, three malformed setup rejections and
two explicit teardowns. It delivers six authenticated 800x480 H.264 frames per
connection (97,625 wire bytes each for the first two, 121,641 including the held
seventh frame on the third). Independent verification checks the output bytes and decodes
each six-frame sequence on the PC to 3,456,000 matching YUV420 pixel bytes. The
pixel SHA-256 is `e2144e86958df3deb307a35945c77279447e2884bf7035d0e841191fe3536a6c`.

The third unplug is deliberately different from an orderly media close. The
phone sends a seventh authenticated frame and the CE file consumer borrows it
without consuming it. The phone keeps both TCP sockets open until the USB owner
reports closed. Before unplug, the control connection, screen protocol and held
output are all still active. After unplug, the receiver erases the two one-MiB
payload buffers and media keys, clears the borrowed output, retires media/control
sockets and listeners, and joins/releases all three USB channels before dropping
the resident backend lease. The service remains available and the UI returns to
waiting. All three attachments share the same policy session and single pairing
attempt; reconnects do not reopen enrollment.

The verifier retains the standalone host test's source/artifact hashes, ROM
imports, live SRP and accessory-signature checks, encrypted control capture
checks, CE trust-file checks, UI observations and handle retirement checks. It
also independently derives each screen key from its verified X25519 exchange,
checks every media tag and verifies that the seventh frame was held rather than
reported as delivered. The isolated Linux peers and network interface retire.
Reports are saved under `carplay-usb-screen/`.

Reproduce from the repository root:

```powershell
python carplay-ce/tests/run_usb_screen_native.py --isolated-host
python carplay-ce/verify-usb-screen.py
```

This is an emulation checkpoint, not complete CarPlay. It uses the private USB
host/abort-fix ROM, fixture entropy/identity and synthetic MFi provider. The media
consumer writes files synchronously; decoding runs on the PC. Production default
capabilities remain disabled. Initial timing/event negotiation, native CE video
decoding/display, audio, microphone/input routing, actual accessory authentication
and a physical iPhone/car acceptance run remain unfinished. The original ROM is
unchanged and no firmware has been flashed.
