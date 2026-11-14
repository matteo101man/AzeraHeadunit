# CarPlay session wire codec — November 14

`carplay-ce/session-wire.c/.h` add a bounded ARMv4T C codec for the pinned
LIVI `iap2-csm` CarPlay message definitions at commit
`dc1a302909f754c86be7c3e56bf36871f6aa382b`:

- 0x4300 availability, wired and wireless groups;
- 0x4301 start-session, addresses, endpoint/identity metadata, wireless settings,
  asset version and mutual-authentication flag;
- 0x4E0D wireless availability update;
- 0x4E0E Bluetooth/USB transport identifiers.

The decoder retains string offsets into the caller's immutable frame, with
eight addresses per transport and a 280-byte decoded view. Input must remain
alive while the view is used. It rejects duplicate known fields, invalid UTF-8,
missing terminators, invalid scalar lengths, invalid boolean/enum values,
missing required transport/asset fields and oversized lists. Failure zeroes
the view. Structurally valid unknown fields are skipped. Output must not alias
input. These are serialized-owner APIs, without asynchronous ownership.

Wired availability/start builders produce bounded CSM frames. The address list
is one parameter containing concatenated NUL-terminated strings, following
LIVI's `list` encoder, rather than repeated parameters. Empty lists omit that
parameter. Invalid/oversized output is erased and marked failed. Port values
are wire u32 values; endpoint suitability and identity trust need higher-layer
validation. The builders do not change advertised identification capabilities.

Reproduce with `python carplay-ce/tests/validate_session_wire.py`.
The test verifies the unchanged local reference crate against its pinned source
manifest, links it into a separate Rust oracle and executes the production C
codec as ARMv4T under Unicorn. Current result:

- 326 typed reference decode/re-encode byte comparisons;
- 279 malformed-input rejections, including truncated frames, duplicate fields,
  unterminated/malformed strings and packed address overflow;
- decoded address/metadata values, optional omission, partial-output erasure,
  invalid constructor input and enclosing-frame overflow checks pass.

Report: `carplay-ce/build/session-wire-tests/validation.json` includes source,
reference executable and ARM executable hashes. No old oracle, production core,
native runner, ROM or application binary was modified. LIVI's list decoder
treats the packed strings as a single string; its round trip proves wire-byte
agreement, while explicit ARM field checks prove our bounded list splitting.
The malformed-input policy is intentionally stricter than LIVI's permissive
decoder. Reference: https://github.com/f-io/LIVI/blob/dc1a302909f754c86be7c3e56bf36871f6aa382b/native/crates/iap2-csm/src/messages/car_play.rs

This is not a session-negotiation or projection proof. Message direction,
authentication/identification prerequisites, output arbitration/backpressure,
transport selection and endpoint ownership must be established before wiring
the codec into `csm-control` / `receiver-control`. Capability advertisement
remains disabled in the existing fixtures. Real iPhone credentials,
session establishment, video/audio/touch and normal-app integration remain
unfinished. Wireless field parsing does not establish ESP32 wireless CarPlay
compatibility. No physical car or phone was connected.
