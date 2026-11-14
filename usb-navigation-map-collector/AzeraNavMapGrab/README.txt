AZERA TRAFFIC LOOKUP COLLECTOR

Copy the AzeraNavMapGrab folder onto the root of your working USB.
From the headunit Windows CE desktop open:
My Device > DiskB > AzeraNavMapGrab > AzeraNavMapGrab.exe

It copies only \DiskA2\MAP\MAPDATA\NA_LE.haftlt, verifies the USB
copy by byte count and CRC32, then shows the result. No installation.
Internal files are read-only; all output is written to USB DiskB.
Existing backups are preserved in separate numbered run folders.

Bring the entire Azera-navigation-map-backup folder back to the project,
including report.txt, even if the collector reports a missing file/error.
The large primary map and numbered map chunks are not copied.
Run while parked with reliable power and keep USB connected until finished.
The collector checks space against the target's size plus 1 MB.
Stop copy cancels between operations; partial output is not a verified backup.

Built for native ARM Windows CE. Physical headunit trial still required.
