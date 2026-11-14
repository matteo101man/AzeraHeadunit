# Car feedback: Bluetooth and Homebrew status timing

Inputs are preserved in `analysis/device-results/car-feedback-20261007-bluetooth-latency/` with a SHA256 manifest. Vehicle file dates are unreliable; the runtime tick timestamps establish order within each session.

## Audio selection

Runtime2 records two source requests that time out after roughly six seconds with radio authority1 unchanged. The third request at123639ms is followed by confirmed Bluetooth authority32/music1 at128165ms (4.526seconds). This proves a real selected Bluetooth source, but the logs alone do not establish which concurrent user/OEM action caused the successful change. A connected music profile is distinct from the selected amplifier source. Homebrew sends the same factory C9/01 source request, then waits for the actual source getter; it cannot truthfully select the source in its own UI before Hyundai confirms it.

Repeated taps while pending do not send repeated requests, and already-active Bluetooth sends none. The updated UI says Connecting while pending and Bluetooth music active after confirmation.

## Previous and next

Four car taps send C9/52 previous/next requests within12–28ms. Execution through original PComH and Bluetooth ARM handlers proves these packets match the factory Phone Music buttons and generate the same internal press/release sequence. Nine original ARM cases cover matching routes and receiver rejection conditions.

All ten saved-phone snapshots have both relevant playback capability bytes zero. The original Bluetooth receiver also checks readiness/busy/profile state before sending a module playback command. Saved bytes do not prove live values, so this is a plausible explanation rather than a diagnosed live rejection. No new command packet or private readiness override is justified.

New skip logs record target PID, send return and duration; delivery is not reported as song-change success. Compare the same phone/song using factory Phone Music skip buttons when Homebrew skips fail. That determines whether this is specific to Homebrew or the factory connection too.

## Responsiveness

Twenty-nine observer-to-next-logged-state pairs have median276ms and range30–687ms. These are logged polling updates, not screen render or end-to-end transport measurements. The old fallback poll is240ms. One physical volume burst causes at least19 synchronous USB log writes/flushes in576ms. Another interval shows10.7seconds between Homebrew deactivation and restoration. Their individual causes cannot be separated from these logs.

The new implementation queues runtime log lines in bounded RAM and performs file work on one background thread. A stalled USB cannot block status enqueue; overflow is counted instead. OEM events schedule one coalesced status refresh after normal OEM dispatch. Missed-event fallback is120ms. The existing foreground restoration checks also run on the UI timer, restricted to the same verified OEM Radio/Sound/Clock targets.

New queued-age diagnostics make the next car comparison measurable. The software improvement removes known extra work/waiting; actual car latency is still unmeasured. Bluetooth controls now appear only for the actual Bluetooth audio source, so a connected background phone no longer replaces radio seek.

## Other returned logs

Mic sample summaries show no dropped buffers; private recognition reports zero state errors, one wake and no exact actionable commands in this session. Splash automatic launch is present, but one runtime explicitly fails to find the exact foreground Caution within its bounded wait. Those observations do not establish successful splash replacement or complete voice-command recognition.
