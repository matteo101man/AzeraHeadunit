# Owner-process callback feasibility (read-only assessment)

## Local firmware evidence

The actual extracted OS has an exported callback gateway, so absence of `CreateRemoteThread` does not by itself prove owner-context callbacks impossible. This assessment does not execute a callback, inject code, load a broker into btNeo, write caches or modify any OEM file.

| Original image/export | Exact implementation evidence |
|---|---|
| `analysis/firmware/os-extracted/fs/Windows/coredll.dll`, `PerformCallBack4`, ordinal1448 | Image base `0x40010000`, RVA `0x165C0`, VA `0x400265C0`: PUSH R4/LR; load literal at `0x400265D8`; BX R4; restore/return. Literal is `0xF101FF88`. This is a real system-call gateway wrapper, not an immediate failure stub. |
| `k.coredll.dll`, same ordinal1448 | Image base `0xC0050000`, RVA `0x166A0`: corresponding callback gateway wrapper. Kernel DLL presence does not grant user applications kernel access. |
| `MapPtrToProcess`, ordinal598 | RVA `0x1657C`: BX LR. It returns the supplied pointer unchanged; it does not establish another process's mapping. |
| `SetProcPermissions`, ordinal611 | RVA `0x1656C`: MOV R0,0; BX LR. Old CE5 permission-mask recipes cannot be used here. |
| `CeGetCallerTrust`, ordinal1395 | RVA `0x17D28`: MOV R0,2; BX LR. |
| `CeGetProcessTrust`, ordinal2510 | RVA `0x1852C`: MOV R0,2; BX LR. Constant trust values do not establish that cross-process execution is permitted. |

The gateway's actual kernel handler, target validation, argument marshalling and caller permission checks have not been recovered in this narrowly scoped assessment. Finding a callable export proves that the gateway exists; it does **not** prove an arbitrary user-mode caller can execute a private function in another process on this OS. Windows Mobile 6 articles often describe CE5 internals; Windows Mobile version numbers are not kernel-version ABI guarantees.

## ABI and safety constraints

The legacy `CALLBACKINFO` model is three 32-bit words (destination process handle, destination function pointer, argument0) followed by three remaining callback arguments. This is a legacy ABI hypothesis to verify against the local kernel, not a header contract verified for this image. No official Microsoft page defining the exact local `PerformCallBack4` ABI was found. Do not infer its semantics from a blog or export name.

Even if the kernel callback contract is recovered, it supplies no stable Bluetooth API. btNeo has no exported getters; singleton/controller offsets and private functions are firmware-specific. The exact observed btNeo SHA-256 is `865589bf8d8014dbbde9c07253a125d4d368293c718197a70a4660971d31536b`. A future experiment would need exact live module identity/base verification, process-handle validity and lifetime checks, owner object initialization checks, and an explicitly proved pointer-marshalling contract. A hash only verifies bytes; it does not prove a singleton is initialized or synchronization is safe.

For example, private profile getter `0x65480` takes controller in R0, slot in R1, destination pointer in R2 and profile type in R3. It is a 92-byte memcpy getter with the `slot == count` bounds bug described in the saved-phone report. A destination buffer in the caller process cannot be assumed valid in btNeo's context. A NULL or stale controller, uninitialized count, failed mapping or process exit could fault inside the OEM process. Other getters may acquire locks, use TLS, expect the native UI thread or initiate side effects; calling them on a foreign callback thread is not made safe by calling the broker “read-only.”

An owner-context callback also does not establish how to queue actions on btNeo's UI/serial thread. Play/Pause and pairing contain state machines and module exchanges. Their private methods should not be promoted directly into Homebrew controls without ownership/threading/state contracts.

## Decision

A manually launched user-mode read-only broker remains **technically plausible but unproved**. The firmware contains a real callback gateway; it has not been proved to offer safe arbitrary owner-process invocation. No persistent OEM patch is inherently required by the mere existence of this gateway, but no supported/stable callback ABI or safe Bluetooth broker has been established. Continue using the proved exported/cache/WM_COPYDATA contracts and read-only persistence list. Treat any future callback experiment as separate research with explicit failure isolation, not a dependency in the released Homebrew app.

Primary Microsoft documentation confirms that CE7 porting replaces old pointer-mapping APIs after the CE6 architecture changes: [Microsoft BSP Porting Guide](https://www.avnet.com/wcm/connect/a75e6360-5e8b-444d-bc92-24f2c0b35843/BSP%2BPorting%2BGuide%2Bfor%2BWindows%2BEmbedded%2BCompact%2B7.pdf?CVID=oU-8Qp8&MOD=AJPERES). Local disassembly above is the stronger evidence for this particular firmware. No third-party callback/injection recipes are treated as an implementation contract.
