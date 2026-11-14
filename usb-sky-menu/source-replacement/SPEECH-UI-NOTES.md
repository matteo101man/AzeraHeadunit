# Standalone voice UI connection

The actual standalone collector now compiles the maintained voice controller,
Run/Stop workers, CE adapter and result collection owners. runtime/speech-ui.c
owns the controller on the UI thread and accepts only an already prepared
session/result binding after controller initialization/hardware readiness.
Audio/microphone authority and prepared-engine bootstrap are still required;
no current startup path calls the binding. No library construction, audio-route
acquisition or microphone capture occurs because of app startup or a voice tap.

The central portrait tap requests voice through the maintained controller.
Without a bound backend it reports Voice unavailable: initialization pending.
With a future valid binding it requests start, cancels LISTENING on another tap,
and requires acknowledgment of READY before another start. READY command
interpretation and dispatch remain pending; UI polling does not report a copied
choice as an executed command. Status discovery fields 14/15 expose current
voice phase and last request/poll status on the same UI thread. Field 16 is a
saturating request count, so native tests verify an actual handler invocation
instead of relying on an unchanged UNAVAILABLE value.

The timer polls nonblocking worker lifecycle. Ordinary Close, Escape and
WM_CLOSE use the coordinated shutdown request. A live job defers window
removal until QUIESCED; no SDK calls or worker waits occur in the UI event.
After the message loop ends, a bounded owner drain protects unusual destruction
paths and retains live storage on uncertain/timeout state. Prepared-engine
teardown on a separate owner worker is still needed before enabling a live
backend. That path must also implement real audio/microphone authority and
handle all startup failures. The unbound default path owns no SDK resources.

AZERA_STANDALONE selects a dedicated branch of voice-bridge.c that excludes
the old shared-memory AzeraVoice.exe listener, wake claims and PCM forwarding.
The overlay branch remains source reference only. No legacy private-listener
launch path appears in the compiled standalone executable.

The updated original-ROM app probe checks phase EMPTY/status UNAVAILABLE before
and after an actual central portrait tap, preservation of absent factory owners,
standalone window/IPC/replay/readiness, singleton and clean close. The main app
is still unbound in that test. Existing native voice controller/active-shutdown
probes prove live SDK behavior separately; they do not prove the live app
binding or close-deferral branch. Updated embedded maintenance payload is tested
in ARM fixtures and actual private CE staging/recovery operations. No full HGA
voice feature or physical-car acceptance is claimed. Navigation remains excluded
and startup takeover is disabled.
