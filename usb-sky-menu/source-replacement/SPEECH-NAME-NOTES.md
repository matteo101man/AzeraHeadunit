# Speech SDK dialogue-name binding

`runtime/speech-name.c` binds `lhs_pakDlgBorrowName` separately from the original
ten creation/cleanup exports. It requires a ready primary library and empty
engine before binding, an absolute DLL path and a nonzero session epoch. A
second `LoadLibraryW` reference must identify the same opaque CE module as the
primary library. A mismatched module or missing export is refused and its
reference released; uncertain release retains the module in unknown state.

The original SDK export 0x1000475c accepts a dialogue handle in r0, gets its
component from handle + 4 and invokes a vtable getter after an adjustment from
vtable + 0x20. The factory wrapper 0x42e40 passes that argument unchanged and maps
a null name to `<null>`. 17 original ARM cases execute the retained export and
wrapper with fixture component/vtable/getter objects; this does not create a
real engine. An additional case executes factory callback 0x41700 through its
name call, proving it loads context[0] as that argument. The earlier fixture
variable ROOT_HANDLE was misleading: those fixtures never proved an engine
root could be passed. Fabricated handles and engine roots must never be passed.

The maintained provider returns GM_OK plus a borrowed SDK name (possibly null)
only for a fully ready engine at DONE with a tracked VDE and root, no orphaned state,
and the same live library/owner/module. Invalid owners stop the caller without
invoking the export. A separately bound current-dialogue provider must return
GM_OK and an actual owned, live SDK-created dialogue token. Name lookup passes
that token to the export; it never substitutes the root or VDE. Missing sources,
wrong epochs, zero tokens and provider failures refuse native calls. The provider
must serialize ownership through the name call and retire before SDK release.
The generic name API returns status plus name, so a
binding failure cannot become a successful `<null>` dialogue. Copy returned
name bytes immediately; never release SDK name memory.

The provider's loader reference keeps code loaded even if the primary library
closes. That reference does not own engine objects or callback memory. All
owners and calls must serialize on one worker; caller must revoke generic
callbacks and this provider before closing the engine. Provider close requires
revocation and an empty engine with all tracked handles/assets released.
Failed unload retains unknown ownership and is not retried. Keep context
memory alive until every SDK/generic reference ends; do not reinitialize or
reopen that memory earlier. Epoch coordination with the generic owner is still
a composition responsibility.

37 maintained ARM checks cover module identity, exact export, dialogue signature,
owner phases, valid null returns, library changes, loader/export/unload faults,
reference cleanup, revocation and no double unload. The original-ROM CE probe
passes 42 checks over three rounds, including actual repeated loading of the
original SDK and dependencies, export resolution, guards, primary-library
close while the second reference remains, and final provider close. Exact
completion: `PASS name native binding T42 S0 E0 K0`. It never calls the SDK
name function with synthetic engine state; native name invocation is explicitly
false in the report.

The runner uses the exclusive host lease and seals current ROM, executable,
source, producer, dependency bytes and private completion/exception evidence.
The probe executable and original DLL fixtures are excluded from the ZIP.
The separate session probe now verifies native name borrowing while an owned
phone main-menu dialogue is live. SDK threading, notification sinks, controller
integration and physical readiness remain pending. The main application does not use this provider yet.

The root-only native experiment exposed a real SDK null-component fault at
speechpak_hyundai_api.dll + 0x4764 when the getter received an engine root.
That was a wrong-handle bug, not proof that waiting for VDE would make the root
valid. The provider now refuses even READY engines unless an owned dialogue
source is bound. Native root/PPL probes verify refusal without invoking the
getter. Native VDE and phone-dialogue construction now pass separate probes.
The session provider lends the actual SDK-created phone dialogue token, checks
the exact DialogMainMenu name, then closes that dialogue before engine shutdown.
See `SPEECH-SESSION-NOTES.md` for 226 native checks and remaining execution limits.
