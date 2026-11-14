"""Run the actual ARM executable against CE API fixtures, never the car."""
from pathlib import Path
import sys,struct,json,zlib,importlib.util,fnmatch
ROOT=Path(__file__).resolve().parents[2]
spec=importlib.util.spec_from_file_location('collector_test',ROOT/'usb-collector/source/validate.py')
old=importlib.util.module_from_spec(spec);spec.loader.exec_module(old)
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
SOURCE=r'\DiskA2\MAP\MAPDATA\NA_LE.haftlt'
OUT=r'\DiskB\Azera-navigation-map-backup'

class Reader(old.Device):
    def __init__(self,mode='normal',base=0x10000):
        super().__init__(base,mode,ROOT/'usb-navigation-map-collector/AzeraNavMapGrab/AzeraNavMapGrab.exe')
        self.dirs={r'\DiskB',r'\DiskA2',r'\DiskA2\MAP',r'\DiskA2\MAP\MAPDATA'}
        self.files={SOURCE:b'FORMAT_VERSION_02.02.00\0'+bytes(range(256))*600,
                    SOURCE+'01':b'numbered file: never copy',SOURCE+'02':b'never copy either',
                    SOURCE+'03':b'',r'\DiskA2\MAP\MAPDATA\NA_LE.hafr':b'other map: never open'}
        if mode=='missing':del self.files[SOURCE]
        if mode=='empty':self.files[SOURCE]=b''
        if mode=='existing':
            self.dirs.update({OUT,OUT+r'\Run00000001'})
            self.files[OUT+r'\Run00000001\NA_LE.haftlt']=b'previous backup'
        self.original=dict(self.files)
        self.shims[0x50f000]='GetDiskFreeSpaceExW';self.optional['GetDiskFreeSpaceExW']=0x50f000
        self.corrupted=False
    def hook(self,u,addr,size,data):
        name=self.shims[addr];a=[u.reg_read(r) for r in [UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3]];stack=u.reg_read(UC_ARM_REG_SP);ret=1
        if name=='GetModuleFileNameW':
            s=(r'\DiskA' if self.mode=='wrongdrive' else r'\DiskB')+r'\AzeraNavMapGrab\AzeraNavMapGrab.exe';self.outwide(a[1],s);ret=len(s)
        elif name=='SetLastError':self.error=a[0]
        elif name=='GetFileAttributesW':
            p=self.wide(a[0]);ret=16 if p in self.dirs else 0x80 if p in self.files else 0xffffffff
        elif name=='CreateDirectoryW':
            p=self.wide(a[0]);assert p==OUT or p.startswith(OUT+'\\Run')
            if p in self.dirs:self.error=183;ret=0
            else:self.dirs.add(p);self.writes.append(('mkdir',p))
        elif name=='CreateFileW':
            p=self.wide(a[0]);creation=self.words(stack,1)[0]
            if a[1]==0x80000000:
                assert creation==3 and (p==SOURCE or p.startswith(OUT+'\\Run') and p.endswith('.partial'))
                self.reads.append(p)
                if p not in self.files:self.error=2;ret=0xffffffff
                elif self.mode=='locked' and p==SOURCE:self.error=32;ret=0xffffffff
                else:ret=self.handle(['read',p,0])
            else:
                assert a[1]==0x40000000 and creation==1 and p.startswith(OUT+'\\Run')
                assert p not in self.files
                self.writes.append(('create',p));self.files[p]=b'';ret=self.handle(['write',p,0])
        elif name=='GetFileSize':
            kind,p,pos=self.handles[a[0]];assert kind=='read' and p==SOURCE
            n=len(self.files[p])
            if self.mode=='large':n=2**32+20
            if self.mode=='sizechanged' and pos:n+=1
            self.put(a[1],n>>32);ret=n&0xffffffff
        elif name=='GetDiskFreeSpaceExW':
            assert self.wide(a[0])==r'\DiskB'
            for p in a[1:]:u.mem_write(p,struct.pack('<Q',100 if self.mode=='lowspace' else 2**34))
        elif name=='FlushFileBuffers':
            kind,p,pos=self.handles[a[0]];assert kind=='write' and p.startswith(OUT+'\\Run')
            if self.mode=='flushfail' and p.endswith('.partial'):self.error=112;ret=0
        elif name=='ReadFile':
            kind,p,pos=self.handles[a[0]];assert kind=='read'
            if self.mode=='readfail' and p==SOURCE and pos:self.error=23;self.put(a[3],0);ret=0
            else:
                chunk=self.files[p][pos:pos+a[2]]
                if self.mode=='earlyeof' and p==SOURCE and pos:chunk=b''
                if self.mode=='corrupt' and p.endswith('.partial') and chunk and not self.corrupted:
                    chunk=bytes([chunk[0]^1])+chunk[1:];self.corrupted=True
                u.mem_write(a[1],chunk);self.put(a[3],len(chunk));self.handles[a[0]][2]+=len(chunk)
        elif name=='WriteFile':
            kind,p,pos=self.handles[a[0]];assert kind=='write' and p.startswith(OUT+'\\Run')
            if self.mode=='reportfail' and p.endswith('report.txt'):self.error=112;self.put(a[3],0);ret=0
            elif self.mode=='diskfull' and p.endswith('.partial'):self.error=112;self.put(a[3],0);ret=0
            else:
                n=a[2]-1 if self.mode=='shortwrite' and p.endswith('.partial') else a[2]
                self.files[p]+=bytes(u.mem_read(a[1],n));self.put(a[3],n)
        elif name=='MoveFileW':
            src,dst=self.wide(a[0]),self.wide(a[1]);assert src.startswith(OUT+'\\Run') and src.endswith('.partial') and dst==src[:-8]
            assert dst not in self.files
            if self.mode=='renamefail':self.error=5;ret=0
            else:self.files[dst]=self.files.pop(src);self.writes.append(('rename',dst))
        elif name=='FindFirstFileW':
            pattern=self.wide(a[0]);assert pattern==SOURCE+'*'
            items=sorted(p for p in self.files if fnmatch.fnmatchcase(p,pattern))
            if not items:self.error=2;ret=0xffffffff
            else:self.fillfind(a[1],items[0]);ret=self.handle(['find',items,1])
        elif name=='PeekMessageW':
            self.pumps+=1;ret=0
            if (self.mode=='cancel' and self.pumps==2) or (self.mode=='cancelverify' and self.pumps==5):
                self.put(a[0]+4,0x12);ret=1
        else:
            super().hook(u,addr,size,data);return
        u.reg_write(UC_ARM_REG_R0,ret&0xffffffff);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
    def run(self):
        self.u.emu_start(self.entry,0,count=40000000)
        assert self.exited,'instruction limit hit'
        assert all(self.files[p]==v for p,v in self.original.items()),'original changed'
        assert not self.handles,self.handles
        copied=[p for p in self.files if p.startswith(OUT+'\\Run') and p.endswith('NA_LE.haftlt') and p not in self.original]
        reports=[(p,v) for p,v in self.files.items() if p.startswith(OUT+'\\Run') and p.endswith('report.txt')]
        if self.mode=='wrongdrive':assert self.exitcode==1 and not self.writes
        else:
            assert len(reports)==1
            path,raw=reports[0]
            if self.mode=='reportfail':assert self.exitcode==1 and not copied
            else:
                report=raw.decode('utf-16')
                assert 'Numbered map chunks and all other files are excluded' in report
                if self.mode in ('normal','existing'):
                    assert self.exitcode==0 and len(copied)==1
                    assert self.files[copied[0]]==self.original[SOURCE]
                    assert f'{zlib.crc32(self.original[SOURCE]):08X}' in report
                    assert 'RESULT: SUCCESS' in report
                    assert not any(p.endswith('.partial') for p in self.files)
                    if self.mode=='existing':assert '\\Run00000002\\' in copied[0]
                else:assert self.exitcode==1 and not copied and 'RESULT: NOT COMPLETE' in report
                if self.mode=='missing':assert 'File not found' in report and 'NA_LE.haftlt01' in report
                if self.mode=='corrupt':assert 'COPY VERIFICATION FAILED' in report
                if self.mode=='lowspace':assert 'USB needs map size plus 1 MB free' in report
                if self.mode.startswith('cancel'):assert 'STOPPED' in report
        assert all(p==SOURCE or p.startswith(OUT+'\\Run') for p in self.reads)
        return {'mode':self.mode,'base':hex(self.base),'passed':True,'writes':len(self.writes),'reads':len(self.reads)}

if __name__=='__main__':
    modes=('normal','existing','missing','empty','locked','wrongdrive','lowspace','large','diskfull','shortwrite','readfail','earlyeof','sizechanged','flushfail','corrupt','renamefail','cancel','cancelverify','reportfail')
    cases=[Reader(mode).run() for mode in modes]+[Reader('normal',0x200000).run()]
    report={'method':'Actual ARM code in Unicorn with mocked CE APIs; not a physical headunit test','cases':cases}
    (ROOT/'usb-navigation-map-collector/emulation-validation.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(report,indent=2))
