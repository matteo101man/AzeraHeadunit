# Parrot CK5050P simulator (emulator, private) — status 2026-10-09

Goal: run the ORIGINAL HGaPcomH + btNeoP (derived ABH owner) in CERF against a simulated Parrot CK5050P on COM4, so Bluetooth can be developed and tested without guessing.

## Pieces

- **Private host:** `analysis/emulator-tools/parrot-host/` is built by `build-parrot-cerf.ps1` from the isolated tree `analysis/emulator-tools/parrot-source/`. It is built with the defines `CERF_AZERA_OAT`, `BRIGHTNESS`, `VEHICLE`, `RADIO` and `CERF_AZERA_PARROT_PEER`. The normal, brightness, vehicle and radio hosts are verified unchanged.
- **COM4 peer.** The peer is `azera_parrot_peer.h` plus hooks in `omap3530_uart.cpp` (`AzeraUart4`, 0x18000000).
  - It is driven by a rules file named in `CERF_AZERA_PARROT_SCRIPT`. The format is tab-separated: `BOOT <delay_ms> <text>` and `ON <host-line-prefix> <reply>`, with `\r \n \xHH` escapes.
  - It logs every host line (`Azera Parrot COM4 host=`), every reply, every byte the guest reads (`guest-read`), and register writes.
- **Module reset model.** HGaPcomH `1222C` resets the module through `GIO1:` on GPIO 0x5C: clear, 100 ms, then set. Under the private define, the GPIO bank now applies `SETDATAOUT`/`CLEARDATAOUT` (0x94/0x90) to `DATAOUT` (0x3C) and notifies a bus observer. The peer emits the BOOT banner after the reset is released.
- **Emulator fix (important).** The guest arms GPIO1 bit 28 (the COM4 interrupt) as a rising edge, with `rise=30000000`. But the GPIO model initialises DATAIN to all ones, so the first 16550 INTR could never produce an edge, and COM4 reception never worked. The peer now drives the INTR line to its idle-low level before it first sends. Without this, no simulated module can talk to the guest.
- **Scripted UComH stand-in.** `ucom-stub.c` is built by `build-ucom-probe.py` into `candidate/AbStartupProbe.exe`. It registers the `UComH` window, logs every WM_COPYDATA from PCom (`UCOMSIM: rx`), records PCom's window from the one-byte `C9` registration, then replays `ucom-script.txt` (`WAIT ms` / `SEND hex`). The probe stays alive, so the window persists.
- **Runner.** `run-parrot.py <rules> [--ucom-script f] [--seconds n]` saves each run to `runs/<tag>-<ns>/` with `boot.log`, `parrot.log` and `summary.json`.

## Verified so far (original code, emulator)

1. PCom configures COM4 at 115200 (divisor 0x0A) and pulses the GPIO 92 reset.
2. With `rules-listen.txt` (banner `\r\n*PSTU\r\n` only), the guest reads all 9 bytes. btNeo logs "Normal Power On Invoked" and the response timer for command 0x9F is cancelled. PCom stops re-resetting, so the module is accepted.
3. PCom registers with UComH (`C9`, dwData = PCom window).
4. A scripted `E0 02 12 01` reaches btNeo (`AN_SYS_RACCON type:0x1`). btNeo acts only on types 0 and 2, and both are gated by `ExternalConnectionGate`, which needs a connected phone (`0x6893C`).
5. **Boot trigger found (corpus trace, `analysis/bluetooth-re/corpus/btNeoP.exe`).** `*PSTU` (`0x7285C`) only sets the alive flag `+0x2F96`. The first command comes from the module's `*PBDADDR` indication:
   - `0x66874` (nonzero address) sets state `+0xD14=1` and writes `btaddress.dat`.
   - It then arms logical timer 0xBD (4000 ms, Windows timer 0x87). That timer runs `0x5ECA8`/`0x6111C` → `0x6B600`, which sends `+CGMI`.
   - From there the chain is reply-driven: response parsers and the `OK` handler `0x74084` → `0x73E34`/`0x73D20`/`0x7250C` each send the next command.
   - It ends at `0x721C8`, which sets initialized `+0x2F94`, sends `*PBSV=6,0`/`*PBSV=7,0`, and notifies.
6. **Wire format.** Parser `0x8B3FC`/`0x8B088` reads arguments directly after `:`, with no whitespace skip, so replies must be `*PBDADDR:001E4C112233`, not `*PBDADDR: …`. Type-4 strings are single-quoted (`0x27`). A failed parse is dropped silently as "Unknown event".
7. **Full init chain passes (run `runs/parrot-gen-1791583215728628600`, `rules-generated.txt`).** The original btNeo sent 31 commands, all matched, with no retries or unknown events:
   - **Identity:** `+CGMI`, `*PPAU?`, `+CGMR`, `+CGMREX` (btNeo logs "Firmware Version is 3"), `*PSFN?`
   - **Setup:** `*PSCM=0`, `*PECA=1`, `*PEIC=0`, `*PBSM=0`, `*PADC=12,10`, `*PSDM=0`, `+CGMM`, `*PLCCEX=1`, `*PLPD=?`, `*PBSV=4,0`, `*PATC=0`, `*PDAS=0`, `*PSCA=1`
   - **Audio tuning:** 11 `*PALGO…` commands with btNeo's own tuning values, for example `*PALGOAEC=23,99` and `*PALGOTXEQ=…`
   - **Completion:** `*PBSV=6,0`, `*PBSV=7,0`

   After this, PCom sends UComH `C9 02 69 01` and `D4 01 0B`. btNeo then polls `*PIND?` on keepalive timer 0x31 (980 ms; `0x6111C` → cmd 0x32). PCom sends `C9 07 FC 27 02 02 0B 0B`, `C9 05 07 02 02 0B` and `C9 05 47 02 02 0B` to UComH every ~10 s.
8. **Rules generator.** `gen-rules.py` builds `rules-generated.txt` (137 rules) from btNeo's own tables. Command word6 is the expected response id, and word7&0xF0 is the result kind. Response word6 is the accepted argument-count bitmask, and words 7.. are argument types: 1 decimal, 2 hex, 3 text, 4 quoted, 5 char, 6 char+decimal. Two rules apply:
   - Replies use the maximum argument count, because handlers `strlen()` string arguments.
   - The generator prefers the response named like the command. The table maps `+CGMREX` to `+CGMR`, and a `+CGMR` reply loops through `0x66A38`.

   Hand-checked replies live in `rules-overrides.txt` (BOOT, `+CGMI`, `+CGMREX`). Every other reply is a typed placeholder (`0`, `x`, `'0000'`), not real module data.

## Next steps

- Simulate a phone: add `*PBSN`/`*PIND`/`*PBSC`-style indications (handler `0x72A64` and the `*PIND` parsers `0x67A1C`/`0x6CD38`). This needs a peer extension to emit timed or scripted unsolicited lines after boot (today there is one BOOT banner plus replies only).
- Decode the PCom→UComH `C9`/`D4` status frames above against `analysis/bluetooth-re/UCOM-PCOM-INTERFACE.md`.
- Replace placeholder replies with meaningful values, checking each parser: `*PIND?` indicator semantics, `*PSFN` friendly name, `*PLPD` paired list.
- Copy the car's `DiskA3\Bluetooth` databases into the emulated filesystem (btNeo logs "unable to open database file").
- Once real car captures exist, replace guessed replies (the firmware string `3.0.0` in particular) with recorded ones.
- Pitfall: write rules files with the Write tool or Python, never with `printf`/heredocs. `\r\n` must stay literal backslash escapes, or the BOOT banner silently becomes empty.
- The pyghidra MCP server timed out on connect (30 s) this session. The saved corpus (`analysis/bluetooth-re/query.py <bin> function|refs|search <va>`) was enough for this trace.
