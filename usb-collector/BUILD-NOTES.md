# Azera Windows CE collector

The deliverable is `AzeraCollector-USB.zip`, containing the native executable and launch instructions. Original device files were not modified. The collector is for gathering platform information; it is not a firmware installer.

The source is freestanding C, compiled to ARMv4T ARM instructions with Zig 0.13.0's Clang. The build links an ELF at image base 0x10000, then packages its loadable sections as a PE32 Windows CE GUI image (machine 0x1c2, subsystem 9, subsystem version 4.2). Loadable ARM ABS32 relocations become PE HIGHLOW relocations. Debug relocations are omitted; import-directory fields remain RVAs. This avoids relying on a modern ARMNT/Thumb-2 Windows target for the older CE unit.

Required CE functions are imported by name from coredll.dll. Optional system, registry and Storage Manager functions are resolved at runtime. Missing optional APIs are reported or skipped. Actual availability of the required exports and loader compatibility remains unverified until the unit runs it.

`source/build.py` rebuilds the executable with the locally installed tool dependencies under `analysis/collector-tools`. `source/validate.py` executes the resulting ARM machine code in Unicorn with mocked CE APIs. Run each from the project with Python. Build and emulation outputs are in `build-validation.json` and `emulation-validation.json`.

Validation exercised normal copies including a file larger than the copy buffer, a denied source file, recursive directories, registry value logging, denied registry access, unavailable storage APIs, relocation to another base address, existing output directories, wrong-drive refusal, cancellation, and USB write failure. The mock checks every file-open access mode and creation disposition, verifies every write destination is on DiskB, checks source bytes stay unchanged, and checks copied bytes. Physical-device compatibility, GUI rendering/input, actual Storage Manager enumeration, and extraction of ROM-only files were not tested by that simulation.

Only the fixed USB output root and a fresh numbered run directory can be created. Internal source files are opened with GENERIC_READ and OPEN_EXISTING. Output uses GENERIC_WRITE and CREATE_NEW. Registry operations use read access. There are no format, delete, registry-write, process-launch, or driver DeviceIoControl calls. Partial output is retained after cancellation or write failure.

File-copy source paths are explicitly restricted to Windows and Program Files. DiskA2 is excluded from copying; its presence/size can still appear in volume/storage metadata. Emulator fixtures include a map-drive directory and map file, and assert that neither is opened or copied.

API/layout references: [CE WIN32_FIND_DATA](https://learn.microsoft.com/en-us/previous-versions/windows/embedded/ms892378(v=msdn.10)), [CE GetProcAddress](https://learn.microsoft.com/en-us/previous-versions/ms908453(v=msdn.10)), [CE STOREINFO](https://learn.microsoft.com/en-us/previous-versions/windows/embedded/ms892106(v=msdn.10)), [CE PARTINFO](https://learn.microsoft.com/en-us/previous-versions/windows/embedded/ms891424(v=msdn.10)), and [Microsoft PE format](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format). The store/partition buffer sizes also match constants observed in the supplied OEM updater. No OEM updater functions are called.

Next: run manually from the Windows CE desktop, then inspect the new report and Windows/driver copies. Do not place this utility at the OEM `install.exe` trigger path. A successful collector run establishes standalone execution, not readiness for flashing or a recovery mechanism.
