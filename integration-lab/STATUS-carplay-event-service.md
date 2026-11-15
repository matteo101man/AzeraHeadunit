# Bidirectional native CarPlay events — November 14, 2026

The CE implementation can now send commands and correlate replies on the
authenticated Events channel. The new production `event-message` codec accepts
RTSP requests plus RTSP/HTTP responses, preserves their original bytes, and
handles messages split between encrypted records or combined in one record.
It shares the strict existing RTSP header/body checks. Message storage is
bounded at 69,632 bytes, including a maximum 65,536-byte body.

`event-service` serializes ownership of that channel. It encodes HID report and
night-mode commands using the ported binary plist encoder, assigns monotonic
CSeq values, and matches final replies only after transmission commits. Eight
bounded pending slots permit out-of-order responses. An unhandled inbound
request receives 404; responses never create acknowledgment loops. Queue,
transport, partial-message and reply deadlines stop and erase the owned
connection on failure. Stop clears callbacks, plaintext, builders and pending
commands without affecting a replacement backend generation.

Thirteen ARM test groups pass. They include independent paired-event AEAD and
unchanged Rust reference plist bytes, out-of-order and informational responses,
eight-slot backpressure, premature replies, timeout cleanup, malformed and
maximum-sized messages, stale leases/tokens and sequence exhaustion.

The original-ROM native TCP test sends three commands: one synthetic HID report
and two day/night changes. The independent Linux peer returns HTTP 404 for
command 2 before RTSP 200 for command 1, pipelines an inbound lab request, splits
another response across encrypted records, and sends an unsolicited response.
The native callbacks receive exactly the two expected requests and two matched
responses; the peer receives exactly two request acknowledgments. A third
committed command remains unanswered while a 21-byte authenticated request
prefix is held. Full session teardown erases both without a false completion.
Timing synchronization and six authenticated 800x480 H.264 frames still run in
the same session. PC decoding matches the exact source pixels.

The independent verifier rederives keys from the captured, signature-verified
pair exchange, decrypts every event direction and compares actual CE callback
files, typed plists, response status lines and teardown records. It retains the
control, video, timing, original-ROM, source-hash and socket cleanup checks.
The service context is 259,432 bytes, including its 70,792-byte message codec;
owners must allocate it outside the small CE stack.

Reports are in `carplay-event-service/`. Reproduce sequentially:

```powershell
python carplay-ce/tests/validate_event_service.py
python carplay-ce/tests/run_event_service_native.py --isolated-host
python carplay-ce/verify-event-service.py
```

This checkpoint uses synthetic identity/time, a lab request handler, the Ethernet
bridge and PC decoding. It does not establish a real iPhone CarPlay session.
Next integration work includes running this dispatcher inside the resident USB
owner, advertising and routing actual touchscreen/HID reports, production event
actions, CE video playback and audio/microphone streams. Real MFi authentication
and physical phone/car acceptance also remain unfinished. Factory takeover and
production CarPlay capability advertising remain disabled; no firmware was
flashed.
