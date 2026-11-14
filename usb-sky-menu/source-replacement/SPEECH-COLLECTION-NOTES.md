# Asynchronous voice result collection

speech-collection owns a reusable turn record and slot scratch off stack. A
serialized owner starts it only with a matching successful JOINED Run/Stop
worker, zero live thread handles and matching result/session/epoch. It copies
the thread adapter, launches a new worker and returns ACCEPTED. All SDK result
creation, choice/slot reads and result close execute on that worker through the
maintained turn collector. Poll uses the nonblocking thread adapter and requires
actual terminal thread state before closing the handle and exposing completion.

The UI may inspect the owned turn after JOINED; it must not read while ACTIVE.
Collection storage, result, session/module, control gate and thread adapter
context remain pinned through join. The prior Run/Stop worker record may be
cleared after launch because the adapter is copied, but its session remains
pinned. Duplicate starts and active clear are refused. Init is only for new
storage. Uncertain thread wait/close retains the token and UNKNOWN; uncertain
SDK ownership remains UNKNOWN even after a known terminal thread is closed.
Known SDK failure is returned after join; unsupported recognized choices remain
distinct via turn disposition. No forced termination or command dispatch occurs.

14 compiled ARM checks use deterministic turn/thread fixtures, covering owner
versus worker calls, completion before thread termination, duplicate launch,
active clear, stale result, unjoined recognition worker, launch retry, uncertain
wait/close, unknown SDK ownership, known SDK failures and completed clear.

The private original-ROM collection probe uses real CE Run/Stop and collection
threads, synthetic zero ADC input, maintained result create/copy/close, fixture
transitions/history/playback and full engine/module cleanup. Its 294 checks must
all pass with pinned sources, resources, host and ROM and no private exceptions.
The private test EXE is excluded from the development ZIP. This does not prove
spoken recognition, populated spoken slots, microphone hardware, controller
command delivery, main-app integration or car feature parity. Navigation stays
excluded and startup takeover stays disabled.
