# Active listening shutdown

This private original-ROM probe starts the production coordinated controller,
waits for at least four synthetic zero-ADC capture frames and matching returns,
then calls shutdown while LISTENING instead of normal cancellation. Shutdown
must return BUSY with callbacks still armed. Poll runs nonblocking thread checks,
launches Stop on its separate CE worker, joins Run and Stop, skips collection,
clears jobs and only then revokes session callbacks to reach QUIESCED.

The probe checks successful completed Run/Stop with no active calls or errors,
zero worker handles, EMPTY collection storage without a result handle/live
result, repeated quiesced poll/shutdown, and full input/output/dialogue/engine/
result-binding/module cleanup. Its 247 checks must pass with the exact normal
emulator, original ROM and pinned resources/source. These checks establish the
active-listening branch; shutdown after collection has started is verified separately by the
254-check controlled scheduling probe in SPEECH-COLLECT-SHUTDOWN-NOTES.md. This is not spoken recognition, microphone hardware, app
integration or physical-car evidence. SDK navigation stays excluded; startup
and factory files remain unchanged. The private EXE is never packaged for a car.
