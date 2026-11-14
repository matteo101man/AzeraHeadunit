"""Build v6 separately, preserving every previous package and rollback tool."""
from pathlib import Path
import subprocess,sys,shutil
ROOT=Path(__file__).resolve().parents[2];SRC=Path(__file__).resolve().parent
OUT=SRC.parent/'AzeraSkyMenu-v7';OUT.mkdir(exist_ok=True)
hook=(ROOT/'usb-sky-menu/source/menu-hook.c').read_text()
scene=(SRC/'scene.c').read_text()
bridge_start=scene.index('/* Verified exported')
bridge_end=scene.index('static U32 started;')
bridge=(SRC/'controller.c').read_text()+'\n'
if (SRC/'bluetooth.c').exists():bridge+=(SRC/'bluetooth.c').read_text()+'\n'
bridge+=(SRC/'wifi-launch.c').read_text()+'\n'
scene=scene[:bridge_start]+bridge+scene[bridge_end:]
start,end=hook.index('static int appproc('),hook.index('static int buttonproc(')
(SRC/'plugin.c').write_text(hook[:start].replace('menu_app_version=2','menu_app_version=7')+scene+'\n'+hook[end:])
code=(ROOT/'desktop-emulator/source/build-one.py').read_text()
old=next(x for x in code.splitlines() if x.startswith('SRC=Path('))
code=code.replace(old,f'SRC=Path({str(SRC)!r})').replace("OUT=ROOT/'desktop-emulator'/'native'",f'OUT=Path({str(OUT)!r})')
code=code.replace("(ROOT/'desktop-emulator'/'native'/'build-validation.json')","(SRC.parent/'v7-plugin-build-validation.json')")
runner=SRC/'build-plugin.py';runner.write_text(code);subprocess.run([sys.executable,str(runner)],check=True)
shutil.copyfile(SRC/'build/collector.elf',SRC/'build/plugin-symbols.elf')
prefix=hook[:start];prefix=prefix[:prefix.index('static int usable(')];prefix=prefix[:prefix.index('static H instance,button')]
prefix+='extern void OutputDebugStringW(const W*);\nstatic H instance,app,parent;\nstatic void logline(const W*s){OutputDebugStringW(s);}\n'
scene=scene.replace('0x50000000,0,0,800,480,owner','0x90000000,0,0,800,480,0').replace('CreateWindowExW(0,L("AzeraMenuAppWindow")','CreateWindowExW(8,L("AzeraMenuAppWindow")')
original=(ROOT/'usb-sky-menu/source/prepare.py').read_text();tail=original.split("tail=r'''",1)[1].split("'''",1)[0]
(SRC/'collector.c').write_text('#define AZERA_STANDALONE\n'+prefix+scene+tail)
build=(SRC/'build.py').read_text().replace("OUT=SRC.parent/'AzeraSkyMenu'","OUT=SRC.parent/'AzeraSkyMenu-v7'").replace("'build-validation.json'","'v7-build-validation.json'")
(SRC/'build.py').write_text(build);subprocess.run([sys.executable,str(SRC/'build.py')],check=True)
installer=(ROOT/'usb-sky-menu/source/build-installer.py').read_text().replace("SRC.parent/'AzeraSkyMenu/MatMessage.dll'","SRC.parent/'AzeraSkyMenu-v7/MatMessage.dll'").replace("OUT=SRC.parent/'AzeraSkyMenu'","OUT=SRC.parent/'AzeraSkyMenu-v7'").replace("ROOT/'usb-sky-menu/AzeraSkyMenu/","ROOT/'usb-sky-menu/AzeraSkyMenu-v7/").replace("'installer-build-validation.json'","'v7-installer-build-validation.json'").replace("'usb-sky-menu/installer-emulation-validation.json'","'usb-sky-menu/v7-installer-emulation-validation.json'").replace('animated Hyundai sky menu v3','Hyundai Homebrew Radio v7')
(SRC/'build-installer.py').write_text(installer);subprocess.run([sys.executable,str(SRC/'build-installer.py')],check=True)

# Wi-Fi helper is unchanged; preserve the separately validated v5 binary.
shutil.copyfile(SRC.parent/'AzeraSkyMenu-v5/AzeraWifiCheck.exe',OUT/'AzeraWifiCheck.exe')
