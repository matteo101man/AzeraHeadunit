# Bidirectional CarPlay events over resident CE USB — November 14, 2026

The production event-message service now runs in the resident service/UI USB
integration test alongside initial session setup, timing and video. This closes
the dispatcher integration gap from the preceding TCP checkpoint. It uses the
real CE USB driver, iAP2/NCM owners and lwIP sockets rather than the Ethernet file
bridge. One initially unknown synthetic phone enrolls into the configured CE
trust store, then authenticates two reconnects from persisted trust. The UI
grants enrollment before the first attachment.

All three connections send typed HID-report and night-mode commands. Each peer
returns HTTP 404 for the second command before RTSP 200 for the first, pipelines
an inbound request, splits a response across authenticated records, and sends an
unsolicited response. The service matches six command replies and acknowledges
exactly six lab requests without acknowledging responses. Outgoing CSeq values
remain monotonic across reconnects: 1–2, 3–4, then 5–7.

All connections synchronize timing and recover six authenticated 800x480 H.264
frames. The third sends its seventh command while leaving it unanswered. USB
unplug occurs with its seventh authenticated video frame and a 21-byte partial
event message held, control still live and timing synchronized. The teardown
check verifies service plaintext, pending transactions, callbacks, event/video
keys and buffers erase, all TCP/UDP ownership retires, and three USB channels
join and release before the resident backend lease drops. The original UI,
trust reload, rate-budget, malformed request and provider checks remain active.

The native run passes with 34 control RTSP requests, 19 encrypted control
requests, seven typed event commands, six matched command replies, six lab
request callbacks, 16 timing replies and 18 recovered video frames. Independent
verification derives separate event keys from each signature-verified pairing
exchange, decrypts both directions, checks typed binary plists, original HTTP
and RTSP callback bytes, message splitting/pipelining and exact CE teardown
records. Every epoch's video decodes on the PC to the source pixel hash
`e2144e86958df3deb307a35945c77279447e2884bf7035d0e841191fe3536a6c`.

Reports are in `carplay-usb-event-service/`. Reproduce sequentially:

```powershell
python carplay-ce/tests/run_usb_event_service_native.py --isolated-host
python carplay-ce/verify-usb-event-service.py
```

This is emulated wired-stack evidence with synthetic MFi, credentials/time,
lab application callbacks and PC decoding. Typed HID reports are exercised on
the wire; real touchscreen descriptors and UI input routing remain unfinished.
CE video playback, audio/microphone streaming, production event actions, real
accessory authentication and physical iPhone/car acceptance also remain open.
Factory takeover and production capability advertising remain disabled. The
test uses the private USB host/abort-fix ROM; the original firmware is unchanged
and nothing has been flashed to the car.
