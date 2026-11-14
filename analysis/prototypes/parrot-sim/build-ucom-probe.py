"""Startup probe variant with the scripted UComH stand-in; output in parrot-sim/candidate."""
from pathlib import Path
import shutil
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[2];BRIDGE=ROOT/'analysis/prototypes/bt-owner-bridge'
folder=HERE/'probe-build';folder.mkdir(exist_ok=True);out=HERE/'candidate';out.mkdir(exist_ok=True)
for name in ('btNeoP.exe','ABH.dll','AbProbe.exe'):shutil.copyfile(BRIDGE/'candidate'/name,out/name)
(folder/'protocol.h').write_bytes((BRIDGE/'protocol.h').read_bytes())
source=(BRIDGE/'native-probe.c').read_text()
source=source.replace(r'\\DiskA\\__btbridge\\btNeoP.exe',r'\\DiskA\\application\\BT\\HGaPcomH.exe')
source=source.replace(' OutputDebugStringW((const AB_W*)L"ABPROBE: starting',' AbStubStart();\n OutputDebugStringW((const AB_W*)L"ABPROBE: starting',1)
source=source.replace(' OutputDebugStringW((const AB_W*)L"ABPROBE: completed; no playback or phone action sent\\r\\n");return 0;',
 ' OutputDebugStringW((const AB_W*)L"ABPROBE: completed; no playback or phone action sent\\r\\n");for(;;)Sleep(1000);return 0;',1)
assert 'for(;;)Sleep(1000)' in source
source=(HERE/'ucom-stub.c').read_text()+'\n'+source
(folder/'plugin.c').write_text((BRIDGE/'client.c').read_text()+'\n'+source)
template=(ROOT/'usb-sky-menu/source-safe-scene/build-plugin.py').read_text()
template=template.replace('options=parser.parse_args()','options=parser.parse_args([])')
template=template.replace('assert not pe.get_warnings(),pe.get_warnings()',"assert all(w == 'Imported symbols contain entries typical of packed executables.' for w in pe.get_warnings()),pe.get_warnings()")
template=template.replace("if not w.startswith('Byte 0x00 makes up')", "if not w.startswith('Byte 0x00 makes up') and w != 'Imported symbols contain entries typical of packed executables.'")
template=template.replace("ROOT=Path(__file__).resolve().parents[2]",'ROOT=WORKSPACE_ROOT')
template=template.replace('SRC=Path(__file__).resolve().parent','SRC=PROBE_SOURCE')
template=template.replace("OUT=Path(options.output_dir).resolve() if options.output_dir else SRC.parent/'AzeraSafeMenu-v1'","OUT=PROBE_OUTPUT")
template=template.replace("OUT/'AzeraScene.dll'","OUT/'AbStartupProbe.exe'")
template=template.replace('224,0x2102','224,0x102')
template=template.replace("(OUT/'build-validation.json' if options.output_dir else SRC.parent/'safe-scene-build-validation.json')","(OUT/'probe-build.json')")
exec(compile(template,str(HERE/'build-probe-template.py'),'exec'),{'__file__':str(HERE/'build-ucom-probe.py'),
     'WORKSPACE_ROOT':ROOT,'PROBE_SOURCE':folder,'PROBE_OUTPUT':out})
print('built',out/'AbStartupProbe.exe')
