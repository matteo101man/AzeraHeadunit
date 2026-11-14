# Radio-owned sound controls

The replacement worker and Sound settings page now use the maintained volume
and mute module. This adds an exercised control path to the replacement; it
does not complete factory audio or enable deployment transport.

The normal executable is 454,656 bytes with 102 imports verified against the
original ROM. It opens with MIM transport disabled. The separately built,
marker-gated private executable exercises the same production source on that
ROM with a simulated amplifier UART peer. Neither app is flashed to the car.

Evidence is separated by boundary:

- 1,110 checks execute the original LibSound ARM serializers and parsers.
- 1,261 checks execute the maintained sound module as ARM, comparing encodings
  and checking malformed records, overlap, timeout, freshness and revocation.
- Six ARM UI groups execute the integrated Sound page and typed queue guards.
- The original-ROM private app test checks local edits/Cancel, Apply, mute,
  unmute, lost replies, refresh, source loss and joined shutdown. Its complete
  sound mutation list contains only the four deliberately requested operations.
- Captured original-ROM screens show observed state, disabled pending controls,
  mute state, unavailable state and a recovered current value with the earlier
  unknown outcome retained.

The UI uses centered 60-pixel primary controls within 800x480. Lower/Higher
change a draft; Apply submits it; Back discards it. The page reads cached
runtime state. Only the worker performs hardware I/O, outside the shared lock.
Refresh queues a status read and never resends the previous command.

Mutations require current radio ownership, an exclusive grant and fresh sound
status. Active voice routing and observed reverse deny requests. Responses
carry no request ID: a matching value is called observed, never confirmed.
A missing reply becomes unknown without automatic retry. Recovery reads the
actual current value without changing that previous outcome into success.

Remaining audio work includes complete camera/call/source arbitration, EQ and
tone, balance/fader, ASL, fitted amplifier options, independent media playback,
physical knobs/buttons and audible acceptance. Real MCU response cadence and
long-running resource behavior also need validation. The full replacement goal
remains active.

Current executable, source, packet and screenshot hashes are checked by
`verify-sound-controls.py` and included in the full file-transfer checkpoint.

The full checkpoint and ZIP readback pass for app SHA-256
`ac39c9cd4e44e151097cd68b955a37d4cbf8c108268e538a00dc3db4193c211e`.
The matching lab bundle is
`phone-bridge/network/dist/packages/1794623289826417400/AzeraHeadunit-network-lab.zip`,
SHA-256 `3adf84dec95d69b873320bba05dfc8274f676e61df8c225c37cf11d2c68c64c3`.
It includes the new Sound notes. The same final app passed radio, network,
Wi-Fi, the main CE regression, phone inbox and coupled Android/BLE/CE transfer.
