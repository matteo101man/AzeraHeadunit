"""Build v6 separately, preserving every previous package and rollback tool."""
from pathlib import Path
import subprocess,sys,shutil
ROOT=Path(__file__).resolve().parents[2];SRC=Path(__file__).resolve().parent
OUT=SRC.parent/'AzeraSkyMenu-v10';OUT.mkdir(exist_ok=True)
hook=(ROOT/'usb-sky-menu/source/menu-hook.c').read_text()
# Keep car diagnostics working when older runtime logs remain on the USB.
hook=hook.replace('extern U32 GetLastError(void);','extern U32 GetLastError(void);\nextern U32 GetFileAttributesW(const W*);')
hook=hook.replace('logh=CreateFileW(p,0x40000000u,1,0,1,0x80,0);','if(GetFileAttributesW(p)!=0xffffffffu)continue;logh=CreateFileW(p,0x40000000u,1,0,1,0x80,0);')
hook=hook.replace('static int appproc(', 'static H ce_button;\nstatic int appproc(',1)
scene=(SRC/'scene.c').read_text()
bridge_start=scene.index('/* Verified exported')
bridge_end=scene.index('static U32 started;')
bridge=(SRC/'controller.c').read_text()+'\n'
if (SRC/'bluetooth.c').exists():bridge+=(SRC/'bluetooth.c').read_text()+'\n'
bridge+=(SRC/'wifi-launch.c').read_text()+'\n'
bridge+=(SRC/'audio-probe.c').read_text()+'\n'
bridge+=(SRC/'earcon.c').read_text()+'\n'+(SRC/'beat.c').read_text()+'\n'
scene=scene[:bridge_start]+bridge+scene[bridge_end:]
start,end=hook.index('static int appproc('),hook.index('static int buttonproc(')
tail_hook=hook[end:].replace('if(!message||disabled||creating||(app&&IsWindow(app)))return 0;', 'if(message){U32 now=GetTickCount();earcon_observe(message->msg,message->lp);earcon_update(now);if(!app)beat_cleanup(now);}if(!message||disabled||creating||(app&&IsWindow(app)))return 0;')
tail_hook=(SRC/'ce-button.c').read_text()+'\n'+tail_hook
tail_hook=tail_hook.replace('if(m==0x202){openapp();return 0;}', 'if(m==0x202){if(h==ce_button)ce_launch();else openapp();return 0;}')
tail_hook=tail_hook.replace('if(m==0x100&&(w==13||w==32)){openapp();return 0;}', 'if(m==0x100&&(w==13||w==32)){if(h==ce_button)ce_launch();else openapp();return 0;}')
tail_hook=tail_hook.replace('f.height=-26;', 'f.height=h==ce_button?-20:-26;')
tail_hook=tail_hook.replace('DrawTextW(dc,L("Homebrew")', 'DrawTextW(dc,h==ce_button?L("CE Desktop"):L("Homebrew")')
tail_hook=tail_hook.replace('if(m==2){button=0;return 0;}', 'if(m==2){if(h==ce_button)ce_button=0;else button=0;return 0;}')
tail_hook=tail_hook.replace('if(button&&IsWindow(button)&&candidate==parent)return 0;', 'if(button&&IsWindow(button)&&candidate==parent){ce_sync(r.right);return 0;}')
tail_hook=tail_hook.replace('if(button&&IsWindow(button))DestroyWindow(button);button=0;parent=candidate;', 'if(ce_button&&IsWindow(ce_button))DestroyWindow(ce_button);ce_button=0;if(button&&IsWindow(button))DestroyWindow(button);button=0;parent=candidate;')
tail_hook=tail_hook.replace('creating=0;return 0;\n}', 'ce_sync(r.right);creating=0;return 0;\n}')
tail_hook=tail_hook.replace('if(why==0&&logh', 'if(why==0){ce_close_process();earcon_close();beat_close();}if(why==0&&logh')
(SRC/'plugin.c').write_text(hook[:start].replace('menu_app_version=2','menu_app_version=10')+scene+'\n'+tail_hook)
code=(ROOT/'desktop-emulator/source/build-one.py').read_text()
old=next(x for x in code.splitlines() if x.startswith('SRC=Path('))
code=code.replace(old,f'SRC=Path({str(SRC)!r})').replace("OUT=ROOT/'desktop-emulator'/'native'",f'OUT=Path({str(OUT)!r})')
code=code.replace("(ROOT/'desktop-emulator'/'native'/'build-validation.json')","(SRC.parent/'v10-plugin-build-validation.json')")
runner=SRC/'build-plugin.py';runner.write_text(code);subprocess.run([sys.executable,str(runner)],check=True)
shutil.copyfile(SRC/'build/collector.elf',SRC/'build/plugin-symbols.elf')
prefix=hook[:start];prefix=prefix[:prefix.index('static int usable(')];prefix=prefix[:prefix.index('static H instance,button')]
prefix+='extern void OutputDebugStringW(const W*);\nstatic H instance,app,parent;\nstatic void logline(const W*s){OutputDebugStringW(s);}\n'
scene=scene.replace('0x50000000,0,0,800,480,owner','0x90000000,0,0,800,480,0').replace('CreateWindowExW(0,L("AzeraMenuAppWindow")','CreateWindowExW(8,L("AzeraMenuAppWindow")')
original=(ROOT/'usb-sky-menu/source/prepare.py').read_text();tail=original.split("tail=r'''",1)[1].split("'''",1)[0]
(SRC/'collector.c').write_text('#define AZERA_STANDALONE\n'+prefix+scene+tail)
build=(SRC/'build.py').read_text().replace("OUT=SRC.parent/'AzeraSkyMenu'","OUT=SRC.parent/'AzeraSkyMenu-v10'").replace("'build-validation.json'","'v10-build-validation.json'")
(SRC/'build.py').write_text(build);subprocess.run([sys.executable,str(SRC/'build.py')],check=True)
(SRC/'installer.c').write_text((ROOT/'usb-sky-menu/source-v7.1/installer.c').read_text().replace('Radio v7','Radio v10'))
installer=(ROOT/'usb-sky-menu/source-v7.1/build-installer.py').read_text().replace('AzeraSkyMenu-v7.1','AzeraSkyMenu-v10').replace('AzeraSkyMenu-v7','AzeraSkyMenu-v10').replace('v7.1-installer','v10-installer')
(SRC/'build-installer.py').write_text(installer);subprocess.run([sys.executable,str(SRC/'build-installer.py')],check=True)

# Wi-Fi helper is unchanged; preserve the separately validated v5 binary.
shutil.copyfile(SRC.parent/'AzeraSkyMenu-v5/AzeraWifiCheck.exe',OUT/'AzeraWifiCheck.exe')
