"""Execute reader ARM code against mocked disk/CE APIs; no hardware accesses."""
from pathlib import Path
import sys,struct,json,zlib,importlib.util
ROOT=Path(__file__).resolve().parents[2]
spec=importlib.util.spec_from_file_location('collector_test',ROOT/'usb-collector/source/validate.py');old=importlib.util.module_from_spec(spec);spec.loader.exec_module(old)
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC

class Reader(old.Device):
    def __init__(self,mode='normal',base=0x10000,exe=None):
        super().__init__(base,mode,exe or ROOT/'usb-firmware/AzeraFirmwareRead/AzeraFirmwareRead.exe')
        self.requirealignment=True
        self.files={'\\Windows\\moviDisk.dll':(ROOT/'Azera-platform-backup/Run00000001/Windows/moviDisk.dll').read_bytes()}
        if mode=='driverwrong':self.files['\\Windows\\moviDisk.dll']=b'wrong driver'
        self.original=dict(self.files);self.raw=[];self.chunks=[];self.maxsector=0
        self.shims[0x50f000]='GetDiskFreeSpaceExW';self.optional['GetDiskFreeSpaceExW']=0x50f000
        self.config=bytearray(512);struct.pack_into('<I',self.config,4,0x42434647 if mode!='markerwrong' else 0)
        struct.pack_into('<III',self.config,0x4c,0x80000000,0x400000,0x80001000)
        struct.pack_into('<I',self.config,0,(-sum(struct.unpack('<128I',self.config)))&0xffffffff)
        if mode=='checksumwrong':self.config[0]=1
    def data(self,sector,count):
        size=count*512;start=sector*512
        value=bytearray(bytes((start+i)%251 for i in range(251))*(size//251+1))[:size]
        configstart=0xbff*512
        if start<=configstart<start+size:value[configstart-start:configstart-start+512]=self.config
        return bytes(value)
    def hook(self,u,addr,size,data):
        name=self.shims[addr];a=[u.reg_read(r) for r in [UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3]];stack=u.reg_read(UC_ARM_REG_SP);ret=1
        if name=='GetModuleFileNameW':
            s=('\\DiskA' if self.mode=='wrongdrive' else '\\DiskB')+'\\AzeraFirmwareRead\\AzeraFirmwareRead.exe';self.outwide(a[1],s);ret=len(s)
        elif name=='FlushFileBuffers':
            assert self.handles[a[0]][0]=='write'
            if self.mode=='flushfail':self.error=112;ret=0
        elif name=='WriteFile' and self.mode=='reportfail':self.error=112;self.put(a[3],0);ret=0
        elif name=='CreateDirectoryW':
            path=self.wide(a[0]);assert path.startswith('\\DiskB\\Azera-firmware-backup')
            if path in self.dirs:self.error=183;ret=0
            else:self.dirs.add(path);self.writes.append(('mkdir',path))
        elif name=='GetDiskFreeSpaceExW':
            assert self.wide(a[0])=='\\DiskB'
            for p in a[1:]:u.mem_write(p,struct.pack('<Q',1 if self.mode=='lowspace' else 2**30))
        elif name=='CreateFileW':
            path=self.wide(a[0]);creation=self.words(stack,1)[0]
            if a[1]==0x80000000:
                assert creation==3 and path in ('\\Windows\\moviDisk.dll','DSK1:')
                self.reads.append(path)
                if path=='DSK1:':ret=self.handle(['disk',path,0])
                else:ret=self.handle(['read',path,0])
            else:
                assert a[1]==0x40000000 and creation==1 and path.startswith('\\DiskB\\Azera-firmware-backup\\Run')
                assert path not in self.files;self.files[path]=b'';self.writes.append(('create',path));ret=self.handle(['write',path,0])
        elif name=='DeviceIoControl':
            assert self.handles[a[0]][0]=='disk' and a[1]==2 and a[3]==28
            output,outsize,returned,overlapped=self.words(stack,4);assert output==outsize==overlapped==0
            start,count,sg,status,callback,ptr,n=self.words(a[2],7)
            assert start&0xf0000000==0xf0000000 and sg==1 and callback==0 and status==0xdeadbeef
            sector=start&0x0fffffff;assert 0<count<=128 and sector+count<=0x1fffe and n==count*512
            assert not self.requirealignment or ptr%32==0
            self.maxsector=max(self.maxsector,sector+count-1);self.raw.append((sector,count))
            payload=self.data(sector,count)
            if self.mode=='mismatch' and len(self.raw)==2:payload=bytes([payload[0]^1])+payload[1:]
            if self.mode=='readfail':self.put(a[2]+12,27);self.error=27;ret=0
            elif self.mode=='statusfail':self.put(a[2]+12,27)
            else:
                if self.mode=='shortread':payload=payload[:-32]
                if self.mode!='noopread':u.mem_write(ptr,payload)
                self.put(a[2]+12,0)
                if self.mode=='headerchange':self.put(a[2]+4,count+1)
            self.put(returned,0)
        elif name=='WriteFile' and self.handles[a[0]][1].endswith('firmware-prefix.bin'):
            if self.mode in ('diskfull','prefixfull'):self.error=112;self.put(a[3],0);ret=0
            else:self.chunks.append(bytes(u.mem_read(a[1],a[2])));self.put(a[3],a[2])
        else:return super().hook(u,addr,size,data)
        u.reg_write(UC_ARM_REG_R0,ret);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
    def run(self):
        self.u.emu_start(self.entry,0,count=3000000000)
        assert self.exited and not self.handles
        assert all(self.files[p]==v for p,v in self.original.items())
        if self.mode=='wrongdrive':assert not self.writes and not self.raw
        else:
            rawreport=next(v for p,v in self.files.items() if p.endswith('report.txt'))
            if self.mode=='reportfail':assert not self.raw and not self.chunks and self.exitcode==1;return dict(mode=self.mode,passed=True,raw_read_requests=0)
            report=rawreport.decode('utf-16')
            if self.mode=='normal':
                assert self.exitcode==0 and 'complete=0x00000001' in report
                assert self.maxsector==0x1fffd and sum(map(len,self.chunks))==0x3fffc00
                hostcrc=0
                for i,chunk in enumerate(self.chunks):assert chunk==self.data(i*128,len(chunk)//512);hostcrc=zlib.crc32(chunk,hostcrc)
                assert f'bytes_saved=0x03FFFC00 crc32=0x{hostcrc:08X}' in report
                assert len(self.raw)==2+2*len(self.chunks)
            else:
                assert self.exitcode==1 and 'complete=0x00000000' in report
                if self.mode in ('driverwrong','lowspace','flushfail'):assert not self.raw
                if self.mode in ('markerwrong','checksumwrong','mismatch','statusfail','readfail','shortread','noopread','headerchange'):assert not self.chunks and len(self.raw)<=2
        return dict(mode=self.mode,base=hex(self.base),passed=True,raw_read_requests=len(self.raw),bytes_saved=sum(map(len,self.chunks)),max_physical_sector=hex(self.maxsector))

if __name__=='__main__':
    results=[]
    for mode,base in [('normal',0x200000),('driverwrong',0x10000),('markerwrong',0x10000),('checksumwrong',0x10000),('mismatch',0x10000),('statusfail',0x10000),('readfail',0x10000),('shortread',0x10000),('noopread',0x10000),('headerchange',0x10000),('flushfail',0x10000),('reportfail',0x10000),('lowspace',0x10000),('diskfull',0x10000),('prefixfull',0x10000),('wrongdrive',0x10000),('cancel',0x10000)]:
        result=Reader(mode,base).run();results.append(result);print(json.dumps(result),flush=True)
    (ROOT/'usb-firmware/emulation-validation.json').write_text(json.dumps(dict(method='Actual ARM PE execution with mocked CE APIs',physical_device_tested=False,cases=results),indent=2)+'\n')
