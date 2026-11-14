"""Package a read-only native CE window-layout diagnostic using the existing builder."""
from pathlib import Path
root=Path(__file__).resolve().parents[2]
source=(root/'usb-sky-menu/source/build.py').read_text()
source=source.replace('ROOT=Path(__file__).resolve().parents[2]',f'ROOT=Path({str(root)!r})')
source=source.replace('SRC=Path(__file__).resolve().parent',"SRC=ROOT/'analysis/emulator-tools/window-probe/source'")
source=source.replace("OUT=SRC.parent/'AzeraSkyMenu'","OUT=SRC.parent/'native'")
source=source.replace('AzeraSkyMenu.exe','AzeraWindowProbe.exe')
exec(compile(source,str(root/'usb-sky-menu/source/build.py'),'exec'))
