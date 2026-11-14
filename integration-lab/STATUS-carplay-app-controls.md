# CarPlay pairing controls — November 14, 2026

The standalone Phone hub now opens a CarPlay page with centered Aero icon
buttons for Pair, Refresh and Cancel. Missing/expired receiver status uses an
animated unavailable symbol. Pairing and verification have separate states;
verified control explicitly reports that projection still needs media support.
The existing Home/music screen and first five Phone routes remain intact.

This milestone connects the actual app to a real CE policy publisher in the
original-ROM emulator. It **does not connect that publisher to the USB receiver**
or automatically start the receiver. The native USB enrollment/reconnect proof
in [the previous checkpoint](STATUS-carplay-native-enrollment.md) remains a
separate test. No physical iPhone, MFi credentials, display/video, audio or
CarPlay touch session is certified by this work.

The public 128-byte mailbox carries status and one command, without identities,
pairing codes, seeds or session keys. The receiver worker must own the policy
and retain its rate budget across USB reconnects. Pair opens a 60-second window
consumed once by a future receiver enrollment hook; at most three consumed
attempts are allowed per five minutes. Cancel closes permission for a new
handshake; it does not abort a handshake already underway. Session/revision
checks reject stale intent. Sequence counters never wrap. An unacknowledged
command remains unknown and blocks repeat mutations until an acknowledgement
or publisher replacement resolves it. The mailbox provides local coordination,
not protection against a privileged process on CE.

All mailbox waits and resource cleanup run on an app worker. Leaving the page
stops automatic refreshes. Shutdown waits for the worker's exit and successful
handle cleanup without blocking the touchscreen. The publisher withdraws its
capability before releasing its mapping. Failed mutex release retains ownership
and retries without recursively reacquiring it.

Validation passed:

- 13 ARM policy/publisher groups: window consumption/expiry, rate persistence,
  replay and malformed snapshots, tick wrap, counter exhaustion, duplicate and
  replaced publishers, abandoned locks and resource cleanup failures.
- 10 actual app ARM groups: Phone route, enabled keyboard targets, Pair/Cancel
  worker commands, stale generations, delayed acknowledgements, shutdown faults,
  stale status, budget limits, page exit and countdown during expiry.
- Original-ROM native app plus actual policy publisher: unavailable page,
  discovery, touch Pair, touch Cancel, exactly two acknowledgements, cooperative
  publisher cleanup, return to unavailable and normal app shutdown/restart.
  The existing guest lifecycle/settings suite finished `000003BF`.
- Nine keyboard groups and 17 pen-contact groups passed on the updated app.
- Build: 783,360-byte ARM candidate, 112 imports verified against the original
  ROM; factory takeover remains disabled.

`usb-sky-menu/source-replacement/verify-carplay-ui.py` verifies current source,
build and test hashes, compares the native raw flags, and preserves the native
probe, candidate, completion file and logs in an ignored unique build archive.
Small reports are copied into `carplay-ui/`; SDKs, original ROM and generated
binaries remain local. These screenshots were inspected from the native run:

![Pairing window open](carplay-ui/pairing-open.png)

![Pairing window cancelled](carplay-ui/pairing-closed.png)

Next: connect the policy to the receiver's enrollment boundary and publish its
real lifecycle/trust state; test app commands and USB enrollment together,
including unplug during work. Production receiver startup, actual accessory
authentication, media negotiation/decoding/audio and phone acceptance remain
required before this becomes usable CarPlay.
