# Storage browsing and the matching icon interface

The browser reads directories in fixed 64-entry batches. Next crosses a batch
boundary on a worker; Previous can return to an earlier batch. A single extra
eligible entry establishes whether another batch exists. Only one batch is
retained in memory. The worker re-enumerates the directory for the requested
offset; a changing directory is not a filesystem snapshot. Refresh resets to
the beginning. Individual filesystem calls may still stall in CE; shutdown
retains buffers and waits for the actual worker rather than reusing them.

Closing cancels a scan between filesystem calls. Failed file/search-handle
closes retain ownership for cleanup or explicit retry. Empty results 2 and 18
are accepted as an empty folder only if GetFileAttributes confirms that the
directory currently exists. The original ROM supplied the error-18 case.
Missing paths, read errors and disconnection failures disable stale entries.
Dot-prefixed names are allowed, while dot/dot-dot, unsafe names and reparse
points are skipped. Files under 1 KiB show their actual byte size. Preview is
still a bounded 64-byte hex read, not media playback.

Seven generated icons use the K.K. home screen as their style reference: soft
cel shading, blue outlines, warm ivory and muted mint. They replace action
captions on the main hubs, footer and common controls. Data such as filenames,
network names, dates, frequencies and keyboard characters remains readable.
Puffy outlines, shading and highlights match the home page's buttons.

`pack-aero-icons.py` encodes 40/56-pixel premultiplied BGRA resources. The 14
packed resources contain 132,608 bytes of pixels. Native DIB/DC caches are created
once per used icon and released with the renderer. AlphaBlend composites real
transparent edges over the button shading, avoiding rectangular background
patches. Rendering needs no PNG decoder, file read or per-frame pixel conversion.
32-pixel secondary controls scale the 40-pixel source. Native CE rendering and
the exact alpha/cache/release path have separate evidence.

Button artwork bounces briefly while the hitboxes stay fixed. Tap animation
uses the existing 40-ms cadence for at most 480 ms, then static pages return to
200-ms redraws. Worker polling is unchanged. Status badges pulse at the static
cadence; this is a scheduler policy, not a physical frame-rate measurement.
Error, unavailable, disconnected and waiting symbols replace selected status
messages. Tapping a badge opens its actual diagnostic text; dismissing that
panel does not issue hardware commands. Multiple badges retain separate details.

ARM evidence covers 1,025 files, forward/backward batch traversal, empty folders,
read failures, scan cancellation and retained cleanup ownership. Icon tests
cover premultiplied pixels, invalid bounds, cache reuse/release, stable navigation,
bounce expiry and status detail behavior. The actual CE ROM test independently
enumerates 150 fixture files, visits all three batches, previews file 124's exact
bytes, checks empty/removal/recovery, opens a status detail panel and joins on
close. These use an emulated mount, not a physical SSD or USB attachment.

Current proof and screenshot hashes are checked by
`integration-lab/verify-storage-aero.py`. CarPlay implementation and the new
car/Android/iPhone microphone settings remain separate ongoing work in
`integration-lab/UI-CARPLAY-MIC-WORK.md`.
