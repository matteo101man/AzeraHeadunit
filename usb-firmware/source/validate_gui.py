"""Exercise actual UI creation and Stop callback with mocked CE window APIs."""
from pathlib import Path
import importlib.util,struct,json
ROOT=Path(__file__).resolve().parents[2]
spec=importlib.util.spec_from_file_location('firmware_tests',Path(__file__).with_name('validate.py'));tests=importlib.util.module_from_spec(spec);spec.loader.exec_module(tests)
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_PC,UC_ARM_REG_LR
class GUI(tests.Reader):
    def __init__(self):super().__init__('gui_stop');self.windows=[];self.callback=None;self.sent=False
    def hook(self,u,addr,size,data):
        name=self.shims[addr];a=[u.reg_read(r) for r in [UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3]];stack=u.reg_read(UC_ARM_REG_SP);ret=1
        if name=='RegisterClassW':
            wc=self.words(a[0],10);self.callback=wc[1];assert wc[2]==wc[3]==0 and self.wide(wc[9])=='AzeraReadOnlyCollector'
        elif name=='CreateWindowExW':
            extra=self.words(stack,8);assert extra[2]>0 and extra[3]>0
            self.windows.append(dict(classname=self.wide(a[1]),text=self.wide(a[2]),parent=extra[4],id=extra[5]));ret=200+len(self.windows)
        elif name=='ShowWindow':assert a[0]==201 and a[1]==5
        elif name=='SetWindowTextW':assert a[0]==202 and self.wide(a[1])
        elif name=='PeekMessageW':
            self.pumps+=1;ret=0
            if self.pumps>=2 and not self.sent:
                u.mem_write(a[0],struct.pack('<7I',201,0x111,1,0,0,0,0));self.sent=True;ret=1
        elif name=='DispatchMessageW':
            hwnd,msg,wp,lp=self.words(a[0],4)
            for r,v in zip([UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3],[hwnd,msg,wp,lp]):u.reg_write(r,v)
            u.reg_write(UC_ARM_REG_PC,self.callback);return
        elif name=='TranslateMessage':pass
        elif name=='DestroyWindow':assert a[0]==201
        else:return super().hook(u,addr,size,data)
        u.reg_write(UC_ARM_REG_R0,ret);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
device=GUI();device.run();assert device.sent and device.exitcode==1 and not device.raw and len(device.windows)==3
assert device.windows[2]['classname']=='BUTTON' and device.windows[2]['id']==1
report=dict(method='Actual ARM UI creation, WNDCLASS/WndProc and WM_COMMAND Stop callback; mocked CE window services',passed=True,raw_reads_after_stop=0,windows=device.windows)
(ROOT/'usb-firmware/gui-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
