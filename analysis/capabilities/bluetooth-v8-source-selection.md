# Bluetooth source button investigation

The v8 Bluetooth button does not call the old USB/MEDIA request. It polls the confirmed OEM music connection first. An active highlight requires that connection plus a received OEM sound-status cache and sound authority `0x20`. A click alone never sets the highlight. USB/CD authorities cannot masquerade as Bluetooth.

`bluetooth_select_source()` currently reports the existing active Bluetooth source, or directs a connected user to the factory Phone music selection. A verified source-change request has not yet been recovered. This button is therefore not yet a complete replacement for factory Phone music source activation.

## Verified source state

HGAMedia `0x29258` compares returned device id with `0x20`; `0x29264` logs `[CBase] DEVID_BT.`; `0x292C4–0x292D0` calls `lSoundSetSoundAuthority(0x20)` as part of its original received-event handling. V8 reads this cache through the already loaded exported getter `lSoundGetSoundAuthority`, requires `lSoundGetBasicStatusReceived`, and separately requires the decoded LibTMU music connection. Setting the cache ourselves would not select an audio route and is not done.

## Rejected candidate requests

- `C9 02 50 00`: handler `0x77424` checks call/UI state and sends popup behavior, not a proved music source selector.
- `C9 02 52 00/01`: proved previous/next transport, not source activation.
- `D4 02 21 01`: constructed at `0x2E0F0`; Phone music control-index3 invokes it at `0x2EED0`. It is a separate menu/control action, not the Phone music screen entry. It must not be labelled source activation without further receiver decoding.
- `D0 01 23`: builder `0x77DC8`; a caller at `0x6B154` explicitly logs a voice-on request. This is not a proved Bluetooth music route.
- `D0 01 26`: builder `0x63554`; caller `0x669B0` follows Bluetooth address initialization. It is not a proved music source selector.
- General display-mode requests and foregrounding a Bluetooth window do not prove that the amplifier switched to music.

The next decisive evidence is the original source-selection sender and its MICOM/PComh receiver, or a passive trace of factory Phone music selection while moving from radio to Bluetooth and back. That trace must distinguish an audio-source request from display, settings, call-audio and playback-key requests. Current code does not issue a guessed packet, initialize a second controller, take COM4, or write private process state.

## Tests and audio/voice boundary

`source-v8/validate-bluetooth.py` passes plugin and standalone fixtures. Confirmed connection with USB/CD authority does not highlight Bluetooth; Bluetooth authority without received sound status does not highlight; confirmed music connection plus valid authority32 does highlight; disconnected selection sends no transport or USB request. Existing connection/transport tests continue to pass.

The recovered Nuance/SpeechPAK/voice-handler software demonstrates existing speech-recognition assets. A microphone capture API and an authorized command grammar/dispatcher are separate integration work. No voice-control implementation is included here. Current transport/state exports do not supply decoded music PCM samples or a verified loopback stream; a beat-synchronized visualizer cannot honestly be derived from connection, source, volume or PlaySound success. The capability agent's audio/voice investigation provides the separate detailed evidence.
