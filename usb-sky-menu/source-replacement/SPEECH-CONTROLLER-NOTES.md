# Coordinated asynchronous voice lifecycle

The speech controller owns recognition and result-collection job storage, binds
a prepared live session/result and copies the CE thread adapter. Owner APIs are
serialized and storage remains off stack through every join. All concurrent
voice activity must go through this controller. The app must hold engine,
session/result, audio input/output and control gate until the controller reaches
QUIESCED. Engine initialization and final SDK teardown stay on an owner worker.

Start transitions IDLE to LISTENING and schedules Run. Cancellation queues Stop
on its separate worker. Poll advances only after both terminal-handle joins,
then schedules result collection on another worker and waits for its join.
READY exposes owned collection.turn, including supported or unsupported
choice disposition; acknowledge erases the frame and returns to IDLE. A new
recognition job is refused while listening, collecting or awaiting acknowledgment.
Known no-worker collection-launch failure retries without replaying Run.

Shutdown prevents new starts, requests cancellation during listening, and waits
for active workers. After listening joins, shutdown skips result collection.
If collection already started it joins before discarding the owned frame.
Only then does it clear known job storage and revoke session callbacks to reach
QUIESCED. No blocking SDK call, thread wait or SDK teardown runs in owner poll
or shutdown. Uncertain worker lifetime remains UNKNOWN and cannot be acknowledged,
restarted or quiesced through guessed cleanup. Changed session epochs are retained
as UNKNOWN. Init is only valid for new storage, never an existing live binding.

24 production ARM checks use deterministic worker fixtures to verify exclusivity,
automatic collection after joins, owned READY/acknowledge lifetime, launch retry,
shutdown while idle/listening/collecting, deferred revocation, skip/discard result
behavior, stale epochs, known failures and uncertain-worker retention.

The separate private original-ROM probe requires all 295 checks to pass with
pinned source/resources/normal emulator/original ROM. The production controller
starts real CE Run/Stop workers, observes synthetic capture leases, cancels,
automatically launches and joins real result collection, verifies SDK ownership
closed, refuses overlapping jobs, acknowledges copied results, then later
quiesces from idle before the established engine/module cleanup. Fixture-valued
transitions/history/playback remain separate from spoken recognition. A separate 247-check original-ROM active-listening shutdown probe now
verifies real CE cancellation and joins, skipped collection, deferred callback
revocation and full cleanup. See SPEECH-SHUTDOWN-NOTES.md. A separate 254-check original-ROM test now verifies shutdown with a live
collection thread parked at a controlled pre-SDK scheduling point, then native
SDK collection/result close, terminal join, frame discard and callback revocation.
See SPEECH-COLLECT-SHUTDOWN-NOTES.md. Native faults or shutdown inside a
specific SDK getter remain untested; ARM fixtures cover uncertain operations. No main-app activation, controller command delivery,
recognized phrase, populated spoken slots, microphone hardware or car feature
parity is claimed. Navigation remains excluded and startup takeover is disabled.
