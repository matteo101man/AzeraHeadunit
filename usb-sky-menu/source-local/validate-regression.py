"""Run prior loader and voice/UI contracts against the actual new binaries."""
from pathlib import Path
import json
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1];OUT=HERE.parent/'GMarket-v2-candidate'
source=ROOT/'usb-sky-menu/source-safe-loader/validate-loader.py'
code=source.read_text().replace("ROOT/'usb-sky-menu/AzeraSafeMenu-v1/MatMessage.dll'",f'Path({(OUT/"MatMessage.dll").as_posix()!r})')
code=code.replace(r'\\DiskB\\AzeraSafeMenu-v1\\AzeraScene.dll',r'\\DiskA3\\GMarket-v2\\AzeraScene.dll')
code=code.replace("DLL.parent.parent/'safe-loader-arm-validation.json'","DLL.parent/'loader-validation.json'")
exec(compile(code,str(source),'exec'),{'__file__':str(source)})
source=ROOT/'usb-sky-menu/source-safe-scene/validate-voice-ui.py'
# Use the fixture frozen with this candidate, not newer USB-scene symbols or
# a USB plugin-test.dll that may exist from unrelated work.
code=(HERE/'base/scene/validate-voice-ui.py').read_text().replace("HERE.parent/'AzeraSafeMenu-v1/AzeraScene.dll'",f'Path({(OUT/"AzeraScene.dll").as_posix()!r})')
code=code.replace("HERE/'build/plugin-symbols.elf'",f'Path({(HERE/"scene/build/collector.elf").as_posix()!r})')
code=code.replace('\\DiskB\\AzeraSafeMenu-v1\\', '\\DiskA3\\GMarket-v2\\')
code=code.replace("HERE.parent/'safe-voice-ui-arm-validation.json'",f'Path({(OUT/"voice-ui-validation.json").as_posix()!r})')
# Fixture USB absence for the unrelated UI contracts.
needle="        if name=='GetFileAttributesW' and self.wide(a[0])=="
pos=code.index(needle)
code=code[:pos]+'''        if name=='GetFileAttributesW' and self.wide(a[0]) in (r'\\DiskB',r'\\DiskA3\\GMarket-v2\\AzeraDesktop.exe'):
            u.reg_write(ns['UC_ARM_REG_R0'],0x80 if self.wide(a[0]).endswith('AzeraDesktop.exe') and getattr(self,'ce_installed',False) else 0xffffffff);u.reg_write(ns['UC_ARM_REG_PC'],u.reg_read(ns['UC_ARM_REG_LR']));return
'''+code[pos:]
ns={'__file__':str(source)};exec(compile(code,str(source),'exec'),ns)
x=ns['VoiceUI']();window=x.window()
assert window['rect'][0]&0xffffffff==(-16)&0xffffffff,window
# All logical hit rectangles stay in client coordinates; window translation
# must not offset touch decoding a second time.
x.wake();x.clock_ms+=250;x.requests.clear();x.touch(260,180)
assert 'lSoundSendMuteToggleCode' in [n for n,_ in x.requests]
(OUT/'position-validation.json').write_text(json.dumps({'passed':True,'leftOffsetPx':-16,'window':window,'clientTouchDispatchVerified':True,'physicalDisplayVerified':False},indent=2)+'\n')
print('Left offset and client-coordinate touch dispatch passed')

# The microphone analyzer and its impulse state must be absent from the
# compiled scene. Check the visible ARM timer also clears a previous nod pose
# when no internal PCM source is available; hidden animation is suspended.
x=ns['VoiceUI']()
x.foreground=x.window()['hwnd']
assert 'beat_analyze' not in ns['symbols'] and 'beat_impulse' not in ns['symbols']
if 'beat_bob' in ns['symbols']:x.put(x.address('beat_bob'),8)
x.advance(7)
if 'beat_bob' in ns['symbols']:assert x.word('beat_bob')==0
x.paint()
assert not any(c['kind']=='text' and c.get('text')=='Music sync unavailable' for c in x.commands)
print('Microphone impulse cannot drive K.K.; retired music-sync label is hidden')

# CE Desktop button follows the helper installed with GMarket (not a separate installer).
import struct
inner=ns['ns']
CE=r'\DiskA3\GMarket-v2\AzeraDesktop.exe'
class CEUI(ns['VoiceUI']):
    def __init__(self,installed=True,launch=True):
        self.ce_installed=installed;self.ce_launches=[];self.ce_closed=[];self.ce_ok=launch;self.ce_running=True
        super().__init__()
    def hook(self,u,addr,size,data):
        name=self.shims[addr];a=[u.reg_read(r) for r in inner['REGS']]
        if name=='CreateProcessW' and self.wide(a[0])==CE:
            assert self.wide(a[1])=='--owner 42 111' and a[2:]==[0,0]
            extra=self.words(u.reg_read(inner['UC_ARM_REG_SP']),6);assert extra[:5]==(0,0,0,0,0)
            self.ce_launches.append(self.wide(a[1]));u.mem_write(extra[5],struct.pack('<4I',820,821,902,903));ret=int(self.ce_ok)
        elif name=='CloseHandle' and a[0] in (820,821):self.ce_closed.append(a[0]);ret=1
        elif name=='WaitForSingleObject' and a[0]==820:ret=258 if self.ce_running else 0
        else:return super().hook(u,addr,size,data)
        u.reg_write(inner['UC_ARM_REG_R0'],ret);u.reg_write(inner['UC_ARM_REG_PC'],u.reg_read(inner['UC_ARM_REG_LR']))
    def ce(self):return next((w for w in self.windows.values() if w.get('title')=='CE Desktop'),None)
    def refresh(self):
        self.clock_ms+=2100;self.u.mem_write(0x71e400,struct.pack('<7I',42,0x113,0,0,0,0,0));self.call(self.callback,0x71e400)
ce_cases=[]
x=CEUI(False);assert x.ce() is None and x.window();x.touch(700,435)
ce_cases.append('no helper installed: no CE Desktop button')
x=CEUI();assert x.ce() and x.window();x.touch(700,435)
x.click(x.ce()['hwnd']);assert x.ce_launches==['--owner 42 111'] and x.ce_closed==[821]
x.click(x.ce()['hwnd']);assert len(x.ce_launches)==1
x.ce_running=False;x.click(x.ce()['hwnd']);assert len(x.ce_launches)==2 and 820 in x.ce_closed
ce_cases.append('GMarket-installed helper: button launches exact path with validated owner; one live launcher')
x=CEUI(True,False);x.touch(700,435);x.click(x.ce()['hwnd']);assert not x.ce_closed
ce_cases.append('failed launch leaves state untouched')
x=CEUI();x.touch(700,435);x.ce_installed=False;x.refresh();assert x.ce() is None
ce_cases.append('removing the helper (Uninstall) removes the button')
(OUT/'ce-button-validation.json').write_text(json.dumps({'passed':True,'scene_sha256':__import__('hashlib').sha256((OUT/'AzeraScene.dll').read_bytes()).hexdigest(),'helperPath':CE,'cases':ce_cases,'physicalHeadunitTested':False},indent=2)+'\n')
print('CE Desktop button cases passed:',len(ce_cases))
