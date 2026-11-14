# Standalone system information

The Settings system-information page reads the operating system and memory from
the running Windows CE device. Opening the page or tapping Refresh information
queries `GetVersionExW` and `GlobalMemoryStatus` once. Painting and animation do
not query either API. No registry or device settings are changed.

`GM_SYSTEM_VERSION` uses the 276-byte ARM CE `OSVERSIONINFOW` layout: five DWORDs
and 128 UTF-16 characters. Its size is initialized before `GetVersionExW`; a
nonzero API return sets validity bit 1. The version and build are the operating
system's reports, rather than a hardcoded expected ROM version. The service-pack
description and platform identifier are retained for diagnostics but not shown.

`GM_SYSTEM_MEMORY` uses the 32-byte `MEMORYSTATUS` layout of eight DWORDs. The size
is initialized before `GlobalMemoryStatus`, which has no return status. Validity
bit 2 requires the returned size to match, nonzero total physical memory,
available physical memory no greater than total, and a load percentage at most
100. Failed or implausible results display Information unavailable. Each refresh
clears the previous structures and validity before calling the APIs, so old
successful values cannot masquerade as a new successful refresh.

RAM is shown in KiB, rounded down from returned bytes. These are CE physical
memory values; they do not claim storage capacity, installed chip capacity, or
available process address space. Available RAM is a snapshot and can change
after refreshing. Hardware-controls status captures the existing controller
initialization state at that same refresh. It does not imply that every source,
audio path, vehicle feature or driver has been verified. Software version uses
the current `GM_VERSION` compiled into the standalone build.

Both APIs exist in the supplied ROM's COREDLL export map
(`analysis/firmware/coredll-exports.json`): `GetVersionExW` ordinal 717 and
`GlobalMemoryStatus` ordinal 88. The latter is also an original HGAMedia import.
The integrated application's original-ROM emulator test opens this page through
the actual Settings tap handler, compares the displayed OS major version with
GetVersionExW, checks valid nonzero physical memory and bounded available memory,
and exercises Refresh. The native report pins the executable, sources and runner.
This verifies private guest UI/API behavior. Physical-device feature parity and
complete hardware diagnostics are not established by this page.

Integration contract: include `ui/system-info.c` after the scene's text, drawing
and controller helpers; call `gm_system_info_open` when entering the page,
`gm_system_info_draw` after drawing its title, and `gm_system_info_tap` for page
touches. The refresh hit area is x=410..759, y=348..387 on the 800x480 screen.
Content ends at y=420, before the navigation row at y=424. The main page owner
provides navigation and Settings entry handling. No private native runner or
device transport is started by this module.
