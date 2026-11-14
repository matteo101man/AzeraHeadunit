"""Execute the lazy loader's ARM instructions with fault-injected CE APIs."""
from pathlib import Path
import sys, struct, json
ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'desktop-emulator/source'))
from runtime import Runtime, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3, UC_ARM_REG_SP, UC_ARM_REG_PC, UC_ARM_REG_LR
DLL=ROOT/'usb-sky-menu/AzeraSafeMenu-v1/MatMessage.dll'
SCENE=(DLL.parent/'AzeraScene.dll').read_bytes()
class Device(Runtime):
    def __init__(self, data, fault=''):
        self.data=data; self.fault=fault; self.loads=0; self.posts=[]; self.messages=[]; self.forwarded=0
        super().__init__(DLL)
        self.shims[0x50ffd0]='scene'
    def hook(self,u,addr,size,ctx):
        name=self.shims[addr]
        a=[u.reg_read(r) for r in (UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)]
        sp=u.reg_read(UC_ARM_REG_SP); ret=1
        if name=='GetWindowTextW':
            text='IDC_SHOT_HMIRADIO' if a[0]==42 else 'Homebrew'
            u.mem_write(a[1],(text+'\0').encode('utf-16le'));ret=len(text)
        elif name=='GetForegroundWindow':ret=42
        elif name=='CreateFileW':
            assert self.wide(a[0])=='\\DiskB\\AzeraSafeMenu-v1\\AzeraScene.dll'
            assert a[1]==0x80000000 and self.words(sp,1)[0]==3
            ret=0xffffffff if self.data is None else self.handle(['read',0])
        elif name=='ReadFile':
            if self.fault=='read':ret=0
            else:
                h=self.handles[a[0]];chunk=self.data[h[1]:h[1]+a[2]];h[1]+=len(chunk)
                if chunk:u.mem_write(a[1],chunk)
                self.put(a[3],len(chunk))
        elif name=='CloseHandle':self.handles.pop(a[0]);ret=int(self.fault!='close')
        elif name=='LoadLibraryW':
            assert self.wide(a[0])=='\\DiskB\\AzeraSafeMenu-v1\\AzeraScene.dll'
            self.loads+=1;ret=0 if self.fault=='load' else 99
        elif name=='GetProcAddressW' and a[0]==99:
            assert self.wide(a[1])=='MatM_WndProc';ret=0 if self.fault=='symbol' else 0x50ffd0
        elif name=='FreeLibrary':assert a[0]==99
        elif name=='scene':
            self.forwarded+=1
            if 2000 not in self.windows:self.windows[2000]={'hwnd':2000,'class':'AzeraMenuAppButton','parent':42,'rect':[0,0,100,40]}
        elif name=='GetWindow':ret=2000 if a[0]==42 and a[1]==5 and 2000 in self.windows else 0
        elif name=='GetClassNameW':u.mem_write(a[1],(self.windows[a[0]]['class']+'\0').encode('utf-16le'))
        elif name=='ShowWindow':assert a[1]==0
        elif name=='PostMessageW':self.posts.append(a)
        elif name=='MessageBoxW':self.messages.append(self.wide(a[1]))
        else:return super().hook(u,addr,size,ctx)
        self.calls.append(name);u.reg_write(UC_ARM_REG_R0,ret & 0xffffffff);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
    def call(self,address,*args):
        # Streamed CRC over the complete scene requires more than UI's instruction budget.
        self.u.reg_write(UC_ARM_REG_SP,0x71f000);self.u.reg_write(UC_ARM_REG_LR,0x50fff0)
        for register,value in zip((UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3),args):self.u.reg_write(register,value)
        self.u.emu_start(address,0,count=60000000)
        assert self.u.reg_read(UC_ARM_REG_PC)==0x50fff0,'ARM instruction deadline'
        return self.u.reg_read(UC_ARM_REG_R0)
cases=[]
for label,data,fault in [('valid',SCENE,''),('missing',None,''),('truncated',SCENE[:32768],''),('changed',SCENE[:-1]+bytes([SCENE[-1]^1]),''),('oversize',SCENE+b'x',''),('read-error',SCENE,'read'),('close-error',SCENE,'close'),('load-error',SCENE,'load'),('symbol-error',SCENE,'symbol')]:
    d=Device(data,fault)
    for _ in range(25):d.call(d.callback,0x71e000)
    assert not any(n in d.calls for n in ('CreateFileW','ReadFile','LoadLibraryW','WriteFile','FlushFileBuffers')),'Startup performed file/audio work'
    assert len(d.windows)==1
    h=next(iter(d.windows));d.call(d.classes['AzeraSafeMenuLauncher'],h,0x202,0,0)
    if label=='valid':
        assert d.loads==1 and len(d.posts)==1 and d.posts[0][:2]==[2000,0x202]
        d.call(d.callback,0x71e000);assert d.forwarded==2 and d.loads==1
    elif label in ('load-error','symbol-error'):assert d.loads==1 and not d.posts
    else:assert d.loads==0 and d.messages and not d.posts
    assert not any(n in d.calls for n in ('WriteFile','DeleteFileW','MoveFileW'))
    assert not d.handles
    cases.append({'case':label,'passed':True,'sceneLoads':d.loads})
report={'method':'Actual ARM machine code with simulated CE APIs; no installation', 'cases':cases}
(DLL.parent.parent/'safe-loader-arm-validation.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
print(json.dumps(report,indent=2))
