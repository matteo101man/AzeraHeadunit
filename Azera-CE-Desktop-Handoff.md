# CE Desktop shortcut and Homebrew v10

The separate CE Desktop Access installer places AzeraDesktop.exe in DiskA3/CeAccess. Homebrew v10 adds an optional CE Desktop button beside Homebrew on the OEM Radio, Sound and Clock Setting screens, only while that file exists. Both packages are required because the OEM optional menu hook has one callback slot, already used by Homebrew.

## Install from USB

The USB contains AzeraSkyMenu-v10, PreviousVersionRemoval-v10, AzeraCEAccess-v1 and AzeraTouchRead. Old packages remain present.

1. Enter CE with the existing OEM sequence once. Keep the old Homebrew plugin unloaded during replacement.
2. Run the exact old-version remover in PreviousVersionRemoval-v10: choose NO, then confirm YES. RemovePrevious-v7 covers v7 and v7.1; use v8 or v9 for those versions.
3. Run AzeraSkyMenu-v10/AzeraMenuInstall.exe and choose YES.
4. Run AzeraCEAccess-v1/AzeraCEAccessInstall.exe and choose YES.
5. Restart normally. On Radio, Sound or Clock Setting, CE Desktop opens the existing shell. Return to Hyundai brings back the same running factory window.

The CE installer changes only its own CeAccess directory and performs exact payload readback. NO in that same installer removes its own matching helper. It leaves Homebrew installed; Homebrew hides the optional shortcut when the helper is absent. Keep the installers. Use ordinary installers from CE, not the Hyundai updater.

The launcher validates the passed OEM HWND and process ID against known screen names, creates its return control before hiding the OEM window, verifies the window was hidden, and restores it on return. It uses the existing shell and keeps OEM processes running. It refuses unsupported screens or missing shell rather than guessing. OEM keys can bring the factory window back; the helper does not fight them.

## Other diagnostic work

Homebrew v10 preserves v9 microphone rhythm and USB diagnostic logging, the honest Fuel: no data state, radio/Bluetooth controls and animations. Actual wake recognition remains unavailable: a bounded offline native Nuance trace now proves its private worker is waiting indefinitely on one object; the recognizer caller and required signal are unresolved. The private probe is not in the car package. See analysis/prototypes/nuance-wake/README.md.

Touch analysis found that Touch_Calib ignores the calibration result before saving registry points. A separate ROM registry string/numeric mismatch can relax calibration acceptance, but its live type needs checking. No driver or calibration values were changed. Run AzeraTouchRead.exe before and after a completed OEM calibration and again after restart; it saves fresh read-only snapshots to Azera-touch-results on USB. See analysis/capabilities/touch-calibration-persistence.md and touch-driver-analysis.md.

## Validation boundaries

Homebrew v10: 39 controller/UI cases, 5 standalone cases, 30 installer cases and 5 optional-button cases passed. CE Desktop Access: 22 launcher cases passed, including a refused-hide rollback, deferred timer failure and cancellation. Native emulator integration and the exact final CE installer results are recorded separately in usb-ce-access. Physical-car desktop switching, amplifier audio and microphone behavior remain unverified.

The exact final helper (SHA256 5f2e963a6f855d8a9c8e28c3da7045c418a16d75a3b1bcf7799a32850e1df91b) successfully opened the actual existing CE desktop from Radio and returned to the same OEM Radio window in the original firmware emulator. Its 31 installer cases passed against the final payload. Screenshots, phase logs and hashes are recorded in usb-ce-access/native-integration-validation.json. All21 files in the three new USB folders were read back and hash verified. The final CE ZIP is 6b8d9d0f23f56ee90b5975d8fd137803b87b27439fb6af763d7d8d2c7f1e0168; the Homebrew v10 ZIP is 7546cb5a18b985e360ed7fbc73534ff2f57af817a32a9e7d2707ee84e4f0587b.
