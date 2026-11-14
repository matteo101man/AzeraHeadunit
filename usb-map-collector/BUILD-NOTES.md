# Targeted primary map collector

The owner requested a separate program to retrieve the configured primary map
`\DiskA2\MAP\MAPDATA\NA_LE.hafp`, absent from the current desktop backup.
The real firmware already requests this exact filename. Its numbered map data
files are not valid direct substitutes in the tested initialization path.

`source/collector.c` is a freestanding ARM CE utility. It opens only that internal
file, using GENERIC_READ/OPEN_EXISTING and read sharing. All created directories,
files and renames are confined to a new numbered run beneath USB DiskB's
Azera-map-backup. Earlier backups are preserved. Filename enumeration is bounded
and nonrecursive, and only lists the primary/numbered file metadata.

Copying uses an aligned 64 KiB buffer, compares the byte count with the reported
source size, flushes output, reopens the USB copy read-only, and compares CRC32
and byte count. Only after verification does it rename the partial file to the
final filename. Failures retain a partial file and report; they never modify the
internal source. There are no storage-driver commands, registry modifications,
firmware updates or installer actions. The utility checks USB launch location
and space, rejects files over the single-file FAT32 limit, and supports stopping
between operations. A blocked synchronous CE file API cannot be interrupted.

Build: `python source/build.py`. This reuses the established ARMv4T ELF to
Windows CE PE32 builder from the platform collector, with HIGHLOW relocations.
The generated PE's 28 imported functions and optional GetDiskFreeSpaceExW were
checked against the owner's extracted original coredll.dll export table.
`build-validation.json` records structure, imports, relocations and executable hash.

Validation: `python source/validate.py` executes the actual generated ARM code
in Unicorn with mocked CE filesystem/UI APIs. Twenty cases cover exact content
copy/readback, relocation, previous backups, absent/empty/locked source, wrong
launch drive, USB space/size limit, short writes, read failures, early EOF,
size changes, flush failure, readback corruption, rename failure, cancellation
during copy/verification and report failure. Every case verifies preservation
of all original fixtures and that only the exact internal source can be opened.
These tests establish behavior under the modeled APIs; the physical headunit's
loader, sharing policy and USB timing require the owner's trial.
