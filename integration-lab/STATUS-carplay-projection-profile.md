# Explicit CarPlay display and touch profile — November 15, 2026

`projection-info.c` adds an opt-in main-display and optional touch profile.
`projection-channel.c` binds it to the actual control connection before any
request, pairing or output. The existing default remains control-only. This
does not register a shipping USB driver or enable factory replacement.

The profile links one type-110 main display to the existing `2a2a2a2a` touch
device using a canonical display UUID. Coded dimensions also supply the HID
coordinate maxima, preventing independently configured coordinate spaces.
Display dimensions are bounded to the decoder's 800×480 limit. Physical panel
dimensions and maximum frame rate are explicit caller policy; the encoder
does not infer hardware measurements or promise measured performance.

The owner must explicitly select video, event and timing backends; touch also
requires the input backend. These flags are owner policy, not hardware detection
or authentication. Unknown flags, missing backends, malformed UUIDs, bad bounds,
invalid identity text and invalid booleans erase output. Null or fully disabled
profiles produce the existing control-only bytes.

Feature policy selects SCREEN, CARPLAY, CARPLAY_CONTROL and COREUTILS_PAIRING.
It omits rotation, audio, HEVC, knobs, alternate displays, Bluetooth identifiers,
low-power keepalive, resource modes and extended-feature claims. This is a
bounded subset of the pinned reference's schema, not proof that a phone will
accept the incomplete receiver. Field names and bit definitions come from
[LIVI info.rs](https://github.com/f-io/LIVI/blob/dc1a302909f754c86be7c3e56bf36871f6aa382b/native/crates/livi-cp/src/info.rs)
and [features.rs](https://github.com/f-io/LIVI/blob/dc1a302909f754c86be7c3e56bf36871f6aa382b/native/crates/livi-core-proto/src/features.rs).

The control owner gains a synchronous info-provider callback and user pointer,
eight bytes on ARM. Its context is now 484,440 bytes. No shared IPC layout
changes. Profile storage belongs to the connection owner and remains immutable
and alive through stop. Default replies retain their old bytes and encoding
behavior. Each reply copies the body and erases the temporary builder;
provider failure sends 500 without old capabilities. Stop erases both pointers.

Five ARM encoder groups cover 160 profiles against the unchanged Rust plist
encoder and independent Python decoding. Touch devices also match the unchanged
Rust HID encoder. Five connection groups retain all fourteen core control
groups and exercise real pair verification, two encrypted/pipelined info replies,
repeated encoding/erasure, failed policy, duplicate/late binding, and stop.
The independent phone verifies signatures, derives keys and checks encrypted
responses against the unchanged Rust RTSP wire oracle.

The full USB fixture uses a deliberately synthetic 154×86mm, 800×480, 15fps
policy. It binds the profile after installing the session backend, before the
first control input, and retains the preceding video/touch/reconnect/unplug test.
Those physical dimensions and FPS are test values, not measured car properties.

The [native run](carplay-projection-profile/native-validation.json) and
[independent audit](carplay-projection-profile/checkpoint.json) pass across one
enrollment and two trusted reconnects, retaining nineteen touch acknowledgements,
nineteen decoded pictures, eighteen displayed viewports and held-contact unplug.
The [decoded phone capture](carplay-projection-profile/advertised-info.json)
shows the exact advertised profile; its dimensions remain explicitly synthetic.

Reproduce after preparing the existing component dependencies:

```powershell
python carplay-ce/tests/validate_projection_info.py
python carplay-ce/tests/validate_projection_channel.py
python carplay-ce/tests/run_usb_projection_native.py --isolated-host
python carplay-ce/verify-usb-projection.py
```

Shipping startup, resource/input-mode negotiation, audio/microphone streams,
real MFi, factory integration and physical iPhone/car acceptance remain open.
No real phone was connected and no firmware was flashed.
