# Separate-process CarPlay input — November 14, 2026

The production CE frontend client now connects a window process to the resident
receiver's projection-input mapping. `ce-projection-client.c/.h` acquires the
named mapping/mutex, pins publisher session/USB epoch/surface revision, claims
a fresh window token, submits pen messages, refreshes the one-second lease and
retries cancellation after contention. Its context is 64 bytes. Window-message
and refresh calls use zero-timeout mutex attempts; backend and network work stay
in the receiver. Open/map and final resource retirement belong to lifecycle or
worker paths. Failed release, unmap and close retain ownership for retry.

Six ARM client groups pass, including injected mutex contention, abandoned
mutex, release/unmap/handle-close failures, unavailable readiness, partial
acquisition failure and replacement-publisher cleanup. The client never sends
input into a stale mapping. A dropped pointer event requests cancellation before
new input is accepted, and visible idle windows maintain their input lease.

The original-ROM native test launches a separate UI executable from the receiver.
Both processes open the actual named CE mapping and mutex. Each creates a real
CE window; the OS-reported window process IDs match the child's CreateProcess
identity and differ from the receiver's. The UI WndProc calls the production
frontend client. The receiver contains neither SendMessage nor the frontend
message function, and the UI executable contains no touch/event backend.

The first UI client sends down and up, waits for consumption, then gracefully
leaves and retires its mapped view and two handles. It opens a second client
lifetime with a new token, sends another down, and deliberately exits its primary
thread without client close, leave or up. Its window callback is disabled for
that deliberate vanished-window case. The receiver expires the abandoned
client lease at 1,000ms and queues all-up. Independent ciphertext verification
finds exactly four typed reports: down (0,0), up (800,480), down (401,241), then
all-up (401,241). The latter two commands remain unanswered until full teardown.

The same paired session also handles out-of-order HTTP/RTSP command replies,
split/pipelined inbound lab messages, timing synchronization and six authenticated
800x480 H.264 frames. Full teardown erases two unanswered commands and a partial
authenticated inbound message. The child process exits with code zero, its
thread/process handles join and close, and input/shared state plus receiver
mapping/mutex/window resources retire. PC decoding matches the existing exact
source-pixel hash.

The independent verifier rederives event keys from the signature-verified pair
exchange, decrypts all four reports, checks actual CE process/client metadata,
verifies UI imports against the original ROM, and retains the control, timing,
video and teardown checks. Reports are in `carplay-projection-cross/`:

```powershell
python carplay-ce/tests/validate_projection_client.py
python carplay-ce/tests/run_projection_cross_native.py --isolated-host
python carplay-ce/verify-projection-cross.py
```

This closes the separate-process acceptance gap for the input module. The UI
executable is a lab window, not the normal GMarket projection screen. A rendered
surface, normal UI/pointer-capture integration, display/HID advertisement, CE
video/audio playback, real accessory authentication and physical phone/car
acceptance remain unfinished. The fixture uses synthetic identity/time, an
Ethernet bridge and PC decoding. Production startup/capability advertising and
factory takeover remain disabled; no firmware was flashed.
