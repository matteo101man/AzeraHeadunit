# Display ownership notifications

Original UComH `0x1D780` generates E0:1B with a mode byte and sends it to
registered media (70), navigation (60), Bluetooth (C9), and voice (EB) owners.
Modes 2..8 denote navigation, media, Bluetooth, climate, hybrid, telematics and
telematics information respectively. Display requests do not themselves update
the helper's stored mode. That mode update is handled separately by `0x1BB44`,
which accepts 2..8 and maps the special media value 10 hex to mode 2.

Recipient order matters. Leaving Bluetooth first notifies Bluetooth, waits five
milliseconds, notifies media, waits five milliseconds, then navigation and voice.
A Bluetooth request while already in Bluetooth instead notifies media, waits,
navigation, waits, Bluetooth and voice. From another mode, Bluetooth requests
notify media, navigation, voice and Bluetooth, in that order. Most other requests
notify media, navigation, Bluetooth and voice. Repeated media requests in mode 3
and repeated climate requests in mode 5 notify only media when the flag is zero.
The nonzero flag expands those repeated requests to the usual broadcast.

`runtime/display.c` preserves these plans, keeping logical phone and voice
recipients for future owned Homebrew modules. It does not launch factory
companions, perform a foreground switch, claim LCD/video ownership, or set sound
authority. The controller still needs to connect retained navigation and its
owned media/phone/voice components before this transaction can be enabled.

The bounded scheduler keeps observed mode independent from requested mode.
Observation requires an authorized media origin; unknown initial mode blocks
requests. The logical mode persists until a later observation or disconnection,
matching the factory's stored-mode behavior rather than inventing a periodic
refresh requirement. Epochs, one outstanding ticket, bounded local deadlines,
and nonblocking delay steps prevent accidental duplicate delivery. A completed
notification means API submission, never a hardware or foreground confirmation.
Uncertain or late completions are unknown. Disconnect invalidates observations,
cancels an unsent request or marks a submitted/in-flight one unknown, and retains
the original plan and error until explicit release. Release preserves the epoch.

`validate-display.py` passed 1,449 production ARM checks. It executes the original
display helper and original serializer for every supported current mode, target
and flag, recording exact recipient/packet and Sleep order. It also executes
the original stored-mode helper for all 256 mode bytes. OS/log, destination
lookup, send and Sleep boundaries are fixtures. Additional tests cover state
separation, epochs, delays, deadlines, failed sends, timer wrap, disconnect and
preserved failure evidence.

The original-ROM display probe verifies 98 transactions and 386 exact-byte
notifications to four synthetic component windows, with factory owners absent.
It checks recipient identity, copied packet bytes, synchronous receipt counts,
bounded sends and unchanged observed mode. Result counts are flushed and closed
before the completion marker. This is synthetic-recipient evidence, not actual
navigation/media behavior, foreground authority, camera/call priority, sound
interruption or physical hardware acceptance. The probe binary is excluded from
the development installation ZIP.
