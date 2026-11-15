# PC access to the Azera headunit

November 15 implementation: the explicit-start encrypted CE agent, PC file and
desktop client, and current test boundaries are documented in
[USING-PC-ACCESS.md](USING-PC-ACCESS.md). The older inventory below describes
the starting point; it is not the current implementation status.

Requested scope: connect a desktop or laptop to the car; browse every accessible
CE filesystem and mounted drive; transfer files both directions with drag/drop;
view/control the actual CE desktop using the PC keyboard and mouse; also support
direct USB keyboard and mouse input on the headunit. CarPlay remains an active,
separate deliverable and must not be dropped for this feature.

## Current evidence

The original firmware contains `usbhid.dll`, `hidparse.dll`, `kbdhid.dll`,
`MouHid.dll` and `conshid.dll`. The recovered registry registers HID class 3 and
keyboard usage 1_6, mouse usage 1_2 and consumer usage 12_1 clients. These are
existing OS support, not proof that every modern gaming keyboard or wireless
receiver enumerates correctly. The current PC reports keyboard interfaces with
VID/PID 046D:C53F, 1C4F:0002 and 046D:C232. No individual device serial number is
needed for driver support. Standard keyboard/mouse interfaces should be targeted
first; vendor RGB, macros and NKRO features require separate device evidence.

The replacement now collects enabled painted button rectangles for keyboard
focus. Tab/Shift+Tab traverse, arrows move spatially, and Enter/Space activate
through the existing complete pen-contact route. Disabled/hidden/off-panel
targets are excluded; stale page focus, lost foreground and activation repeat
cannot trigger an old control. Mouse input retains the existing Windows CE
WM_MOUSE contact path. This does not claim a physical USB HID driver test.

The registry also has `Drivers\\USB\\FunctionDrivers` entries for RNDIS,
Serial_Class/USBSER_Class and mass storage; the default is Serial_Class. An
active USBFN instance and `ISP1582Function.dll` controller entry exist in the
captured registry. Driver presence does not establish which external connector
exposes device mode or whether it is wired to the visible car USB port.

## Required connection implementation

1. Determine the actual exposed USB role/connector. An ordinary cable cannot
   connect two host-only ports. Prefer an existing accessible CE function port
   with a PC driver, otherwise use a real dual-ended bridge or the ESP32 network
   path. Do not switch the operational car USB controller based on registry
   presence alone. Keep direct-wired feasibility unverified until it enumerates.
2. Build an explicitly started CE maintenance agent and paired PC companion.
   Share its application protocol across suitable serial/USB/network transports.
   Use authentication, bounded frames and session ownership; do not expose an
   unauthenticated desktop/file server by default.
3. Enumerate CE root/mounted volumes, paginate directories, stream reads and
   writes with progress and cancellation, stage uploads and verify completion.
   Surface OS read-only/access-denied errors for ROM or busy files. Avoid raw
   USB mass-storage export of a live filesystem concurrently mounted by CE.
4. Capture the actual CE display with bounded refresh/memory, scale PC pointer
   coordinates to the real panel, forward key/button down and up, and release
   held input on disconnect. CE desktop access must use the existing shell;
   preserve the tested Return behavior instead of starting a second Explorer.
5. Test the production agent with real CE files/display/input in emulation,
   including interrupted transfers, full disk, invalid paths, non-ASCII names,
   changing drives, disconnect/reconnect and held-input cleanup. Then verify
   actual physical USB enumeration and this user's keyboards/mouse when the
   car is available.

The native file backend now passes actual CE filesystem and ARM fault tests;
see `../integration-lab/STATUS-pc-access.md`. PC file transport, the PC companion
UI, desktop streaming and wired enumeration remain unimplemented. These remain required work,
not a declaration of feature completion. Existing native CE desktop access is
documented in `../usb-ce-access/desktop-access-evidence.md`.

## Resources and GitHub

The private source repository is https://github.com/matteo101man/AzeraHeadunit.
It excludes machine credentials, generated binaries, SDKs, firmware/map backups
and caches. New large dependencies/emulator images may use D: to preserve C:
space, as authorized by the owner. At the initial check C: had 32.8 GiB free and
D: had 805.5 GiB free; these are observations, not reserved space.

Primary USB reference: [USB function support on Windows CE](https://developer.toradex.com/windows-ce/knowledge-base/usb-function-driver-wince/).
Actual local firmware/registry evidence takes precedence over assumptions about
another manufacturer's hardware.
