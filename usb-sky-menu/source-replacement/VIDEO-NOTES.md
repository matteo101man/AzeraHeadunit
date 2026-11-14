# Retained video ownership contract

The original 35,840-byte `LibVideo.dll` is now in the existing Ghidra corpus:
159 exported function records, zero decompile failures and no missing recorded
unwind seeds. Literal pools and uncovered ranges remain recorded; decompiled C
is approximate. SHA256:
`8041cc4cb2b6e48483e39f43f59f24d90e193366346cd65628843463d942b95a`.

`analysis/bluetooth-re/validate_video_contract.py` executes original ARM code
for 368 lifecycle, switch and signal-query checks. All external APIs and the
backup restore, video-size and brightness helpers are fixture boundaries.
This establishes caller branches and state mutations, not driver behavior.

Initialization at `0x1048d0` stores the recipient window, creates a worker at
`0x104278`, applies thread priority 3, reads backup group `0x25`, and calls video
size/codec setup. It returns 1 even when thread creation returns zero. A retained
nonzero worker handle prevents another creation; calling Init still changes the
recipient window and repeats backup/size setup. Loading this DLL does not prove
that these dependencies or video resources have initialized successfully.

Begin at `0x1015dc` returns 1 even without a worker. With a worker it marks
presentation requested and signals its event. Close at `0x101684` resets that
event and requests presentation to stop. It leaves the worker handle and run
flag intact, with no join or thread close. The destructor at `0x104830` clears
the run flag and force-terminates the worker without waiting, then closes event
handles. The replacement must not treat Close as permission to unload a DLL
containing a live worker or copy this forced-termination policy.

SetRearviewStatus at `0x101778` changes the mode/configuration field only.
ShowRearView at `0x101a74` changes either the camera field or a separate PGS
field, based on that configuration. Active camera requests raise worker priority
to 2 and request Begin. Repeated requests can skip the restart. Return values
are stored states: a zero return on the PGS path can accompany a successful
presentation request, so they are not general success/failure results.

Authority `0x16` sends a synchronous `B002 / 25 / 7` message before starting.
Camera exit restarts presentation only for selected authorities. Authority
`0x12` with the related state value 2 posts `B002 / 12 / 2`. Their full meaning,
recipient handling, foreground and audio arbitration still require integration.

The worker checks `CAM1:` using decoder initialization IOCTL `0x01010408` and
single-byte state query `0x01010438`; its rendering path separately uses
DirectDraw surfaces and frame-control IOCTL `0x01010410`. A valid query byte
indicates signal when bit 0 is set except for `0x4B`, which is explicitly absent.
The factory query ignores the state-query API result, so a failed call that
modifies output can falsely indicate signal. Input epochs also affect the
factory query outcome; a signal bit alone cannot establish a displayed frame.

`runtime/camera-signal.c` implements the bounded query-byte parser. Failed reads
produce unknown and clear the output, while null or non-single-byte input is
rejected. Its 520 compiled ARM checks cover all byte values, all failed-read
values, malformed lengths and output arguments. A caller must already own and
initialize the camera interface. The parser does not open or configure CAM1,
grant ownership, create DirectDraw surfaces, or present an image. It is not
connected to a live application backend yet.

Next integration work is retained Comm/Backup/codec initialization in the video
owner, window-message handling, cooperative worker lifecycle, camera-frame
ownership and navigation-compatible foreground arbitration. Actual camera,
illumination, parking overlays and physical validation remain pending. Normal
startup transport and replacement activation remain disabled.
