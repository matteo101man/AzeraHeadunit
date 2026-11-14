# Media-ready status requests

Original UComH media registration routine `0x17648` invokes the recovered query
serializer `0x14C38` and write path `0x1A214`, submitting these application packets
in order: `E0 01 85`, `D0 01 49`, `E0 01 0A`. Its subsequent copied media
notifications include the current ACC byte and any saved four-byte power event.
Those original notifications are differential-test evidence; this module does
not implement the complete factory notification routing or retained libraries.

`runtime/status-init.c` implements only the ordered query transaction. The CE
worker starts it after bootstrap handoff and Homebrew's internal media-ready
event. That event is emitted after the standalone window opens successfully.
The explicit integration probe emits the same event itself. Normal app mode
does not open the hardware transport or send the requests.

The transaction uses a fresh epoch, one outstanding ticket and a bounded local
deadline. Each exact three-byte completed driver write advances one ticket.
Failed, short or timed-out submissions produce unknown outcomes with no retry.
Disconnect cancels an unsent transaction or marks a partially submitted one
unknown. Detach preserves the epoch so old completions cannot advance a new
transaction. Driver I/O remains outside the UI command/snapshot mutex.

Submitted means three successful driver submissions. It does not mean firmware
accepted the requests, query responses arrived, libraries initialized, or a
feature is operational. Existing receive parsers handle supported packets
independently; these queries supply no invented response correlation. Both full
hardware and initialization readiness remain false.

`validate-status-init.py` passed 97 compiled ARM checks, including execution of
the original registration routine and serializers for both window flags and
saved-power combinations. Destination lookup, state-name, OS/log and output
boundaries use fixtures. `validate-controller.py` passed 83 integrated worker
checks, including the media-ready gate and mid-sequence write failures.
The original-ROM controller probe also completed all three queries on the
original MIM driver with a synthetic MCU peer and no factory application owners.
None of these results establishes physical hardware or full initialization.
