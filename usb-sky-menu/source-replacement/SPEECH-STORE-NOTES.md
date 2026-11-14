# Speech storage provider: partial implementation

`runtime/speech-store.c` owns immutable, versioned records. Each contains a
versioned header, exact logical key, payload length, CRC32, payload, and footer.
File identities combine two 32-bit key hashes; loading still compares the
complete key, so an identity collision cannot silently return another key.
Checksums detect accidental corruption; they are not authentication.

Saving creates a new `.stage` file exclusively, writes bounded chunks, flushes,
closes, and verifies its exact submitted bytes. It then moves that file to a
new `.bin` generation and verifies it again. The prior revision remains intact.
No file is overwritten or deleted. A failed close or ambiguous publication
retains the handle/evidence and blocks further operations. Incomplete stages
are excluded from reads but count when selecting the next unused generation.
The latest published record must validate; a corrupt latest revision never
causes an automatic fallback to stale settings.

`runtime/speech-store-ce.c` binds real CE file APIs and native allocation under
`\DiskA3\GMarket-replacement-v1\SpeechStore-v1`. It maps profile/DSM and cache
keys into separate namespaces. No logical SDK path becomes a writable factory
path. Bind once under the exclusive speech worker; the main controller has
not integrated this provider yet. Returned profile allocations must be adopted
before assets are pinned for engine creation. Failed reads may return a partial
caller-owned allocation; retain or explicitly release it, never pass it to SDK.

Writes reserve space against a 64 MiB record budget, rounding each retained file
to 4 KiB. The scan includes abandoned stages, refuses unknown entries and
directories, rejects high file sizes and arithmetic overflow, and limits entry
count. This is a bounded allocation estimate: actual headunit allocation units,
metadata overhead, and power-loss durability are unverified. A lower actual
free-space limit causes normal write failure before publication. Revision
compaction and explicit repair/quarantine are still required for everyday use;
reaching the budget causes a visible failure instead of unlimited accumulation.

Evidence:

- `speech-store-arm-validation.json`: 104 checks execute production ARM record
  ownership and persistence logic with faulted file boundaries.
- `speech-store-ce-arm-validation.json`: 27 checks execute production CE
  namespace parsing, exact quota boundaries, entry limits, missing directories,
  malformed names, and failed enumeration ownership with fixture find APIs.
- `speech-store-native-validation.json`: 49 checks use actual original-ROM CE
  enumeration, file IO, allocation and maintained service callbacks. They cover
  profile append/reset, DSM data, multi-chunk cache commit and borrowing,
  readback from a fresh owner, incomplete staging, generation selection,
  corrupt-latest refusal, oversized reservation, and unknown-file refusal.

The native probe requires an emulator-only marker and refuses existing DiskA
or DiskA3. It creates only a disposable RAM namespace and synthetic user data.
It reuses the private emulator host and captures no framebuffer series. The
probe executable is excluded from the development installation ZIP.

None of this establishes real SDK callback execution, process restart on
persistent headunit storage, interrupted power recovery, speech rendering,
navigation sound authority, or physical readiness.
