"""Generate an exact-file variant of the already validated primary collector."""
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
HERE = Path(__file__).resolve().parent
ORIGINAL = ROOT / 'usb-map-collector'

def variant(text):
    return (text.replace('usb-map-collector', 'usb-navigation-map-collector')
                .replace('AzeraMapGrab', 'AzeraNavMapGrab')
                .replace('Azera-map-backup', 'Azera-navigation-map-backup')
                .replace('NA_LE.hafp', 'NA_LE.haftlt')
                .replace('PRIMARY MAP COLLECTOR', 'TRAFFIC LOOKUP COLLECTOR')
                .replace('Primary Map Collector', 'Traffic Lookup Collector')
                .replace('PRIMARY AND NUMBERED FILE METADATA (no numbered files copied)',
                         'MATCHING FILE METADATA (only the exact lookup file is copied)'))

for name in ('collector.c', 'build.py', 'validate.py'):
    source = (ORIGINAL / 'source' / name).read_text(encoding='utf-8')
    assert 'NA_LE.hafp' in source or name == 'build.py'
    (HERE / name).write_text(variant(source), encoding='utf-8')

out = HERE.parent / 'AzeraNavMapGrab'
out.mkdir(exist_ok=True)
(out / 'README.txt').write_text('''AZERA TRAFFIC LOOKUP COLLECTOR

Copy the AzeraNavMapGrab folder onto the root of your working USB.
From the headunit Windows CE desktop open:
My Device > DiskB > AzeraNavMapGrab > AzeraNavMapGrab.exe

It copies only \\DiskA2\\MAP\\MAPDATA\\NA_LE.haftlt, verifies the USB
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
''', encoding='utf-8')
print('Prepared exact-file collector sources; original collector unchanged.')
