"""Execute the standalone ARM entry, message loop, UI callbacks and cleanup."""
from pathlib import Path
import sys,json,struct,hashlib
ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'desktop-emulator/source'))
from animated_runtime import AnimatedRuntime
from runtime import base
from unicorn.arm_const import *
from unicorn import UC_HOOK_MEM_READ,UC_HOOK_MEM_WRITE

class Native(AnimatedRuntime):
    def __init__(self,mode='normal',address=0x200000):
        self.mode=mode;self.quit=False;self.messages=[];self.samples=[];self.debug=[]
        self.objects={1:{'kind':'brush','color':'#fff'},2:{'kind':'pen','color':'#000','width':1},3:{'kind':'font','height':18,'weight':400,'face':'Tahoma'},4:{'kind':'bitmap','width':1,'height':1}}
        self.dcs={77:self.dc()};self.next_object=0x600000;self.timers={};self.frames=0;self.clock_ms=1000
        self.commands=[];self.api_total=0;self.pending_destroy=[];self.depth=0
        self.classes={};self.windows={};self.nextwin=1000;self.calls=[];self.painttexts={};self.activepaint=None
        base.Device.__init__(self,address,'normal',ROOT/'usb-sky-menu/AzeraSkyMenu-v10/AzeraSkyMenu.exe')
        self.mode=mode
        self.u.hook_add(UC_HOOK_MEM_READ|UC_HOOK_MEM_WRITE,self.aligned)
        self.files={};self.original={}
    def dispatch(self,hwnd,msg,wp,lp):
        callback=self.classes[self.windows[hwnd]['class']]
        for reg,value in zip((UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3),(hwnd,msg,wp,lp)):
            self.u.reg_write(reg,value)
        self.u.reg_write(UC_ARM_REG_PC,callback)
    def hook(self,u,addr,size,data):
        name=self.shims[addr];a=[u.reg_read(r) for r in (UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)];ret=1
        if name in ('waveOutGetNumDevs','waveInGetNumDevs'):ret=0
        elif name=='GetModuleHandleW':ret=1
        elif name=='GetModuleFileNameW':
            path=r'\DiskB\AzeraSkyMenu\AzeraSkyMenu.exe';self.outwide(a[1],path);ret=len(path)
        elif name=='OutputDebugStringW':self.debug.append(self.wide(a[0]))
        elif name=='GetMessageW':
            if self.quit:ret=0
            else:
                if not self.messages:
                    assert self.windows
                    h=next(iter(self.windows));self.messages=[(h,0xf,0,0)]
                    if self.mode!='timerfail':
                        for _ in range(100):self.messages.extend([(h,0x113,7,0),(h,0xf,0,0)])
                    for i in range(4):self.messages.extend([(h,0x202,0,116|((72+i*82)<<16)),(h,0xf,0,0)])
                    self.messages.append((h,0x202,0,700|(450<<16)))
                m=self.messages.pop(0)
                if m[1]==0x113:self.clock_ms+=40
                u.mem_write(a[0],struct.pack('<7I',*m,0,0,0))
        elif name=='DispatchMessageW':
            h,msg,wp,lp=self.words(a[0],4);self.dispatch(h,msg,wp,lp);return
        elif name=='TranslateMessage':pass
        elif name=='PostQuitMessage':self.quit=True
        elif name=='DestroyWindow':
            h=a[0];callback=self.classes[self.windows[h]['class']];self.windows.pop(h);self.painttexts.pop(h,None)
            for reg,value in zip((UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3),(h,2,0,0)):u.reg_write(reg,value)
            u.reg_write(UC_ARM_REG_PC,callback);return
        elif name=='ExitThread':self.exited=True;self.exitcode=a[0];u.emu_stop();return
        elif name=='RegisterClassW' and self.mode=='classfail':ret=0
        elif name=='CreateWindowExW' and self.mode=='windowfail':ret=0
        elif name=='SetTimer' and self.mode=='timerfail':ret=0
        else:
            super().hook(u,addr,size,data)
            if name=='CreateWindowExW':
                assert a[0]==8 and a[3]==0x90000000
                assert next(iter(self.windows.values()))['rect']==[0,0,800,480]
            if name=='EndPaint':self.samples.append(self.scene_snapshot())
            return
        u.reg_write(UC_ARM_REG_R0,ret);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
    def run(self):
        self.u.emu_start(self.entry,0,count=150000000)
        assert self.exited and not self.windows and not self.timers
        assert len(self.objects)==4 and not self.pending_destroy and not self.handles
        assert not self.files and not self.writes and not self.reads
        if self.mode in ('classfail','windowfail'):assert self.exitcode==1
        else:
            assert self.quit and self.exitcode==0 and len(self.samples)==(5 if self.mode=='timerfail' else 105)
            assert [s['selected'] for s in self.samples[-4:]]==list(range(4))
            assert all(not s['actionsEnabled'] for s in self.samples)
            if self.mode!='timerfail':
                assert self.samples[0]['commands']!=self.samples[8]['commands']
                assert any('paint complete' in s for s in self.debug)
            else:assert any('ERROR creating animation timer' in s for s in self.debug)
        return {'mode':self.mode,'base':hex(self.base),'passed':True,'paintedFrames':len(self.samples)}

if __name__=='__main__':
    cases=[Native().run(),Native(address=0x10000).run(),Native('classfail').run(),Native('windowfail').run(),Native('timerfail').run()]
    import pefile
    exports={row['name'] for row in json.loads((ROOT/'analysis/firmware/coredll-exports.json').read_text(encoding='utf-8'))}
    path=ROOT/'usb-sky-menu/AzeraSkyMenu-v10/AzeraSkyMenu.exe';pe=pefile.PE(str(path))
    imports={i.name.decode() for d in pe.DIRECTORY_ENTRY_IMPORT for i in d.imports}
    assert imports<=exports
    assert not imports & {'DeviceIoControl','RegSetValueExW','SetSystemPowerState'}
    pe.close()
    report={'method':'Actual standalone ARM CE EXE, native message loop and GDI API fixtures in Unicorn','physicalDeviceTested':False,'sha256':hashlib.sha256(path.read_bytes()).hexdigest(),'allImportsInOriginalFirmware':True,'cases':cases}
    (ROOT/'usb-sky-menu/v10-emulation-validation.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(report,indent=2))
