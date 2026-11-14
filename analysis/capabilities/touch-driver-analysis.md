# Original touch driver and coordinate path

This is static, read-only analysis of the recovered firmware. No driver, registry, calibration file, ROM or emulator state was changed. ROM defaults are distinguished from the current car calibration. The parent investigation owns the calibration launcher and persistence tests.

## Binary identity and interface

All three binaries below are recovered PE ARM/Thumb, machine `0x1C2`.

| Binary | Bytes | SHA256 |
| --- | ---: | --- |
| digen_touch.dll | 12800 | c817a34c4f42e28f24d9dba3e96fbb8decd17da39caea68c45f893a51ef973c9 |
| ddi.dll | 275456 | b200e847bb93afa147e78748de043b2e6e56243ac269d6143126c0384bf0f241 |
| Touch_Calib.exe | 5632 | b245e4105b451cfc2bdafa20559402edbe5bbb6931568952a57ae70aa95e0ce9 |

Paths are `analysis/firmware/os-extracted/fs/Windows/`. Preferred bases are `0xC0840000` for digen_touch.dll, `0xC08E0000` for ddi.dll, and `0x10000` for Touch_Calib.exe; addresses below are preferred VAs, not runtime pointers.

digen_touch.dll imports COREDLL ordinals, resolved against the recovered COREDLL export list: GetEventData1527, RegOpenKeyExW461, RegQueryValueExW463, RegCloseKey455, GetTickCount535, WaitForSingleObject497, WaitForMultipleObjects498, CreateThread492, CeSetThreadPriority621, ExtEscape1182, GetDC262, ReleaseDC263, EventModify494, InterruptInitialize627, InterruptDone628, InterruptDisable629 and synchronization APIs. It contains no imported pressure/ADC/SPI getter.

Its nine named exports are TouchPanelCalibrateAPoint `C0841684`, TouchPanelDisable `C0842D58`, TouchPanelEnable `C0843204`, TouchPanelGetDeviceCaps `C0842C50`, TouchPanelPowerHandler `C0842D48`, TouchPanelReadCalibrationAbort `C0843040`, TouchPanelReadCalibrationPoint `C0842E78`, TouchPanelSetCalibration `C084186C`, TouchPanelSetMode `C0842CBC`. ddi.dll imports SetEventData and serial ReadFile/CreateFileW in addition to display APIs; these are actual producer interfaces, not inferred from filenames.

## Actual transport into touch input

The touch DLL creates an event and passes its handle to display ExtEscape **0x18A97** at `C08430CC..30E8`. ddi.dll handles that escape at `C08E4968..498C`, requires a four-byte input containing the handle, and stores it in the display object at +0x160.

Two original hardware paths converge on this same event:

* DDI initialization tries **COM8:** with read/write access at `C08E7238..725C`. Success logs `Remote touch init`, configures baud 0x9600 (38400) at `C08E72A4..72B4`, and uses LCD MCU serial messages. Reader `C08E3FB0` requests four bytes, requires exactly four for touch packets, accepts tag **C1 down / C0 up**, assembles the remaining bytes, calls SetEventData at `C08E4058`, and signals the registered event. Bad lengths log explicit touch-up/down frame errors. These packets are LCD MCU transport, not Bluetooth COM4.
* If COM8 open fails, the original DDI logs `Normal touch init` and initializes its SPI/interrupt path (`C08E735C..7468`, SPI IRQ request literal0x41). The original thread `C08E3BBC` obtains a packed message through `C08E3B20`; `C08E3BFC..3C8C` accepts the same C1/C0 tags and writes/signals the same touch event. The normal controller setup is `C08E3CBC`. Its analog hardware behavior and any MCU-internal pressure threshold remain outside the decoded touch ABI.

The currently active physical path cannot be determined from static code alone. Read-only evidence of the initialization log or COM8 device mapping would settle it. Do not open COM8 from a diagnostic or change its settings: the original display driver owns that transport.

At `C0841350`, GetEventData returns the packed message. X and Y are extracted as **10-bit raw coordinates**; tag C1 yields flags3 (valid/down), other tags yield flags1 (valid/up). The decoded formulas are `x=((word>>8)&255)|((word>>12)&0x300)` and `y=(word&255)|((word>>8)&0x300)`. There is no pressure value passed through this interface.

## Filtering, calibration and scaling

The normal input thread starts at `C084269C`. While a contact is active, `C0842774..27A4` compares the latest raw coordinate with the previous retained coordinate. When **both |dx|<6 and |dy|<8**, it retains the preceding coordinate. This is a movement deadband; it can suppress small movement and retain an earlier position during a tap, but cannot create a pen-down signal that the producer never supplied.

While down, the thread switches its event wait timeout to **100 ms** at `C08427E4..27F4`; when up it waits indefinitely. The timeout path reuses retained coordinates (`C084275C..2768`). This is not evidence that the physical panel samples at10Hz: the event can wake the thread earlier.

Calibration acquisition has separate behavior at `C0842834..299C`: it follows a stable contact, resets its candidate on raw displacement exceeding20 on either axis (`C0842904..291C`), and completes after approximately **1500 ms** (`C08428D8..28E8`) or sufficient samples when the contact ends (`C0842950..2964`). These values should not be confused with normal UI tap duration requirements.

`TouchPanelCalibrateAPoint` at `C0841684` uses six stored affine coefficients and a shared divisor: both outputs depend on both raw X and raw Y. It multiplies the numerator by4 before signed division, giving **quarter-pixel coordinates**. Negative results are clamped tozero. If no transform is installed, it passes through raw X/Y. The normal delivery path calibrates when flag4 is absent (`C08429C0..29EC`), clips against screen dimensions multiplied by4, and invokes the original GWES callback at `C0842AB4..2ABC`. The optional ISVAgent diagnostic messages421/422 divide both coordinates by4 (`C0842A7C..2AF0`). Applications receiving GWES mouse messages must not apply the driver affine transform or divide by4 again.

The quarter-pixel convention is independently documented in Microsoft's [TouchPanelCalibrateAPoint CE reference](https://learn.microsoft.com/en-us/previous-versions/windows/embedded/aa448197(v=msdn.10)).

Device capabilities helper `C0841498` reports five calibration points. For sample-rate index0 it writes 150,150,90 into the output fields (`C08414F8..1508`). This is a capability response, not proof of actual hardware frequency. The low-level set-mode helper at `C084151C` simply logs and returns success; do not assume requesting a higher reported rate changes sampling. Microsoft's [CE device-caps reference](https://learn.microsoft.com/en-us/previous-versions/windows/embedded/aa448200(v=msdn.10)) distinguishes sample-rate and calibration-point queries.

## Registry defaults and a calibration acceptance mismatch

Recovered `Registry/default.hv`, HKLM `HARDWARE\\DEVICEMAP\\TOUCH`, contains:

| Value | Actual type | ROM value |
| --- | --- | --- |
| DriverName | REG_SZ | digen_touch.dll |
| InitialSamplesDropped | REG_DWORD | 2 |
| PenUpDebounceMS | REG_DWORD | 40 |
| PenGPIO | REG_DWORD | 24 |
| SPIAddr | REG_DWORD | 0 |
| CalibCheck | REG_DWORD | 1 |
| MaxCalError | **REG_SZ** | **"6"** |
| CalibrationData | REG_SZ | 421,405 185,180 189,635 661,640 656,177 |

These types/data were decoded directly from individual hive records, not deduced from adjacent printable strings. InitialSamplesDropped and PenUpDebounceMS are present in the hive but are not named/queried by digen_touch.dll. Their consumption by GWES or another component has not been verified; proposing changes based only on their names would be premature.

There is a concrete mismatch in the calibration validator `C0841740`: it initializes a numeric MaxCalError slot to5, opens the touch key, then reads **four raw bytes** through RegQueryValueExW into that slot (`C0841784..17AC`). It does not parse a string or validate the returned type. At `C084183C..184C`, it squares this numeric slot and requires maximum squared point residual strictly below that square. Therefore an unchanged ROM REG_SZ "6" supplies bytes `36 00 00 00`, interpreted as numeric **54**, not6. This can accept a calibration with considerably larger point residuals. It is an acceptance threshold, not touch-pressure sensitivity. A live registry type/value is required before claiming the car currently experiences this exact mismatch.

Original calibration data and files were preserved. Parent inspection reports current car `calib.cgf` has header82, file length86 and UTF16 points `509,568 220,236 219,800 806,815 809,286 `, which differ from ROM defaults. Treat that current file as the relevant starting evidence. Parent separately established that OEM Touch_Calib ignores TouchCalibrate's return before saving the registry value, so a failed/cancelled calibration can resave old values; its persistence report owns that evidence.

## Safely evidenced improvement paths

First separate three failures with read-only measurements: (1) no down/up event atall, (2) consistent spatial offset/scaling in emitted coordinates, (3) valid coordinates that do not activate the custom app. Test the same point and duration in factory UI and homebrew UI. Keep the current calibration files/registry value and compare before/after a completed OEM calibration; cancellation or success-dialog appearance alone does not establish new points were stored.

For software-side improvement, inspect actual GWES mouse coordinates against displayed targets before changing a driver. Correct app client/screen coordinate mapping and hit regions can improve UI activation without altering firmware; parent owns that app investigation. Small motion can be affected by the confirmed raw deadband. Driver-level experiments would require paired raw/calibrated event traces and an isolated reversible test, not an unmeasured reduction of all filtering.

The MaxCalError type mismatch is a specific candidate for future calibration validation repair only after verifying the live type/data and reproducing residual acceptance. Changing it blindly could reject calibration or interact with OEM saving behavior; no change was made here. Raising sample-rate settings is not currently a supported fix because the verified set-mode helper does not change hardware.

If misses also occur in OEM UI and no corresponding down/up event is produced, changing screen affine coefficients cannot restore the missing contact. Hardware/controller/contact issues remain plausible, but are not diagnosed by these binaries. The present evidence does not identify a defective digitizer, cable, or pressure sensor. An emulator's synthetic clicks likewise cannot validate physical touch sensitivity or MCU sampling.

## Supplement: five target order and saved-data consistency

The exact target helper `C08413B8..1490` receives index at struct+0, width at+4, height at+8, and writes targetX/Y at+C/+10. It halves the **supplied width** first (`C08413C8..13CC`), but does not halve height. For positive dimensions define W2=floor(suppliedWidth/2), xInset=2*floor(W2/10), yInset=2*floor(height/10). The five target order is center, upperleft, lowerleft, lowerright, upperright:

| Index | Exact expression | suppliedWidth800 / height480 | suppliedWidth1600 / height480 |
| --- | --- | --- | --- |
| 0 | floor(W2/2),floor(height/2) | 200,240 | 400,240 |
| 1 | xInset,yInset | 80,96 | 160,96 |
| 2 | xInset,height-yInset | 80,384 | 160,384 |
| 3 | W2-xInset,height-yInset | 320,384 | 640,384 |
| 4 | W2-xInset,yInset | 320,96 | 640,96 |

This half-width is present in the actual instructions, not an inferred standard calibration layout. A visible800x480 screen alone does not establish whether GWES supplies800 or1600 to this OEM helper. The caller's struct values or displayed OEM targets must settle that question. Do not diagnose horizontal half-screen calibration from this function without its actual caller dimensions.

A floating least-squares affine consistency calculation was performed on the five raw saved points in their existing order. This fits [rawX,rawY,1] to the five targets; it does **not** execute the driver's integer/multiword calibration solver and does not assert the current active transform. Residuals below are logical pixel distances, not quarter-pixel driver units. The quarter-pixel convention would multiply targets and residuals by4 internally, then GWES divides for display.

For the target grid spanning the full800x480 display (the suppliedWidth1600 column), the approximate fits are:

* Current car: X=0.816107586*rawX+0.003260045*rawY-20.100432940; Y=-0.028850237*rawX+0.524725504*rawY-29.087866237.
* ROM defaults: X=1.018036984*rawX-0.010009585*rawY-25.940916892; Y=-0.001347476*rawX+0.627395180*rawY-15.031622365.

| Saved data | Residual distances at indices0..4, pixels | RMS distance | Maximum |
| --- | --- | ---: | ---: |
| Current car, full-display target grid | 14.55,7.60,1.29,8.70,1.96 | 8.38 | 14.55 |
| ROM defaults, full-display target grid | 2.06,1.75,0.90,1.71,0.87 | 1.54 | 2.06 |
| Current car, suppliedWidth800 helper targets | 14.34,7.60,0.72,8.69,1.73 | 8.28 | 14.34 |
| ROM defaults, suppliedWidth800 helper targets | 1.66,1.68,0.89,1.64,0.87 | 1.40 | 1.68 |

Under either target-width interpretation, the current saved set is considerably less consistent with a single affine transform than the ROM set. Most of the discrepancy is vertical. In the full-display fit, its center maps to397.15,254.27 instead of400,240. Fitting the four corners only predicts that saved center at396.43,257.90, about18.25pixels from the desired center. This indicates internally inconsistent samples **under the affine model**; it does not establish that ROM defaults are correct for this physical panel, so they must not replace the car points blindly.

The data supports investigating a completed OEM recalibration and verifying newly saved points/residuals. It also explains why a relaxed acceptance threshold could let a visibly inaccurate calibration through. It does not prove that the center was tapped wrongly: panel nonlinearity, sample instability, UI target positioning, stale saved points and actual driver integer solving remain distinct possibilities. Missing taps still require separate down/up event evidence, because an affine fit only addresses coordinates that were acquired.
