# Public radio/audio implementation reuse research

Research date: **2026-10-09**. Scope: existing Windows CE automotive radio,
Hyundai/LG MCU MIM source/control, OMAP3530 audio platform implementations, and
reusable source/documentation. This was read-only research. No proprietary source
was downloaded, no license accepted, and no sealed package or production source
was modified.

## Result and preferred route

No verified public implementation matching this firmware's HGA MIM71/81/82
commands or SoundAuthority/mode coordination surfaced in the searches. This is
a search result, not proof that no implementation exists. Searches included
Hyundai/LG Windows CE OMAP3530 radio/MCU source, literal MIM1 and
lSoundSetSoundAuthority identifiers, and legacy CE tuner drivers. Generic Android
radio apps, SDR/modem projects and unrelated Linux headunits were excluded.

The strongest immediate implementation route remains the owned
`usb-sky-menu/source-replacement/runtime/radio.c/.h` foundation plus recovered
original LibRadio/LibSound/LibSystem execution evidence described in
`usb-sky-menu/source-replacement/RADIO-NOTES.md`. That foundation already has
592 maintained ARM checks plus87 original-library ARM checks, without live
radio/audio acceptance. It directly matches this firmware's wire serialization,
basic/preset parsers, transport epochs and request/observation boundaries.

Original LibSystem102B4C/10224C/102F5C/10302C mode handoff and conditional
E0:04 source acknowledgment still need maintained coordinator integration.
SoundAuthority is a local selector rather than proof of audible routing. The
standalone3000ms freshness deadline is a local policy, not an OEM lease. Original
reverse handling does not itself end radio mode. Call/voice preemption and
restoration should continue to be recovered from the actual firmware; unrelated
platform drivers cannot establish those rules. Radio write/readback, physical
tuner reception and audible output remain separate acceptance boundaries.

## Primary sources

### TI Windows CE ARM-A8 SDK01.01.00 — closest platform match

* Official package index:
  https://software-dl.ti.com/sdoemb/sdoemb_public_sw/wince_sdk/01_01_00/index_FDS.html
* Release notes:
  https://software-dl.ti.com/sdoemb/sdoemb_public_sw/wince_sdk/01_01_00/exports/BSP_WINCE_ARM_A8_01_01_00_patch_01_Release_Notes.pdf
* Actual package license:
  https://software-dl.ti.com/sdoemb/sdoemb_public_sw/wince_sdk/01_01_00/exports/BSP_WinCE_ARM_A8_Software_License_Agreement.pdf
* Processor documentation:
  https://www.ti.com/product/OMAP3530

The index identifies complete Windows CE6 BSP source for OMAP35x, AM35x and
AM/DM37x plus sample OS designs; source installer
`BSP_WINCE_ARM_A8_01_01_00_patch_01_Source.exe` is listed as107620K behind a
form. Documentation and license are accessible without obtaining that installer.
The release notes identify sources, manifests, tools and documentation and list
known waveform-audio mixer/loopback issues, so this is not a tested replacement
for our OEM stack.

OMAP3530 is a verified processor-family match. The EVM board, codec wiring,
clock/pin configuration and software version are not an OEM board match. The
useful scope would be UART/McBSP/interrupt and CE waveform-driver reference,
subject to obtaining appropriate access and checking the specific package
manifest. It does not supply Hyundai MCU source negotiation or HGA priorities.

Licensing is **source-available proprietary**, not a general open-source license.
The published agreement limits use to TI devices, restricts source disclosure,
and contains separate third-party/sample terms. Some included Adeneo software is
binary evaluation-only. Therefore do not copy this source into a public report,
repository, sealed redistribution, or an x86 CERF implementation on the assumption
that public download availability permits that use. Package-specific manifest
and permissions would need review before actual reuse. No acceptance/download
was performed during this research.

### Linux TWL4030 codec source — conditional hardware reference

* Upstream source:
  https://github.com/torvalds/linux/blob/master/sound/soc/codecs/twl4030.c
* Raw source showing SPDX header:
  https://raw.githubusercontent.com/torvalds/linux/master/sound/soc/codecs/twl4030.c
* TI OMAP/TPS65950 hardware connectivity guide:
  https://www.ti.com/lit/ug/swcu056c/swcu056c.pdf

The upstream file is explicitly **GPL-2.0-only**. It provides concrete audio-path,
register-cache, power, gain ramp, anti-pop and external-mute implementation.
This is genuine reusable open-source implementation when its license and hardware
fit the chosen destination. It depends on Linux/ALSA ASoC and cannot be used as
an unchanged CE module.

OMAP3530 use alone does not prove the headunit's audio codec is TWL4030/TPS65950.
Confirm original waveform-driver imports/register access, codec identification
and board wiring first. If they match, this can help build a correctly bounded
codec emulator or independently understand register behavior. It does not
implement MIM source71/81/82 packets, external amplifier routing, OEM audio
priorities or call restoration.

### Linux OMAP McBSP source — same SoC peripheral family

* Upstream source:
  https://github.com/torvalds/linux/blob/master/sound/soc/ti/omap-mcbsp.c
* Raw source:
  https://raw.githubusercontent.com/torvalds/linux/master/sound/soc/ti/omap-mcbsp.c

This is the matching processor-family audio serial-port implementation and a
useful reference for McBSP register, clock, framing and DMA behavior. It remains
a Linux driver with Linux licensing/framework dependencies; check the exact file
and any dependencies before copying. It is not a CE application adapter or
SoundAuthority coordinator. Reuse only peripheral behavior actually exercised
by the original driver, with original register traces and negative fixtures.

### NXP automotive tuner/DSP documentation — chip match unverified

* TEF7000/SAF7741/SAF7746 architecture brochure:
  https://www.nxp.com/docs/en/brochure/75016755.pdf
* Historical TEF7000 product page:
  https://www.nxp.com/products/no-longer-manufactured/digital-low-if-car-radio-front-end:TEF7000HN

These manufacturer documents describe contemporary AM/FM tuner plus audio DSP
architecture, including I2S/SPDIF interfaces. They are documentation, not a
public source-code license or an OEM MCU protocol specification. Related LG
service-manual search hits suggested that family in other units, but those units
also use different application processors; that is insufficient to identify
this headunit's components. Do not introduce TEF/SAF register commands or bypass
the MCU from this resemblance. Use only after physical/model-specific chip
identification, and only to understand supported signal paths.

### LG official FOSS inquiry — discovery channel only

* Official portal:
  https://opensource.lge.com/inquiry

The portal is an official channel for product FOSS disclosure. No matching HGA
MIM/control implementation was located. A product FOSS package can cover shared
libraries without exposing proprietary radio MCU or audio coordinator source.
No inquiry was submitted and no communication was sent on the user's behalf.

## Concrete next steps that save work

1. Continue using the existing verified original-MIM transport and radio module
   rather than replacing them with a generic tuner driver. Recover and test the
   remaining original controller transitions, interruption/handoff, and genuine
   source-event refresh behavior.
2. Identify the actual original waveform driver's codec and McBSP paths. Consult
   the already public TI hardware guide and matching upstream Linux peripheral
   code only where register/wiring evidence agrees. Avoid a broad BSP replacement.
3. Add only those missing emulator peripherals needed by actual original-driver
   traces, then verify real CE waveform/audio calls and MCU routing independently.
   Source acknowledgment, SoundAuthority selection, PCM output and audible tuner
   routing are distinct facts.
4. Treat TI BSP source as a separate, restricted access option if a specific CE
   driver gap cannot be resolved from existing firmware and public hardware
   documentation. Its presence is not an automatic code-import shortcut.

No compatible legacy open-source Windows CE automotive-radio application was
verified in this batch. No external material removes the need to implement and
verify this particular OEM's mode/priority coordination.
