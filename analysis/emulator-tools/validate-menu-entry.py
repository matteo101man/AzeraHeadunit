from pathlib import Path
import sys,json,struct,hashlib
sys.path.insert(0,str(Path('desktop-emulator/source').resolve()))
from animated_runtime import AnimatedRuntime
r=AnimatedRuntime();r.touch(700,450)
for handle,title in [(50,'IDC_SHOT_HMIRADIO'),(51,'IDC_SHOT_HMISOUND'),(52,'IDC_SHOT_CHMICLOCKSETUP')]:
    r.windows[handle]={'hwnd':handle,'class':'OEM_SHOT','title':title,'style':0x94000000,'rect':[0,0,800,480],'parent':42,'pid':111,'visible':True}
def callback(message_hwnd,foreground):
    r.foreground=foreground;msg=struct.pack('<7I',message_hwnd,0x113,77,0,123,10,20);r.u.mem_write(0x71e000,msg);r.call(r.callback,0x71e000);assert bytes(r.u.mem_read(0x71e000,28))==msg
    buttons=[w for w in r.windows.values() if w['class']=='AzeraMenuAppButton'];assert len(buttons)==1;return buttons[0]
b=callback(50,50);assert b['parent']==50 and b['rect']==[552,12,148,48];old=b['hwnd']
r.windows[50]['visible']=False;b=callback(42,51);assert b['parent']==51 and old not in r.windows;old=b['hwnd']
b=callback(52,52);assert b['parent']==52 and old not in r.windows
r.click(b['hwnd']);assert r.window()['parent']==52
assert not r.windows[b['hwnd']]['visible']
same_button=b['hwnd'];callback(50,51);assert r.window()['parent']==52 and same_button in r.windows
r.touch(700,450);assert r.windows[same_button]['visible'];b=callback(51,51);assert b['parent']==51
r.windows[52]['pid']=222;b=callback(42,52);assert b['parent']!=52
report={'passed':True,'method':'Actual ARM MatMessage hook callbacks; simulated same-process OEM shot windows','cases':['Radio native header entry at552,12 size148x48','hidden Radio retargets visible Sound and destroys old entry','Clock Setup accepts same native entry','open homebrew retains original parent during OEM callback','foreign-process window never selected','input MSG bytes unchanged for every native callback'],'dllSha256':hashlib.sha256(Path('desktop-emulator/native/animated/MatMessage.dll').read_bytes()).hexdigest(),'physicalDeviceTested':False}
Path('usb-sky-menu/menu-entry-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
