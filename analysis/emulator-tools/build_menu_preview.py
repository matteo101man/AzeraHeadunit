"""Build the emulator-only RAM staging utility against the exact candidate DLL."""
from pathlib import Path
import zlib, argparse
root=Path(__file__).resolve().parents[2]
src=root/'analysis/emulator-tools/menu-preview/source'
parser=argparse.ArgumentParser()
parser.add_argument('--dll',type=Path,default=root/'usb-sky-menu/AzeraSkyMenu/MatMessage.dll')
parser.add_argument('--ce-helper',type=Path)
parser.add_argument('--scene',type=Path,help='Emulator-only RAM DiskB fixture for a lazy-loaded scene')
args=parser.parse_args()
payload=args.dll.read_bytes()
(src/'expected.h').write_text(f'#define EXPECTED_BYTES {len(payload)}u\n#define EXPECTED_CRC 0x{zlib.crc32(payload):08x}u\n')
if args.ce_helper:
    helper=args.ce_helper.read_bytes()
    with (src/'expected.h').open('a') as f:
        f.write(f'#define EXPECTED_CE_BYTES {len(helper)}u\n#define EXPECTED_CE_CRC 0x{zlib.crc32(helper):08x}u\n')
if args.scene:
    scene=args.scene.read_bytes()
    with (src/'expected.h').open('a') as f:
        f.write(f'#define EXPECTED_SCENE_BYTES {len(scene)}u\n#define EXPECTED_SCENE_CRC 0x{zlib.crc32(scene):08x}u\n')
code=(root/'usb-sky-menu/source/build.py').read_text()
code=code.replace('ROOT=Path(__file__).resolve().parents[2]',f'ROOT=Path({str(root)!r})')
code=code.replace('SRC=Path(__file__).resolve().parent',f'SRC=Path({str(src)!r})')
code=code.replace("OUT=SRC.parent/'AzeraSkyMenu'","OUT=SRC.parent/'native'")
code=code.replace('AzeraSkyMenu.exe','AzeraMenuPreviewStage.exe')
code=code.replace('assert not pe.get_warnings(),pe.get_warnings()',
    "assert all(w.startswith('Byte 0x00 makes up') for w in pe.get_warnings()),pe.get_warnings()")
# This tiny utility has mostly section/header alignment padding. Keep all
# structural PE warnings fatal; allow only pefile's zero-content heuristic.
exec(compile(code,str(root/'usb-sky-menu/source/build.py'),'exec'))
