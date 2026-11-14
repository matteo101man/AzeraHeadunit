# Shutdown with a live result collection thread

The private original-ROM probe uses the production coordinated voice controller
and real CE Run/Stop/result-collection threads. Synthetic zero-ADC capture is
cancelled after four frame leases/returns. The private thread-start adapter
parks only the third thread, before its production result-collection task,
on a manual-reset CE event. This is a scheduling fixture, not a replacement
SDK or manufactured result. The native SDK task runs unchanged after release.

The probe confirms the controller is COLLECTING and the collection thread is
live via zero-timeout WAIT_TIMEOUT. Shutdown must return BUSY without revoking
callbacks or executing the parked SDK task. Subsequent poll remains BUSY and a
new start is rejected. Releasing the event lets the real SDK create a result,
copy its choice/slots and close the result. The wrapper records READY/error-free
collection before thread return, so the terminal join cannot erase that proof.
The controller must then join, discard the owned frame, revoke callbacks and
reach QUIESCED. Full capture/playback/dialogue/engine/result-binding/module
cleanup and repeated quiesced operations follow.

All 254 checks must pass with pinned sources/resources/normal host/original ROM,
actual private completion and no private exceptions. The controlled scheduling
point exercises an outstanding collection thread before SDK calls; it does not
force shutdown inside a particular SDK getter. Uncertain SDK/kernel operations
remain covered by ARM fixtures, not by native fault injection. Native SDK result
ownership and CE thread lifetimes are tested; recognized speech, populated
spoken slots, main-app activation, hardware microphone and car feature parity
are not proven. Navigation remains excluded. Factory startup/files are preserved
and the private EXE is excluded from the development ZIP.
