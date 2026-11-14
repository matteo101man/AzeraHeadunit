# Bluetooth/phone decompilation report

The selected native Windows CE ARM Bluetooth/phone application and dependencies now have a searchable Ghidra corpus: 13 binaries, 10,725 functions, including 3,291 Bluetooth functions. Every recorded unwind entry is represented and no pseudocode export failed. This does not guarantee exact source, correct types, complete classification of executable bytes, or a recompilable OEM application. Original ARM tests verified factory playback toggle/gates, selected-service notification writes and navigation payloads. Full Homebrew integration remains incomplete because newly recovered private controls have no verified external hosting/IPC interface. No deployment or live call was performed.

Authorization: owner requested execution of the plan. See [scope](work/bluetooth-decompile-20261008/scope.md) and [timeline](work/bluetooth-decompile-20261008/timeline.md). Report flavor: ordinary reverse engineering; malware classification is inapplicable.

## Inputs and reproducibility

btNeoP SHA256: `865589bf8d8014dbbde9c07253a125d4d368293c718197a70a4660971d31536b`. The [manifest](analysis/bluetooth-re/manifest.json) contains all hashes, PE layouts, imports and dependencies. [Coverage verification](analysis/bluetooth-re/coverage-summary.json) confirms unchanged originals, complete artifact membership, zero missing unwind entries and matching repeated Bluetooth export inventory. Repeat export reuses the saved project; it is not an independent clean import.

Ghidra 12.1.4, Java 21, recovered CE export maps, Python/pefile and Unicorn were used. See [reproduction commands](analysis/bluetooth-re/README.md). Project: `analysis/bluetooth-re/projects/AzeraBluetooth.gpr`. Semantic warnings and executable gaps remain listed per binary.

## Evidence, findings and integration path

| Evidence | Finding | Consequence |
|---|---|---|
| E-001: manifest, ordinal maps and coverage summary | Native owner/dependencies recovered; no reusable btNeo API exports | Private VAs cannot be called directly in HGAMedia |
| E-002: recovered-contract-validation.json, 0x2EE24/0x69770 | Toggle sends play/pause key press/release; owner gates suppress it | Private contract recovered; verified owner adapter needed |
| E-003: 0x72A64/0x6AF20/0x6AFB0, four ARM transitions | Profile +41/+43 change on service connection events | Saved zeros cannot prove missing remote-control capability |
| E-004: external-dispatch-validation.json | All C9/52 payloads checked; only 0/1 yield previous/next | No guessed play/pause extension |
| E-005: module tables and response callback registry | Variant formats and callback destinations recovered | Logical argument count differs from machine-word tuple marshalling |
| E-006: database-schema.json | Four offline databases pass integrity checks | Safe fresh owner snapshot still needed |
| E-007: contracts.md call/metadata paths | Call exports have broader effects; song tags are outbound telematics | Call typing incomplete; metadata query not demonstrated |

```mermaid
flowchart LR
    H[Homebrew in HGAMedia] -->|Existing source and skip requests| P[HGaPcomH IPC owner]
    P --> U[UComH MICOM writer]
    P --> B[btNeo Bluetooth controller]
    B --> M[Module serializer and responses]
    A[Owner adapter: unresolved] -.->|Private controls| B
```

The adapter is proposed, not implemented. HGaPcomH retains COM4 and factory registrations. Detailed address contracts are in [contracts.md](analysis/bluetooth-re/contracts.md).

## Validation and limits

523 new original ARM cases passed: 11 playback/service cases and 512 dispatch/navigation cases. Fixtures supplied synthetic owner state; OS functions, secondary effects and terminal endpoints were intercepted as documented. Dispatcher enumeration establishes destinations, not full downstream behavior. No physical negotiation, CE cross-process callback, phone acknowledgement or speaker audio was verified.

No new Homebrew DLL was built. Existing routing, previous/next and saved-device display remains unchanged. No verified independent external play/pause or arbitrary-device management API was established; incomplete call paths were not exposed.

## Remaining work

Next offline task: establish genuine owner hosting/event-thread dispatch and the exact CE callback ABI, or find supported factory IPC. This is an unresolved implementation question, not solely a hardware test. Public connection/call semantics and completion notifications need more typing. Metadata remains unresolved.

The [integration matrix and car procedure](analysis/bluetooth-re/integration-status.md) separates contracts, APIs, implementation and physical results. Follow [progress.md](analysis/bluetooth-re/progress.md) for continuation; bulk decompilation need not be repeated.
