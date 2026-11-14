# PC maintenance access — November 14

The private repository was created at
https://github.com/matteo101man/AzeraHeadunit. Initial source snapshot:
`089a0d4`. Downloaded tools/SDKs, generated binaries/caches, proprietary backups,
maps and pairing credentials remain local. The lwIP dependency is a pinned public
submodule. PC access and CarPlay remain required unfinished features.

## Keyboard navigation

The common native button renderer now registers enabled rectangles for keyboard
focus, bounded to 128 targets and about 2 KiB of static state. Tab/Shift+Tab
traverse, arrows choose a spatial neighbor, and Enter/Space invoke a complete
contact through the existing capture/pen route. Focus uses matching blue strokes;
the button artwork and bounce animation are preserved. No global keyboard hook,
new OS import, heap allocation or background keyboard capture was added.

Disabled/off-panel/duplicate targets are excluded. Activation auto-repeat,
background/hidden windows and stale page focus cannot trigger a control. Lost
focus/hide/capture cancels keyboard state. A page change starts Tab at its first
target even when the previous page used identical rectangles. Existing legacy
home shortcuts remain available before entering Tab navigation. Some legacy
controls drawn outside the common button renderer still need explicit focus
registration; this is not yet a complete accessibility audit of every screen.

Nine ARM integration groups pass in `validate-keyboard-ui.py`. The current
original-ROM native run also navigates Settings to Clock with Tab/Right/Enter
and Sources to USB with Tab/Space, using actual CE window messages, and passes
the existing pen, file-browser, clock, time-zone, format, IPC, singleton and
joined-shutdown checks. No physical keyboard/USB HID driver test was performed.

Current app: 773,632 bytes, 111 original-ROM-verified imports, SHA256
`ca09c72fad2a111a9752078500b1617f6d22ccb01a1f112fb6fbe60d8e90028b`.
Native frames: `azera-gmarket-replacement-standalone-frames-1794677872265381900`.
Reports remain in the candidate folder and `source-replacement/build/keyboard-tests`.
Old native probe taps at x500 were updated to the current Clock button center,
x585; they had correctly hit the gap introduced by the earlier 160px hub layout.

## Native file backend

`pc-access/ce-files.c/.h` provide worker-owned directory pagination, bounded
chunk reads with 64-bit offsets, and sequential new-file uploads staged beside
the destination. Exact-size commit flushes/closes then renames. Existing files
are refused rather than deleted; overwrite handling remains a separate required
feature. Root listing exposes actual CE mounted folders instead of assuming a
fixed drive list. UTF-16 paths support non-ASCII file names; wildcards, UNC,
device-colon syntax, dot components and trailing-dot/space aliases are refused.
Reparse entries/ancestors are rejected. Native OS access-denied/read-only errors
are retained for the eventual client. This is filesystem-level access, not a
raw disk/flash-sector service.

Fourteen ARM fault groups cover partial reads/writes, failed flush/close/rename/
delete, retained handle ownership, retry/abort, invalid paths, output limits,
exact size and job token. Failed cleanup keeps the context owned until cleanup
succeeds; no forced thread termination or lost handle is used.

Original-ROM native run:
`analysis/prototypes/usb-startup/pc-files-1794678323264484900`.
It passes root and multi-page directory listing, five chunks totaling 131,333
bytes, a Unicode destination, offset/EOF reads, refusal of an existing target,
wrong-token refusal and cancelled/short upload cleanup. The PC independently
compares the complete real CE output file byte for byte. No staging files remain.
All imported APIs exist in the ROM; no post-dispatch CE exception occurs.

```
python pc-access/test-file-faults.py
python pc-access/test-native-files.py --isolated-host
python pc-access/verify-files.py
```

This private shared-filesystem proof does not provide a PC transport or desktop
stream. The maintenance agent session/authentication, wired role/port detection,
PC drag/drop UI, remote capture/input, safe overwrite policy, physical USB
enumeration and this owner's keyboard/mouse hardware acceptance remain open.
See `pc-access/README.md` for the full required scope and local firmware evidence.

## CarPlay remains active

`STATUS-carplay-pair-verify.md` records eight independent ARM verification
handshakes and failure/lifecycle tests. Saved identities, enrollment/SRP,
encrypted RTSP upgrade, media/video/audio/touch and native physical phone
acceptance are still required. PC maintenance is additional scope, not a
replacement for that work.
