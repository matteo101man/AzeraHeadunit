# Voice worker lifecycle

The reusable speech-worker module schedules blocking Run and Stop on separate
workers through an injected thread adapter. Owner start/cancel/poll/clear calls
are serialized. Poll never invokes a blocking SpeechPAK call or waits for a
thread. Cancellation before Run enters is queued; a known control-thread launch
failure leaves the request pending for a later poll. A completed Run can win the
race with Stop, which may then return BUSY.

A thread adapter must guarantee start returning NULL means no thread started;
poll returns BUSY while alive and OK only after actual terminal thread state;
close returns OK only after releasing a confirmed terminal handle. The production
CE adapter uses CreateThread, WaitForSingleObject(handle,0), and CloseHandle.
It rechecks terminal status before closing. WAIT_TIMEOUT maps to BUSY; all
unexpected statuses or failed closes are UNKNOWN. It is used in the private
emulator probe; main-app activation remains pending.

Storage, session, bound control gate and adapter context outlive both workers.
No forced termination or speculative cleanup is available. Uncertain wait or
close results retain the thread token and UNKNOWN job; SDK lifetime uncertainty
also prevents replay and clear. Init applies only to new storage, never a live
job. Clear requires joined known workers. Join readiness does not execute SDK
result collection on the UI; that blocking work still requires a separate
owner worker and shutdown integration.

28 compiled ARM checks execute production scheduling and join code against
explicit deterministic session/thread fixtures. They cover queued cancellation,
launch retry, Run and Stop joining in either order, done-before-terminal,
duplicate/replay refusal, uncertain handle retention, stale completed state,
and the Run-before-Stop race. These deterministic checks are not OS-thread or recognition proof. A separate
13-check ARM CE adapter suite tests exact thread entry arguments, zero-timeout
waits, null entry/handles, timeout, unexpected wait statuses, terminal recheck
and CloseHandle failure.

The private original-ROM worker probe passes 291 checks using the production
CE adapter and real CE Run and Stop threads. It waits for synthetic capture
leases before requesting cancellation, polls both thread handles to terminal
state, refuses duplicate starts, clear while active and stale cancellation,
then collects and closes an SDK result. The existing transition, history,
fixture playback and engine/module cleanup sequence also passes. Sources,
resources, normal host and original ROM are pinned; full completion and no
private exceptions are required. The report distinguishes synthetic zero ADC
input and fixture-valued playback from speech recognition and controller
commands. No microphone hardware, recognized phrase or populated spoken slots
are proven. The private probe executable is excluded from the development ZIP.

Standalone collector.c defines AZERA_STANDALONE and excludes the legacy
voice_open initialization in ui/scene.c. Audio/microphone authority, recognized speech,
controller command dispatch and UI lifecycle integration
remain pending. Navigation remains excluded; factory files and startup stay
unchanged.
