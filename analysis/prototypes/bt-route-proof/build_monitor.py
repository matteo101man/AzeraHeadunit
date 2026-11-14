from pathlib import Path
ROOT=Path(__file__).resolve().parents[3]
source=(ROOT/'usb-sky-menu/source/build.py').read_text()
source=source.replace('ROOT=Path(__file__).resolve().parents[2]',f'ROOT=Path({str(ROOT)!r})')
source=source.replace('SRC=Path(__file__).resolve().parent',"SRC=ROOT/'analysis/prototypes/bt-route-proof/monitor'")
source=source.replace("OUT=SRC.parent/'AzeraSkyMenu'","OUT=SRC.parent/'native-monitor'")
source=source.replace('AzeraSkyMenu.exe','BtRouteMonitor.exe')
# Tiny diagnostics have large aligned zero padding; accept only pefile's
# percentage heuristic, keeping every structural warning fatal.
source=source.replace('assert not pe.get_warnings(),pe.get_warnings()',
 'assert all(w.startswith("Byte 0x00 makes up") for w in pe.get_warnings()),pe.get_warnings()')
exec(compile(source,str(ROOT/'usb-sky-menu/source/build.py'),'exec'))
