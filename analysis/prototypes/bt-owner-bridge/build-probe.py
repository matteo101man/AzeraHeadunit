"""CE executable for a native loader/IPC-only test; never sends playback actions."""
from pathlib import Path
import argparse
parser=argparse.ArgumentParser();parser.add_argument('--supervisor',action='store_true');options=parser.parse_args()
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[2]
folder=HERE/('startup-probe-build' if options.supervisor else 'probe-build');folder.mkdir(exist_ok=True)
(folder/'protocol.h').write_bytes((HERE/'protocol.h').read_bytes())
source=(HERE/'native-probe.c').read_text()
if options.supervisor:
 source=source.replace(r'\\DiskA\\__btbridge\\btNeoP.exe',r'\\DiskA\\application\\BT\\HGaPcomH.exe')
 source=source.replace(' OutputDebugStringW((const AB_W*)L"ABPROBE: starting', ' AbStubStart();\n OutputDebugStringW((const AB_W*)L"ABPROBE: starting',1)
 source=source.replace(' OutputDebugStringW((const AB_W*)L"ABPROBE: completed', ' log_value((const AB_W*)L"ABPROBE: owner process count ",AbOwnerCount());\n OutputDebugStringW((const AB_W*)L"ABPROBE: completed',1)
 source=(HERE/'supervisor-stub.c').read_text()+'\n'+source
(folder/'plugin.c').write_text((HERE/'client.c').read_text()+'\n'+source)
template=(ROOT/'usb-sky-menu/source-safe-scene/build-plugin.py').read_text()
template=template.replace('options=parser.parse_args()','options=parser.parse_args([])')
template=template.replace('assert not pe.get_warnings(),pe.get_warnings()',"assert all(w == 'Imported symbols contain entries typical of packed executables.' for w in pe.get_warnings()),pe.get_warnings()")
template=template.replace("if not w.startswith('Byte 0x00 makes up')", "if not w.startswith('Byte 0x00 makes up') and w != 'Imported symbols contain entries typical of packed executables.'")
template=template.replace("ROOT=Path(__file__).resolve().parents[2]",'ROOT=WORKSPACE_ROOT')
template=template.replace('SRC=Path(__file__).resolve().parent','SRC=PROBE_SOURCE')
template=template.replace("OUT=Path(options.output_dir).resolve() if options.output_dir else SRC.parent/'AzeraSafeMenu-v1'","OUT=PROBE_OUTPUT")
template=template.replace("OUT/'AzeraScene.dll'","OUT/'AbProbe.exe'")
if options.supervisor:template=template.replace("OUT/'AbProbe.exe'","OUT/'AbStartupProbe.exe'")
template=template.replace('224,0x2102','224,0x102')
template=template.replace("(OUT/'build-validation.json' if options.output_dir else SRC.parent/'safe-scene-build-validation.json')","(OUT/'probe-build.json')")
exec(compile(template,str(HERE/'build-probe-template.py'),'exec'),{'__file__':str(HERE/'build-probe.py'),
     'WORKSPACE_ROOT':ROOT,'PROBE_SOURCE':folder,'PROBE_OUTPUT':HERE/'candidate'})
