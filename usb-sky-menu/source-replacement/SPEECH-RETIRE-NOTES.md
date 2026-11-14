# Asynchronous SDK session retirement

speech-retire owns a separate CE worker after the coordinated controller reaches
QUIESCED. It checks matching controller/session/result epochs, no live workers,
revoked session authority, no live SDK result and a retained primary library
reference. The caller first revokes all other callback adapters and closes
capture/playback on their owner worker, retaining every provider/attachment and
callback context through this job. Those prerequisites are a caller contract;
this module does not acquire or retire microphone/speaker authority.

The worker closes the dialogue, closes the full engine in the maintained factory
order, clears the result binding and releases the extra session loader reference.
It stops at the first failed operation, records the step/status and refuses
replay or clear after partial retirement. Existing owners preserve ambiguous
SDK handles. Poll never calls the SDK and confirms actual terminal thread state
before closing a worker handle; wait/close uncertainty retains the token. A done
flag does not prove a terminal thread. The primary library, name provider and
input attachment remain held so the session loader release cannot unload code
still referenced by those objects. After the job joins, separate owner work
releases the input attachment/VAD/name/library/services/assets and actual grants.

22 production ARM checks use deterministic close/thread fixtures: scheduling
without UI calls, exact close sequence, duplicate/active guards, terminal-only
join, no replay, failure at each of four steps, uncertain wait/close retention,
known launch retry, quiescence/authority/epoch prerequisites and explicit clear.
These fixture faults are not native SDK fault injection.

The private original-ROM 299-check probe runs the production controller and
real Run/Stop/collection threads with synthetic zero ADC input, copies/closes
SDK results, performs existing fixture transitions/history/playback, then idle
quiescence. After callback revocation and closed PCM owners it launches the
production retirement job on a real CE thread. It checks dialogue/engine/result/
session ownership closed and joins before clearing job storage. Remaining
attachment/name/library/services/assets cleanup completes under retained refs.
Stable sources, resources, normal host and ROM plus full private completion and
no private exceptions are mandatory. The private EXE is excluded from the ZIP.

This module is not yet called by the main app. The app still requires prepared
backend bootstrap, callback/PCM retirement orchestration, audio/microphone
arbitration and final authority release before live activation. No spoken
recognition, populated native spoken slots, controller command delivery or
physical-car feature proof is claimed. Navigation remains excluded and startup
takeover stays disabled.
