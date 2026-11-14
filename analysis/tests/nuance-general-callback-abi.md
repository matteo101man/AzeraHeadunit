# Original SpeechPAK general callbacks

Read-only ARM decoding, 2026-10-06. Original `HGAVoiceHandler.exe` image base is `0x10000`; addresses below are virtual addresses. No factory binaries or persistence files were modified, and no engine or microphone was started for this investigation.

At `44CCC–44D24`, the handler initializes a 28-byte callback record at its context `+FC`: size 28, user pointer `context+118`, then the five callback addresses below. `speechpak_hyundai_api.dll` constructor `10008C90–10008C98` copies all 28 bytes into its own object `+5C`. The original caller passes the record to `lhs_CreateSpeechPAK` at `44F94`.

| Record offset | Original target | Decoded role and consumed ARM32 arguments |
|---|---|---|
| +0 | 28 | Structure byte size |
| +4 | context+118 | User context: profile path at +0, DSM path at +4 |
| +8 | 480EC | `ONSAVEDSM(user, totalBytes, firstChunk, data, chunkBytes)` |
| +12 | 47E6C | `ONSAVEUSERPROFILE(user, totalBytes, firstChunk, data, chunkBytes)` |
| +16 | 47F08 | `ONLOADLEX(user, const char *lexName, void **outData)` |
| +20 | 47FB8 | `ONSAVELEX(user, const char *lexName, totalBytes, firstChunk, chunkBytes, const void *data)` |
| +24 | 4809C | `ONRELEASELEX`: ignores every incoming argument |

These are recovered consumed argument layouts, not vendor header declarations. Values and pointers are 32-bit. DSM/profile/lex save consume five/five/six arguments respectively; load consumes `r1` and `r2`, ignoring user `r0`. Release has no consumed argument, so its declared vendor argument count remains unproven. A private callback may accept and ignore arguments without dereferencing them, but should not claim a recovered exact release prototype.

## Persistence behavior

DSM/profile callbacks use `firstChunk != 0` to select `fopen(path,"wbc")`, otherwise `"abc"`; the literal mode spellings include the trailing `c`. They skip zero-size chunks. Profile writes path `user[0]`, DSM writes `user[1]`. Both call `fwrite(data,1,chunkBytes,file)`, `fflush`, `fclose` for each chunk. Both return zero even on open failure; DSM additionally logs a short-write error. Logging strings explicitly identify total and chunk sizes. The initializer at `44C80–44C94` takes these paths from its incoming configuration record offsets `+10` and `+14`.

Lex load formats `"%s.ddg2pcash"` from `lexName`. It frees the previous globally held buffer at `74650` before loading. Helper `42F64` opens `"rb"`, measures size, uses `malloc(size)`, and calls `fread(buffer,1,size,file)`. A nonempty loaded buffer is returned through `*outData`; the global reference counter at `74654` becomes one. Missing/empty input returns NULL. The load callback always returns zero. The helper frees a short read without clearing its output pointer, so a private implementation should avoid reproducing that defect.

Lex release decrements a positive global reference counter and frees the held allocation when it reaches zero, then clears the buffer pointer. It returns zero, and does not use the caller's pointer to choose an allocation. Buffer lifetime therefore belongs to the callback implementation; the engine must not independently free it.

Lex save opens its formatted cache file in `"wbc"` on the first chunk and stores one global FILE pointer at `7464C`; subsequent chunks reuse that pointer. It adds actual `fwrite` bytes to the counter at `74648`, flushing/closing when the counter equals `totalBytes`. Missing FILE returns one; other paths return zero. It does not clear the FILE pointer after close. A private in-memory replacement should track its own bounded chunks and never reuse a closed stream.

## Exact CRT linkage

The original imported ordinal mapping confirms: stub `49328`→COREDLL ordinal1113 (`fopen`), `49308`→1118 (`fclose`), `495AC`→1121 (`fwrite`), `4959C`→1122 (`fflush`), `495CC`→1018 (`free`), `495BC`→1041 (`malloc`), `494AC`→1120 (`fread`), `4963C`→719 (`sprintf`). No guessed file API was used to infer behavior.

## Paths and private probe requirements

The shipped `RunMainApplic*.bat` examples use `/DiskA3/ASR/myprofile.bin` and relative `mydsm.bin`; these are example configuration inputs, not proof of the live Hyundai handler's selected DSM path. The image independently contains `\\DiskA3\\ASR\\myprofile.bin`. Separate helpers `48628` and `48674` read/write `VDE_ENU.dsm` in the working directory, independently of the five general callbacks. Do not invoke the original initializer's file helpers or original persistence callbacks in an isolated probe.

The shipped CNC text configs identify `/DiskA/Application/ASR/Nuance/SpeechPak/data/ENU/models/acmod3200_car_enu_f16_compact_lew2.dat`. Model and context files can be read as immutable inputs. The private general callback record should use private memory for DSM/profile/cache saves, return `*outData=NULL`/zero for absent lex caches, and retain any supplied private cache allocation until its release callback. It must not select the factory profile, DSM, or cache paths for writing.

## Follow-up: CreateCnc callback context is a HANDLE cell

Native private-probe diagnostics established `CreateSpeechPAK=0`, followed by `CreateCnc=87602001`, with input Open receiving 16000 and returning one. The failure was the private callback's interpretation of its first pointer. The input adapter constructor `speechpak_hyundai_api.dll:10021500` calls Open with `r0=1006AAE8`, an internal writable HANDLE cell, and `r1=requestedRate`; it replaces a nonzero callback return with `87602001`. This is distinct from output adapter `1002799C`, which also maps nonzero Open to the same error. The error number alone therefore does not distinguish input, output, and thread failures.

Independent original-handler trace confirms:

| Callback | Pointer handling and original imported call |
|---|---|
| Open 41310 | passes cell as audioinOpen's output pointer: `audioinOpen(-1,rate,cell)` |
| Close 41330 | passes the **cell itself** to audioinClose; no dereference |
| Start 41348 | dereferences cell before audioinStart |
| Stop 413C4 | dereferences cell before audioinStop |
| GetFrame 4143C | dereferences cell; calls `audioinGetFrame(handle,outSamples,outPCM,&localStatus)`; callback always returns zero |
| ReturnFrame 41468 | dereferences cell, forwards caller's frame argument to audioinReturnFrame |
| HasFrame 41484 | dereferences cell, uses imported HasFrame's local output to produce a boolean |

The private offline callbacks must write their own handle/token to the provided cell and retrieve their private state through that stored handle, instead of treating the cell address as their PCM-state object. Close receives a pointer to the handle cell, while the engine continues passing that same cell address to all callbacks. OEM Start/Stop additionally perform microphone/IPC actions; private offline equivalents must omit those actions.

Other independently checked prerequisites: auxiliary 12-byte callback record may be NULL (`1001B6C4`); CNC16 callbacks are only stored by `1001C19C` and `1001C04C` during construction, so quiet zero-return CNC16 callbacks do not cause this immediate Open failure. `1001B0EC` is called with its persistence-load argument zero. Thread constructor `10020D5C` separately returns the same `87602001` if CreateThread returns NULL; native callback diagnostics distinguish that case.
