# Controller worker transport integration

The maintained CE runtime now composes MIM transport, bootstrap, lifecycle and
command processing on its worker. The normal application calls start mode 0,
which never opens MIM. Explicit mode 1 is exercised by the emulator-only
controller probe. It is not exposed through UI, command IPC or startup activation.
The probe executable is excluded from the installation ZIP.

Before opening, the worker enumerates processes and refuses the original media,
controller, Bluetooth, voice, CD, XM/satellite and ISV owners. A missing snapshot
API or failed first enumeration also refuses ownership. The named MIM owner
mutex and the driver's exclusive channel open remain independent guards.
No factory process is closed or killed. These checks do not replace a complete
startup contract; production activation must prevent old owners launching later.

The worker opens the retained driver, starts the private reader, attaches the
bounded initial bootstrap and sends ALIVE/ACC initialization packets. After that
handoff and an internal media-ready event, it submits the recovered three-query
sequence E0:85, D0:49 and E0:0A. The normal UI signals its event only after window
creation succeeds; normal mode still leaves transport disabled. See
`STATUS-INIT-NOTES.md` for the precise partial-initialization contract.
ReadFile, WriteFile, process enumeration and driver cancellation/close execute
outside the UI snapshot/command mutex. Parsed packets and write completions enter
the core under that mutex. Transport status and error are copied under it.
The worker polls the reader's bounded ring every 20ms in explicit transport mode.

Driver faults, failed/short writes and bootstrap timeout close the connection and
invalidate core observations without automatic reopen or retry. Unknown close
outcomes retain the driver/reader context and cannot report a clean runtime exit.
The main thread allows 3.5 seconds for a worker that may join its reader for up to
two seconds. Full shutdown notifications, storage persistence, and recovery of
unknown driver close outcomes remain outstanding; no acceptance is claimed.

`run-controller-native.py` passed against the unchanged original ROM and driver
with a synthetic MCU peer: ownership preflight, driver open/read, bootstrap and
lifecycle handoff, competing driver-owner rejection, queued status handling,
volume remaining unavailable, cancellation/close, and independent reopen.
`run-native.py` additionally checks normal-app transport disabled, bootstrap and
lifecycle detached, and zero transport error through the version 1 discovery ABI.
Queries 8401/10..13 return independent scalar observations of transport enum,
bootstrap phase, lifecycle phase and transport error. They do not form a coherent
multi-field snapshot bracketed by the UI state's revision; a diagnostic client
must allow intervening worker transitions. Transport attached is not hardware initialization or functional
readiness. All physical acceptance and later initialization/arbitration are pending.

`validate-controller.py` now executes the integrated ARM worker, ownership
preflight, MIM backend and core with CE API/scheduling fixtures. Its 83 checks
cover startup refusal, missing APIs, competing owners, port/thread creation
failure, short/failed write, missing handshake responses, disconnect, core-lock
contention, failed close, reader-join timeout and disabled normal mode. They also
verify media readiness gates the three status requests, exact ordered submission,
and failure or short write during the query sequence closing without retry. Checks
also assert no driver/process IO under the UI mutex, no inferred readiness,
no automatic resends, and retained contexts on unknown close outcomes.
The completed receive queue is populated by the fixture; these checks are not
proof of concurrent reader timing or physical hardware behavior.

These tests exposed and fixed logical shutdown retaining old observations and
bootstrap state after a successful driver close. Worker shutdown now disconnects
the core in both successful and unknown close cases. Short successful writes use
a local invalid-data classification (13), rather than reading stale last-error;
reader join timeout preserves timeout (1460). Unknown remains an outcome, not
confirmation that a hardware operation failed or completed.
