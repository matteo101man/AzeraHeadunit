# Standalone manual brightness preference

`runtime/brightness-settings.c/.h` stores `ManualBrightness` as an exact
four-byte REG_DWORD in HKCU `Software\GMarketStandalone\v1`. Values are limited
to 0..255. It never calls a display driver, changes startup brightness, modifies
factory settings or supplies a default for a missing/corrupt preference.

The caller owns a `GM_BRIGHTNESS_SETTINGS` object. `load` reads and closes the
key; `choose` edits only its draft; `cancel` discards edits and reloads without
creating or writing a value. Explicit `save(state,value)` validates the supplied
manual value and creates the standalone key,
writes, flushes, checks exact type/size/range and matching readback, then closes.
An unchanged verified value performs no write. A missing preference remains
unavailable until an explicit Save with a valid value. Page integration and original-ROM registry
verification are separate work.

`valid` identifies a verified stored value; `draft_valid` identifies an explicit
editable selection. `dirty` means Save is needed. `result` is 0 neutral,
1 verified load/save, 2 unavailable or failure before write, or 3 unverified
after write. `error` preserves the first failing API/data error and `close_error`
independently records cleanup failure. `wrote` means RegSetValueEx succeeded,
not durable storage proof. Any later failure invalidates the accepted stored
value because the registry may have changed, while retaining the editable draft.

RegFlushKey plus readback is the implemented persistence boundary. Reboot,
power-loss durability, physical display behavior and full HGA brightness parity
remain unverified. No automatic startup hardware write is implemented.

The independent `validate-brightness-settings.py` compiles the maintained module
as ARMv4T with the CE UTF-16 ABI and executes 1,058 checks. Every 0..255 value is
loaded, saved, saved unchanged without another write and reloaded. Registry
fixtures independently check the exact HKCU path/value/type/size contract and
exercise missing/corrupt values, out-of-range rejection, API failures, null
handles, readback mismatch, primary/close error precedence, uncertainty after
write, no-write cancellation and null-object behavior. The report pins source
and producer hashes; fixture reload is not an original-ROM process-restart proof.

## Original-ROM UI fixture

`private/brightness-settings-ui-test.c` and `run-brightness-settings-native.py`
are separate, non-deployable native fixtures. Build-only compiles the probe
without starting CERF. The authorized native run uses the normal candidate app
and private brightness host/bootstrap; transport and both readiness gates must
remain zero. It seeds saved preference 77 and display level 128, verifies
Cancel leaves both unchanged, saves the last driver-verified 128, applies 144,
uses saved 128 as a draft while the independent original-DDI getter still
returns 144, then explicitly applies 128. Actual app close/reopen must reload
128. Missing, wrong-type, short/oversized and out-of-range registry cases must
remain unavailable without changing the display. The final private fixture is
restored to saved77/display128 before clean app close.

The report requires exactly the three intentional hardware setters
128/144/128 in actual SPI logs, independent getter readbacks, recorded UI states,
original driver/dispatch preservation and pre-run pins unchanged afterward.
This catches unintended startup/loading/Use-saved hardware writes. It pins the
normal app/build metadata, private host/build metadata, bootstrap, producer,
probe, boot harness and all app/host sources. Successful build-only is not a
native pass; actual native reports are produced only by the serialized run.

The refreshed original-ROM UI run passed mask `3FF` with unchanged pinned app,
probe and host sources. Actual SPI evidence contains only setters 128/144/128,
and all recorded transport/readiness values remain zero. It verified Save,
draft-only Use saved, explicit hardware Apply, real app restart and five
missing/corrupt-value refusals. Invalid Use saved has a distinct unavailable
preference message; it does not falsely request another hardware query when
the driver value is already verified. The parent manually reviewed the saved
128 and invalid-preference page captures. These private software-path checks
do not establish power-loss durability or physical display acceptance.
