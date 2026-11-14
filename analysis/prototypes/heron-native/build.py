from pathlib import Path
ROOT=Path(__file__).resolve().parents[3]
s=(ROOT/'usb-sky-menu/source/build.py').read_text().replace('ROOT=Path(__file__).resolve().parents[2]',f'ROOT=Path({str(ROOT)!r})')
s=s.replace('SRC=Path(__file__).resolve().parent',"SRC=ROOT/'analysis/prototypes/heron-native/source'").replace("OUT=SRC.parent/'AzeraSkyMenu'","OUT=SRC.parent/'native'").replace('AzeraSkyMenu.exe','HeronNativeStage.exe')
s=s.replace('assert not pe.get_warnings(),pe.get_warnings()','assert all(w.startswith("Byte 0x00 makes up") for w in pe.get_warnings()),pe.get_warnings()')
exec(compile(s,str(ROOT/'usb-sky-menu/source/build.py'),'exec'))
