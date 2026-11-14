"""Execute the actual ARM PE in Unicorn with simulated Windows CE APIs.
Tests behavior and write confinement; this is not a physical-device test.
"""
from pathlib import Path
import sys, struct, json
ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'analysis'/'collector-tools'))
import pefile
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_ARM, UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC

class Device:
    def __init__(self,base=0x10000,mode='normal',exe=None):
        self.mode=mode;self.error=0;self.handles={};self.next=100;self.dialogs=[];self.exited=False;self.writes=[];self.reads=[];self.pumps=0
        self.dirs={'\\DiskB','\\Windows','\\Windows\\drivers','\\Program Files','\\DiskA2','\\DiskA2\\maps'}
        if mode=='existing':self.dirs.update({'\\DiskB\\Azera-touch-results','\\DiskB\\Azera-touch-results\\Run00000001'})
        self.files={'\\Windows\\kernel.bin':bytes(range(256))*300,'\\Windows\\locked.dll':b'locked','\\Windows\\drivers\\driver.dll':b'driver fixture','\\Program Files\\tool.txt':b'program fixture'}
        self.files['\\DiskA2\\maps\\bulky-map.bin']=b'map fixture must never be opened or copied'
        self.files[r'\DiskA3\System\calib.cgf']=(ROOT/'My Device/DiskA3/System/calib.cgf').read_bytes()
        if mode=='large':self.files[r'\DiskA3\System\calib.cgf']=b'x'*5000
        self.original=dict(self.files)
        self.u=Uc(UC_ARCH_ARM,UC_MODE_ARM);self.base=base
        pe=pefile.PE(str(exe or ROOT/'usb-touch-diagnostics'/'AzeraTouchRead'/'AzeraTouchRead.exe'))
        image=bytearray(pe.get_memory_mapped_image());delta=base-pe.OPTIONAL_HEADER.ImageBase
        for block in pe.DIRECTORY_ENTRY_BASERELOC:
            for item in block.entries:
                if item.type==3:struct.pack_into('<I',image,item.rva,(struct.unpack_from('<I',image,item.rva)[0]+delta)&0xffffffff)
        self.u.mem_map(base,(len(image)+4095)&~4095);self.u.mem_write(base,bytes(image))
        self.shims={};addr=0x500000
        self.u.mem_map(addr,0x10000)
        for d in pe.DIRECTORY_ENTRY_IMPORT:
            for imp in d.imports:
                self.shims[addr]=imp.name.decode();self.u.mem_write(base+imp.address-pe.OPTIONAL_HEADER.ImageBase,struct.pack('<I',addr));addr+=4
        for name in ['GetVersionExW','RegOpenKeyExW','RegEnumValueW','RegEnumKeyExW','RegCloseKey']:
            self.shims[addr]=name;addr+=4
        self.optional={v:k for k,v in self.shims.items()}
        self.u.mem_map(0x700000,0x20000);self.u.reg_write(UC_ARM_REG_SP,0x71fff0)
        self.entry=base+pe.OPTIONAL_HEADER.AddressOfEntryPoint
        self.u.hook_add(UC_HOOK_CODE,self.hook,begin=0x500000,end=0x50ffff)
        pe.close() # The loaded image is copied; release Windows' file mapping.
    def words(self,p,n):return struct.unpack('<'+'I'*n,self.u.mem_read(p,4*n))
    def put(self,p,v):self.u.mem_write(p,struct.pack('<I',v&0xffffffff))
    def wide(self,p):
        if not p:return ''
        data=bytearray()
        for i in range(2048):
            c=bytes(self.u.mem_read(p+2*i,2))
            if c==b'\0\0':return data.decode('utf-16le')
            data+=c
        raise AssertionError('unterminated string')
    def outwide(self,p,s):self.u.mem_write(p,s.encode('utf-16le')+b'\0\0')
    def handle(self,obj):
        self.next+=1;self.handles[self.next]=obj;return self.next
    def fillfind(self,p,path):
        self.u.mem_write(p,b'\0'*560);self.put(p,16 if path in self.dirs else 0x80)
        self.put(p+32,len(self.files.get(path,b'')));self.outwide(p+40,path.rsplit('\\',1)[-1])
    def hook(self,u,addr,size,data):
        name=self.shims[addr];a=[u.reg_read(r) for r in [UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3]]
        stack=u.reg_read(UC_ARM_REG_SP);ret=1
        if name=='GetLastError':ret=self.error
        elif name=='GetModuleFileNameW':
            s=('\\DiskA' if self.mode=='wrongdrive' else '\\DiskB')+'\\AzeraCollector\\AzeraCollector.exe';self.outwide(a[1],s);ret=len(s)
        elif name=='GetFileAttributesW':ret=16 if self.wide(a[0]) in self.dirs else 0xffffffff
        elif name=='CreateDirectoryW':
            path=self.wide(a[0]);assert path.startswith('\\DiskB\\Azera-touch-results')
            if path in self.dirs:self.error=183;ret=0
            else:self.dirs.add(path);self.writes.append(('mkdir',path))
        elif name=='CreateFileW':
            path=self.wide(a[0]);creation=self.words(stack,1)[0]
            if a[1]==0x80000000:
                assert creation==3 and path in (r'\DiskA3\System\calib.cgf',r'\DiskA3\System\calib.bak')
                self.reads.append(path)
                if path.endswith('locked.dll'):self.error=5;ret=0xffffffff
                elif path not in self.files:self.error=2;ret=0xffffffff
                else:ret=self.handle(['read',path,0])
            else:
                assert a[1]==0x40000000 and creation==1
                assert path.startswith('\\DiskB\\Azera-touch-results\\Run')
                assert path not in self.files
                self.writes.append(('create',path));self.files[path]=b'';ret=self.handle(['write',path,0])
        elif name=='GetFileSize':ret=len(self.files[self.handles[a[0]][1]])
        elif name=='ReadFile':
            kind,path,pos=self.handles[a[0]];assert kind=='read'
            chunk=self.files[path][pos:pos+a[2]];u.mem_write(a[1],chunk);self.put(a[3],len(chunk));self.handles[a[0]][2]+=len(chunk)
        elif name=='WriteFile':
            kind,path,pos=self.handles[a[0]];assert kind=='write'
            if self.mode=='diskfull' and not path.endswith('report.txt'):self.error=112;self.put(a[3],0);ret=0
            else:self.files[path]+=bytes(u.mem_read(a[1],a[2]));self.put(a[3],a[2])
        elif name in ('CloseHandle','FindClose'):self.handles.pop(a[0])
        elif name=='FindFirstFileW':
            parent=self.wide(a[0])[:-2];items=sorted(p for p in self.dirs|self.files.keys() if p.rsplit('\\',1)[0]==parent)
            if not items:self.error=18;ret=0xffffffff
            else:self.fillfind(a[1],items[0]);ret=self.handle(['find',items,1])
        elif name=='FindNextFileW':
            kind,items,pos=self.handles[a[0]]
            if pos==len(items):self.error=18;ret=0
            else:self.fillfind(a[1],items[pos]);self.handles[a[0]][2]+=1
        elif name=='GetModuleHandleW':ret=1
        elif name=='GetProcAddressW':ret=self.optional.get(self.wide(a[1]),0)
        elif name=='GetVersionExW':
            assert self.words(a[0],1)[0]==276
            u.mem_write(a[0]+4,struct.pack('<III',6,0,1234))
        elif name=='RegOpenKeyExW':
            assert a[0]==0x80000002 and a[2]==0 and a[3]==0x20019
            path=self.wide(a[1])
            if path=='Init':ret=5
            else:self.put(self.words(stack,1)[0],self.handle(['reg',path,0]));ret=0
        elif name=='RegEnumValueW':
            if a[1]:ret=259
            else:
                reserved,typep,datap,bytesp=self.words(stack,4)
                self.outwide(a[2],'MaxCalError');self.put(a[3],11);self.put(typep,1)
                value='6\0'.encode('utf-16le');u.mem_write(datap,value);self.put(bytesp,len(value));ret=0
        elif name=='RegEnumKeyExW':ret=259
        elif name=='RegCloseKey':self.handles.pop(a[0]);ret=0
        elif name=='RegisterClassW':ret=0 # Headless simulated UI.
        elif name=='PeekMessageW':
            self.pumps+=1;ret=0
            if self.mode=='cancel' and self.pumps==5:self.put(a[0]+4,0x12);ret=1
        elif name=='MessageBoxW':self.dialogs.append(self.wide(a[1]))
        elif name=='ExitThread':self.exited=True;self.exitcode=a[0];u.emu_stop();return
        elif name not in ('TranslateMessage','DispatchMessageW'):raise AssertionError(name)
        u.reg_write(UC_ARM_REG_R0,ret&0xffffffff);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
    def run(self):
        self.u.emu_start(self.entry,0,count=30000000)
        assert self.exited
        assert all(self.files[p]==v for p,v in self.original.items())
        assert all(p in (r'\DiskA3\System\calib.cgf',r'\DiskA3\System\calib.bak') for p in self.reads)
        assert all(p.startswith(r'\DiskB\Azera-touch-results') for kind,p in self.writes)
        if self.mode=='wrongdrive':assert not self.writes and self.exitcode==1
        else:
            reports=[(p,v) for p,v in self.files.items() if p.endswith('report.txt')]
            assert len(reports)==1
            path,raw=reports[0];report=raw.decode('utf-16')
            assert 'MaxCalError type=0x00000001 data=36000000' in report
            assert '[HKLM\\HARDWARE\\DEVICEMAP\\TOUCH]' in report
            assert 'No COM8 access' in report
            assert not self.handles
            if self.mode in ('normal','existing'):
                assert 'SUMMARY copied=0x00000001 failed=0x00000001 stopped=0x00000000' in report
                assert self.files[path.rsplit('\\',1)[0]+r'\calib.cgf']==self.original[r'\DiskA3\System\calib.cgf']
            if self.mode=='existing':assert '\\Run00000002\\' in path
            if self.mode=='large':assert 'exceeds 4096' in report and path.rsplit('\\',1)[0]+r'\calib.cgf' not in self.files
            if self.mode=='diskfull':assert 'stopped=0x00000001' in report
        return dict(mode=self.mode,base=hex(self.base),passed=True,writeConfinedToUSB=True,sourceUnchanged=True)

if __name__=='__main__':
    cases=[Device(base,mode).run() for base,mode in [(0x10000,'normal'),(0x200000,'normal'),(0x10000,'existing'),(0x10000,'wrongdrive'),(0x10000,'large'),(0x10000,'diskfull')]]
    report=dict(method='Actual ARM CE executable in Unicorn, typed registry/error/filesystem fixtures',physicalHeadunitTested=False,cases=cases)
    (ROOT/'usb-touch-diagnostics/emulation-validation.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))
