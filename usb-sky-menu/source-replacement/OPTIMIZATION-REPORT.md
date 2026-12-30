# GMarket.exe Cortex-A8 Optimization, `/native-mim` Mode & Footprint Audit

**Target hardware:** 2013 Hyundai Azera HG — TI OMAP3530 (ARM Cortex-A8 ARMv7-A, 256 MiB SDRAM, Windows CE 6.0)  
**Target binary:** `usb-sky-menu/GMarket-replacement-v1-candidate/GMarket.exe`  
**Toolchain:** Zig `0.13.0` (`analysis/collector-tools/ziglang/zig.exe`), `pyelftools`, `pefile`, Unicorn ARM  
**Modified source files:** `build.py`, `collector.c`, `runtime/ce-runtime.c` (`runtime/protocol.h` untouched, LF-only)

---

## 1. Executive Summary

| Metric | Legacy Baseline (`arm7tdmi -O1`, no GC) | New Default (`cortex-a8 -O2`, `+gc-sections`) | Size-Opt (`cortex-a8 -Os`, `+gc-sections`) |
| --- | ---: | ---: | ---: |
| Total PE size (`GMarket.exe`) | **1,948,160 B** (1,902.5 KB) | **1,671,680 B** (1,632.5 KB) | **1,490,944 B** (1,456.0 KB) |
| Delta vs legacy baseline | — | **-276,480 B (-270.0 KB / -14.2%)** | **-457,216 B (-446.5 KB / -23.5%)** |
| `.text` + `.rodata` (ELF) | 1,918,416 B | 1,642,132 B (-276,284 B) | 1,464,160 B (-454,256 B) |
| `.data` (ELF) | 1,500 B | 1,492 B | 1,492 B |
| `.bss` (ELF) | 5,052,352 B | 5,048,217 B (-4,135 B) | 5,048,265 B (-4,087 B) |
| `.reloc` VirtualSize (raw) | 23,544 B (23,552 B) | 22,940 B (23,040 B) | 20,352 B (20,480 B) |
| PE HIGHLOW relocs (`R_ARM_ABS32`) | 10,751 | 10,523 | 9,434 |
| Unsupported ELF relocs (`43`/`44`) | **0** | **0** | **0** |
| Undefined symbols | **0** | **0** | **0** |
| Static `coredll.dll` imports | 135 / 135 verified | 135 / 135 verified | 135 / 135 verified |
| Default `takeoverEnabled` | `false` | `false` | `false` |

Key wins delivered:
1. **Clean opt-in `/native-mim` mode** in `runtime/ce-runtime.c` and `collector.c` grants direct `MIM1:` hardware ownership (mode `1`) when launched by our native ROM supervisor, while keeping default no-argument startup 100% safe (`GM_TRANSPORT_DISABLED`, `takeoverEnabled: false`, zero new static PE imports).
2. **True TI OMAP3530 Cortex-A8 ARMv7-A `-O2` codegen** in `build.py` (`--cpu cortex-a8|arm7tdmi`, `--opt O1|O2|Os`), safely handling both WinCE PE32 relocation limits (`+no_movt`) and WinCE 6.0 `kernel.dll`'s 16-register VFP context-switch boundary (`-neon-vfp3-vfp2`).
3. **Eliminated 200+ KB of dead `compiler_rt` bloat** (464 unreachable functions including 128-bit quad-precision float `fmaq`/`__multf3`/`sincosq`) via `-ffunction-sections -fdata-sections` + `--gc-sections` + `KEEP(*(.idata))`, cutting executable function count from 1,260 (1,082 KB) down to 664 (817 KB) while switching to `-O2`.

---

## 2. Clean Opt-In `/native-mim` Mode

### Implementation
- **`runtime/ce-runtime.c`**: Added `gm_runtime_native_mim_requested(void)` directly after `#include "ucomh-media-ce.c"`. It reuses `gm_umce_bind()` and `gm_umce.api.command_line()` (`GetCommandLineW` bound dynamically from `coredll.dll`), matching `/native-mim` case-insensitively on whitespace/quote/string-edge token boundaries (`""`, `"/native-mim2"`, `"x/native-mim"`, `"native-mim"` are all rejected; `"/native-mim"`, `"/NATIVE-MIM"`, `"GMarket.exe /native-mim"`, `"-x /native-mim -y"`, `"\"/native-mim\""` are accepted). Zero new static PE imports are added.
- **`collector.c` (line 218)**:
  ```c
  if(!gm_runtime_start_mode(gm_runtime_media_requested()?2:gm_runtime_native_mim_requested()?1:gm_transport_emulator_marker())){gm_runtime_close();ExitThread(1);return;}
  ```
- **Exact launch priority order:**
  1. `/ucomh-media` -> mode `2` (legacy `PATH_Av` seat behind `UComH_New.exe`; takes precedence even if `/native-mim` is also present).
  2. `/native-mim` -> mode `1` (direct native `MIM1:` hardware ownership for our native ROM; still gated by `gm_factory_owners_absent()` so it refuses to collide with any running factory owner).
  3. Default (no switch) -> `gm_transport_emulator_marker()` (`0` / `GM_TRANSPORT_DISABLED` in normal launch; `1` only if emulator-staged `GM-TRANSPORT-EMULATOR-ONLY.marker` exists beside `GMarket.exe`).
- **`build-validation.json`**: Keeps `"takeoverEnabled": false`.

---

## 3. Cortex-A8 `-O2` Build Architecture & Critical Hardware/OS Findings

### Catch #1: ARMv7 `MOVW`/`MOVT` Symbol Relocations vs WinCE PE32 HIGHLOW
Compiling with raw `-mcpu=cortex_a8 -O2` emitted:
- `11,373` × `R_ARM_MOVW_ABS_NC` (ELF reloc type `43`)
- `11,348` × `R_ARM_MOVT_ABS` (ELF reloc type `44`)
- Only `3,097` × `R_ARM_ABS32` (type `2`)

WinCE PE32 `.reloc` (`IMAGE_REL_BASED_HIGHLOW`, type `3`) only relocates 32-bit word slots (`R_ARM_ABS32`), not split 16-bit instruction immediates. Passing Zig CPU feature **`+no_movt`** to **both** `zig cc` and `zig build-exe` eliminates 100% of type `43`/`44` relocations in both user code and `compiler_rt` (leaving only types `2`, `28`, `29`), while still allowing LLVM to emit **6,001 non-relocatable `movw`/`movt` immediate-constant loads** (avoiding L1 D-cache literal pool reads on Cortex-A8).

### Catch #2: WinCE 6.0 `kernel.dll` Only Saves VFP `d0–d15` (NEON `d16–d31` Hazard!)
Disassembling the original ROM's `nk.exe` and `kernel.dll` (`analysis/firmware/os-extracted/fs/Windows/`) revealed:
- `nk.exe` (`0x16078`–`0x16090`): Enables CP10/CP11 in `CPACR` (`mcr p15, #0, r0, c1, c0, #2`) and sets `FPEXC.EN` (`0x40000000`).
- `kernel.dll` (`0x5d48`, `0x5d64`): Thread context switch saves/restores **only `d0–d15`**:
  ```asm
  0x5d48: vstmia r0, {d0, d1, d2, d3, d4, d5, d6, d7, d8, d9, d10, d11, d12, d13, d14, d15}
  0x5d64: vldmia r0, {d0, d1, d2, d3, d4, d5, d6, d7, d8, d9, d10, d11, d12, d13, d14, d15}
  ```
  There are **zero** `d16–d31` saves/restores anywhere in `nk.exe` or `kernel.dll`.
- With bare `cortex_a8+no_movt`, LLVM auto-vectorized zeroing loops with NEON `vmov.i32 q8, #0` + `vst1.8 {d16, d17}, [r0]!` (using **`d16–d17`**!), which risks silent register corruption across preempted WinCE 6.0 threads and also **bloated `.text` by +55,320 bytes** (`1,696,900` vs `1,641,580` B).
- Passing **`-mcpu=cortex_a8+no_movt-neon-vfp3-vfp2`** eliminates all NEON and VFP instructions (verified **0** real VFP/NEON instructions via full per-function Capstone disassembly; the codebase is fixed-point integer C), emits **1,387 ARMv7-A integer ops** (`uxtb`/`uxth`/`sxtb`/`sxth`/`ubfx`/`sbfx`/`bfi`/`clz`/`mls`/`ldrd`/`strd`) + **6,001 `movw` immediate loads**, saves 55.3 KB vs NEON-enabled `-O2`, and guarantees 100% thread safety on WinCE 6.0, CERF, and Unicorn.

### Catch #3: Dead `compiler_rt` Linker Bloat (-201 KB)
Inspecting `build/app/collector.o` vs `build/app/collector.elf` on the legacy build showed `zig build-exe` was linking **464 uncalled `compiler_rt` functions (200,976 bytes)**—including 128-bit quad-precision float routines (`fmaq` 4,416 B, `sincosf` 4,392 B, `__multf3` 4,280 B, `__subtf3` 4,060 B, `__addtf3` 3,960 B, `__divtf3` 3,888 B, `sincosq`/`tanq`/`sqrtq`/`sinq`/`logq`/`expq`/`cosq`). Adding `-ffunction-sections -fdata-sections` to `zig cc`, `--gc-sections` to `zig build-exe`, and `KEEP(*(.idata))` to `layout.ld` removes all dead code cleanly while keeping the PE import directory 100% intact.

### Full Build Benchmark Matrix (`build.py` on identical sources)

| Configuration | `.text` (ELF) | `.data` | `.bss` | `.reloc` VS | Total PE | Delta vs Legacy | Reloc Types | SHA-256 (prefix) |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | --- | --- |
| `arm7tdmi -O1` (`--no-gc-sections`, legacy) | 1,918,416 | 1,500 | 5,052,352 | 23,544 | 1,948,160 | +0 (0.0%) | `2`:10751, `28`:8626, `29`:112 | `6dd99b06a8d5...` |
| `arm7tdmi -O1` (`+gc-sections`) | 1,673,940 | 1,492 | 5,048,161 | 23,124 | 1,703,936 | -244,224 (-12.5%) | `2`:10564, `28`:6426, `29`:151 | `329cc2e7efa0...` |
| `cortex-a8 -O2` (`--no-gc-sections`) | 1,816,304 | 1,500 | 5,048,273 | 23,332 | 1,846,272 | -101,888 (-5.2%) | `2`:10683, `28`:6968, `29`:117 | `0184b5b76e94...` |
| **`cortex-a8 -O2` (`+gc-sections`, DEFAULT)** | **1,642,132** | **1,492** | **5,048,217** | **22,940** | **1,671,680** | **-276,480 (-14.2%)** | `2`:10523, `28`:6397, `29`:168 | `88978a13f972...` |
| `cortex-a8 -Os` (`+gc-sections`) | 1,464,160 | 1,492 | 5,048,265 | 20,352 | 1,490,944 | -457,216 (-23.5%) | `2`:9434, `28`:6070, `29`:202 | `0d1fa3b1eb71...` |

**Why `cortex-a8 -O2` (`+gc-sections`) is the default over `-Os`:**  
`-O2` already shrinks the PE by **-276.5 KB (-14.2%)** compared to the legacy ARMv4T build while preserving inner-loop unrolling, hot helper inlining (3D map rasterizer, K.K. scanline rasterizer, rear camera top-down projection), and **6,001 `movw` immediate loads** (vs 2,101 at `-Os`, where ~3,900 constants spill back to L1 D-cache literal pools). `--opt Os` remains one flag away (`python build.py --opt Os`) when flash/ROM image size is the top constraint (-457.2 KB / -23.5%).

---

## 4. Symbol Footprint Audit (`build/app/collector.elf`, Default `cortex-a8 -O2`)

### Section Summary
- `.text` (merged code + `.rodata`): **1,642,132 B** (1,603.6 KB)
  - `STT_FUNC` (664 functions): **817,120 B** (798.0 KB) — down from 1,082,400 B (1,260 funcs)
  - `STT_OBJECT` `.rodata` (213 objects): **735,984 B** (718.7 KB)
  - Unattributed (string literals, jump tables, literal pools, alignment): **89,028 B** (86.9 KB)
- `.bss`: **5,048,217 B** (4,929.9 KB / 4.81 MiB across 1,438 symbols)

### Top 20 `.text` / `.rodata` Symbols
| # | Size (B) | KB | Address | Kind | Symbol |
| ---: | ---: | ---: | --- | --- | --- |
| 1 | 65,572 | 64.0 | `0x00092704` | `FUNC` | `gm_draw_page` |
| 2 | 44,212 | 43.2 | `0x00110946` | `RODATA` | `gm_fm_rle_pool` |
| 3 | 32,200 | 31.4 | `0x001235f8` | `RODATA` | `gm_car_faces` |
| 4 | 26,608 | 26.0 | `0x000b7dc0` | `FUNC` | `gm_map_render3d` |
| 5 | 25,336 | 24.7 | `0x0002dbc4` | `FUNC` | `gm_events_poll` |
| 6 | 25,232 | 24.6 | `0x000f2a6c` | `RODATA` | `gm_azera_td_close_rgb` |
| 7 | 21,888 | 21.4 | `0x00104cd0` | `RODATA` | `gm_td_car_spr_close_rgb` |
| 8 | 21,324 | 20.8 | `0x000a7458` | `FUNC` | `gm_map_draw` |
| 9 | 19,424 | 19.0 | `0x0001eb9c` | `FUNC` | `appproc` |
| 10 | 16,460 | 16.1 | `0x000ace18` | `FUNC` | `gm_system_info_draw` |
| 11 | 16,384 | 16.0 | `0x0019db9c` | `RODATA` | `gm_aero_karaoke_64` |
| 12 | 16,384 | 16.0 | `0x00199b9c` | `RODATA` | `gm_aero_wireless_64` |
| 13 | 16,384 | 16.0 | `0x00195b9c` | `RODATA` | `gm_aero_information_64` |
| 14 | 16,384 | 16.0 | `0x00191b9c` | `RODATA` | `gm_aero_display_64` |
| 15 | 16,384 | 16.0 | `0x0018db9c` | `RODATA` | `gm_aero_clock_64` |
| 16 | 16,384 | 16.0 | `0x00189b9c` | `RODATA` | `gm_aero_sound_64` |
| 17 | 16,384 | 16.0 | `0x00185b9c` | `RODATA` | `gm_aero_storage_64` |
| 18 | 16,384 | 16.0 | `0x00181b9c` | `RODATA` | `gm_aero_microphone_64` |
| 19 | 16,384 | 16.0 | `0x0017db9c` | `RODATA` | `gm_aero_car_64` |
| 20 | 16,384 | 16.0 | `0x00179b9c` | `RODATA` | `gm_aero_settings_64` |

`.rodata` grouped by asset family (736 KB total):
- `gm_aero_*` (13 icons × 64×64 + 40×40 raw 32-bit RGBA in `assets/aero-v2/packed.h`): **296,328 B (289.4 KB)**
- `gm_azera_td_*` + `gm_td_car_spr_*` (top-down rear-camera ego + target sprites): **111,540 B (108.9 KB)**
- `gm_slim_*` (26 × 32×32 raw 32-bit RGBA slim nav icons in `assets/navigation-slim/packed.h`): **106,496 B (104.0 KB)**
- `gm_dec_icon_*` (4 Decades icons × 64×64 + 32×32 raw 32-bit RGBA): **81,952 B (80.0 KB)**
- `gm_fm_*` (RLE-compressed FM station logos + palettes): **59,748 B (58.3 KB)**
- `gm_car_faces` (3D navigation Azera mesh): **32,200 B (31.4 KB)**
- **Dead-asset check:** `assets/aero-v1/` (7.8 MB on disk) is **not included** in `collector.c` (only `assets/aero-v2/packed.h` is compiled). Both `navigation/packed.h` and `navigation-slim/packed.h` are actively selected by `gm_map_style` in `ui/nav-art.c`; both `azera-topdown.h` and `topdown-targets.h` are active in `camera/rear-camera.c`. Zero dead asset arrays remain in `.rodata`.

### Top 20 `.bss` Symbols (5,048,217 B = 4.81 MiB Total)
| # | Size (B) | KB | Address | Symbol | Source & Role |
| ---: | ---: | ---: | --- | --- | --- |
| 1 | 768,200 | 750.2 | `0x00473a88` | `gm_carplay_video` | `ui/carplay-video.c` — 800×480×2 RGB565 frame buffer |
| 2 | 768,000 | 750.0 | `0x005b74b4` | `gm_carplay_video_scratch` | `ui/carplay-video.c` — second 800×480×2 staging buffer |
| 3 | 518,400 | 506.2 | `0x002f6288` | `ks_songs` | `ui/karaoke.c` — `KS_ENTRY[600]` (864 B each) |
| 4 | 442,368 | 432.0 | `0x00203b18` | `gm_dec_logo_px` | `ui/decades-radio.c` — 27 × 64×64×4 decoded USB station logos |
| 5 | 262,144 | 256.0 | `0x003bc564` | `ks_file` | `ui/karaoke.c` — 256 KB lyrics file read buffer |
| 6 | 192,000 | 187.5 | `0x0057de7c` | `gm_route_draw2d.pts` | `ui/nav-map.c` — 2D projected route polyline scratch |
| 7 | 192,000 | 187.5 | `0x0042d5dc` | `gm_route_pts` | `ui/nav-route.c` — `int[24000][2]` route coordinates |
| 8 | 176,000 | 171.9 | `0x00390a1c` | `gm_sfx_render.mix` | `ui/ui-sounds.c` — `int[44000]` 2-second synth mix buffer |
| 9 | 172,180 | 168.1 | `0x00292198` | `ks_song` | `ui/karaoke.c` — parsed `KL_SONG` lyrics struct |
| 10 | 172,180 | 168.1 | `0x001a9150` | `gm_usb_song` | `ui/usb-music.c` — second `KL_SONG` struct for USB music |
| 11 | 136,240 | 133.0 | `0x0027070c` | `gm_lyrics_job` | `ui/lyrics.c` — async lyrics fetch/parse worker job |
| 12 | 88,000 | 85.9 | `0x0037b258` | `gm_sfx_pcm` | `ui/ui-sounds.c` — `short[44000]` 2-second 22 kHz PCM buffer |
| 13 | 80,000 | 78.1 | `0x0045f2f0` | `gm_route_compute_ex.path` | `ui/nav-route.c` — A* node path array |
| 14 | 65,536 | 64.0 | `0x0041c729` | `gm_dec_filebuf` | `ui/decades-radio.c` — 64 KB manifest read buffer |
| 15 | 64,512 | 63.0 | `0x001e9984` | `gm_dec_segs` | `ui/decades-radio.c` — decade segment table |
| 16 | 57,344 | 56.0 | `0x001d3260` | `runtime_queue` | `runtime/speech-ui.c` — speech worker queue |
| 17 | 55,296 | 54.0 | `0x005466dc` | `gm_map_render3d.segs` | `ui/nav-map.c` — 3D projected road segments |
| 18 | 53,812 | 52.6 | `0x002daf94` | `gm_fx_job` | `ui/file-explorer.c` — async directory scan job |
| 19 | 52,224 | 51.0 | `0x002e81c8` | `gm_fx_entries` | `ui/file-explorer.c` — cached directory entries |
| 20 | 44,800 | 43.8 | `0x00561024` | `gm_scenery` | `ui/nav-map.c` — 3D map scenery cache |

### Concrete Future Surgical Savings (Zero Feature Loss)
These were **not** modified in this pass to keep diffs strictly surgical and risk-free, but represent the highest-leverage next optimizations:
1. **Lazy-allocate CarPlay video buffers (`ui/carplay-video.c`):** `gm_carplay_video.pixels` (750 KB) + `gm_carplay_video_scratch` (750 KB) consume **1,536 KB (30.4% of all `.bss`)** permanently even when CarPlay is never opened. Allocating them on demand via `VirtualAlloc`/`LocalAlloc` inside `gm_carplay_video_poll()` when the CarPlay page opens (and freeing on close) saves **1.50 MiB RAM** at steady state.
2. **Share mutually exclusive lyrics/file scratch buffers (`ui/karaoke.c`, `ui/usb-music.c`, `ui/decades-radio.c`):**
   - `ks_song` (168 KB) and `gm_usb_song` (168 KB) are identical `KL_SONG` structs for two mutually exclusive playback modes; sharing one `KL_SONG` or lazy-allocating saves **168 KB**.
   - `ks_file` (256 KB) and `gm_dec_filebuf` (64 KB) are transient file-read buffers; lazy-allocating on scan/load saves **320 KB**.
   - `ks_songs` (506 KB) is only populated when the Karaoke page is entered; lazy-allocating saves **506 KB** when Karaoke is unused.
3. **Shrink/transient-allocate `gm_sfx_render.mix` (`ui/ui-sounds.c`):** `static int mix[44000]` (176 KB) is only used during synthesis (a few milliseconds per click/chime) and then sits idle forever; also `gm_dec_logo_px` (432 KB) only needs to be allocated when Decades Radio is active. Combined lazy allocation of #1–#3 recovers **~3.1 MiB of the 4.81 MiB `.bss`**.
4. **RLE/palette-compress `gm_aero_*`, `gm_slim_*`, and `gm_dec_icon_*` (`.rodata`):** Currently stored as raw uncompressed 32-bit RGBA (`289 KB + 104 KB + 80 KB = 473 KB`). Applying the same 8-bit palette+RLE format already used by `gm_fm_rle_pool` (which packs all FM logos into 58 KB) would cut `.rodata` by **~300–350 KB**, bringing `GMarket.exe` down to **~1.3 MiB** at `-O2` (or **~1.15 MiB** at `-Os`).

---

## 5. Verification & Regression Results (Unicorn ARM, No CERF)

1. **PE / ELF / Import verification (`build.py` default `cortex-a8 -O2`):**
   - `GMarket.exe`: `1,671,680` bytes, SHA-256 `88978a13f972e6d89d483476a52ec6c9c99d6894383d45ce5d74ffadd682cdda`
   - Zero undefined symbols; zero unsupported relocations (`{'2': 10523, '28': 6397, '29': 168}`); 10,523 PE HIGHLOW relocations verified byte-for-byte via `pefile`.
   - 135/135 static `coredll.dll` imports verified against **both** `analysis/firmware/os-extracted/fs/Windows/coredll.dll` AND `analysis/firmware/coredll-exports.json` (1,958 exports).
   - `takeoverEnabled: false`, `originalROMImportsVerified: true`.
2. **Existing ARM Unicorn validation suites (11/11 PASS, 0 FAIL):**
   - `validate.py`: **105/105** passed
   - `validate-controller.py`: **153/153** passed
   - `validate-mim.py`: **27/27** passed
   - `validate-bootstrap.py`: **5,660/5,660** passed
   - `validate-display.py`: **1,449/1,449** passed
   - `validate-lifecycle.py`: **3,872/3,872** passed
   - `validate-radio.py`: **896/896** passed (`87` original ARM parity cases)
   - `validate-ucomh-media.py`: **223/223** passed (`67` module + `90` original code + `66` worker)
   - `validate-mode.py`: **PASS**
   - `validate-sound.py`: **PASS**
   - `validate-status-init.py`: **97/97** passed
3. **Dedicated Cortex-A8 `-O2` Unicorn `/native-mim` suite (23/23 PASS, 0 FAIL):**
   - Compiled production `runtime/ce-runtime.c` with exact `-mcpu=cortex_a8+no_movt-neon-vfp3-vfp2 -O2`.
   - Verified all 14 command-line edge cases for `gm_runtime_native_mim_requested()`.
   - Verified `collector.c` launch-mode priority (`/ucomh-media` -> `2`, `/ucomh-media /native-mim` -> `2`, `/native-mim` -> `1`, no-arg -> `0`, emulator marker -> `1`).
   - Verified end-to-end worker behavior: no-arg keeps `GM_TRANSPORT_DISABLED` (0 `MIM1:` opens); `/native-mim` with no factory owners opens `MIM1:`, runs bootstrap+init, and stops cleanly (`GM_TRANSPORT_STOPPED`); `/native-mim` with `UComH_New.exe` present is refused by `gm_factory_owners_absent()` (`GM_TRANSPORT_FAILED`, 0 opens).

### Open Hardware / Integration Caveats
- **Physical OMAP3530 execution & frame-rate timing:** Not yet measured on the physical 2013 Azera head unit (`device_tested: false`).
- **CERF full-ROM boot & UI smoke test:** Intentionally not executed here (serialized by coordinator); ready for coordinator CERF verification on the newly built `GMarket.exe` (both default no-arg and `/native-mim`).
