# CE USB configuration selection progress

`carplay-ce/ce-config.c/.h` now provide an exact Apple VID/PID/release scoped
CarPlay configuration preference and recoverable restoration. They use the
original USB stack's enumeration setting, rather than sending a raw
SET_CONFIGURATION behind CE's cached interface/pipe state.

Original `usbd.dll` export HcdSelectConfiguration at C06312C4 reads DWORD
`bConfigurationValue` from LoadClients keys. Its path builder at C0634200 and
group formatter at C0633ED0 establish the decimal device/release scope:
`Drivers\USB\LoadClients\1452_<PID>_<release>\Default\Default`.
The function matches the requested configuration **value** against 32-byte
native configuration records and returns the matching descriptor **index**.
There is still no selection method in USB_FUNCS for changing a live device.

The new manager writes a checksummed recovery record under its own scoped
`Drivers\AzeraCarPlay\Config` key and calls RegFlushKey before changing the
preference. It preserves an absent or existing value (type and up to64 exact
bytes), serializes cooperating callers, refuses corrupt recovery data and
foreign preference edits, supports repeated enable/restore and retains recovery
after ambiguous failures. It never deletes a USB registration key, changes its
DLL, registers a driver, resets a device or enables CarPlay on startup.
CE's selector is model/firmware scoped; it cannot distinguish phone serials.

Evidence:

- `python carplay-ce/tests/validate_ce_config.py`: actual adapter ARM code plus
  **original** usbd.dll ARM selector, with explicit registry/mutex/string API
  fixtures. Configuration6 resolves at indexes0/1/4; missing values and different
  PID/release fail. Six prior-value shapes round-trip through process restart.
  All25 injected enable/restore registry failures recover from flushed-state
  restart, including failure to flush an existing journal. Foreign edits and
  corrupt/oversized records are refused.
- `python carplay-ce/tests/run_ce_config_native.py`: actual CE registry adapter
  passes all10 recorded fields in the original-ROM emulator, including restored
  absence, prior DWORD4, repeated enable, conflict handling and cleanup.
  Run `analysis/prototypes/usb-startup/carplay-config-1794638448963263000`.
  The probe reaches terminal completion without private exceptions/fatal errors.
  Its private identity is PID12AF/release7FFE; no physical registry was modified.
- **Native selector loading failed**: LoadLibraryW and LoadDriver reject original
  usbd.dll in this probe process with error193. The report explicitly records
  originalSelectorNativeTested=False. The actual original selector ran only in
  the separate ARM fixture, not through that native probe's loader. The later
  isolated MUSB/HCD tests now exercise the selector naturally during native
  enumeration and controlled re-enumeration; see `STATUS-carplay-hcd.md`.
- `python carplay-ce/verify-config.py` validates current sources and proof hashes.

Read-only Ghidra export script and135-function corpus (94 unwind seeds, no
missing seeds) are under `analysis/carplay-research/ce-usbd/`.42 functions have
semantic warnings; HcdSelectConfiguration itself has none. Decompiled output is
an approximation; the selector's actual machine code is the ARM test target.

Later progress: the isolated HCD test now exposes configuration6 with the vendor
request, closes its control-transfer context, resets/re-enumerates through the
original HCD and confirms native active descriptors. Next open independent
usbmux and NCM bulk pipes with retained cancellation ownership and exercise
pending-transfer disconnects. That full lifecycle is not supplied by this
preference manager or the lab-only HCD probe.
NCM/IP, iAP2, valid accessory authentication, video/audio/touch integration and
an actual iPhone CarPlay session remain unfinished. Normal app and sealed lab
package are unchanged by this unit. Keep the overall goal active.
