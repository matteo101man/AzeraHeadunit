"""Run the shipped ARM PE in Unicorn with simulated CE/USB APIs. No device IO."""
from pathlib import Path
import sys,struct,json,zlib,hashlib
ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_PC,UC_ARM_REG_LR
REGS=[UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3]
PATH=ROOT/'phone-bridge/dist/AzeraBridge.dll'
def frame():
    b=b'AZ\x01\x03\x01\x00\x05\x03hello\0\0\0'
    return b+struct.pack('<I',zlib.crc32(b))
class VM:
    def __init__(self,mode='good'):
        self.mode=mode;self.tick=100;self.worker=0;self.notify=0;self.calls=[];self.aborted=False
        self.p=pefile.PE(str(PATH));self.u=Uc(UC_ARCH_ARM,UC_MODE_ARM)
        b=self.p.get_memory_mapped_image();self.u.mem_map(0x10000,(len(b)+4095)&~4095);self.u.mem_write(0x10000,b)
        self.u.mem_map(0x500000,0x10000);self.u.mem_map(0x700000,0x100000);self.shims={}
        for d in self.p.DIRECTORY_ENTRY_IMPORT:
            for imp in d.imports:
                a=0x500000+4*len(self.shims);self.shims[a]=imp.name.decode();self.put(imp.address,a)
        self.table=0x710000;self.settings=0x711000;self.accept=0x712000;self.info=0x713000;self.mail=0x720000
        self.put(self.table,172)
        for index,name in {3:'register',4:'unregister',13:'info',14:'vendor',32:'complete',33:'status',35:'abort',36:'close'}.items():
            a=0x501000+index*4;self.shims[a]=name;self.put(self.table+index*4,a)
        self.u.mem_write(self.settings,struct.pack('<10I',40,0xcafe,0x40a3,0x100,255,65,1,0xffffffff,0xffffffff,0xffffffff))
        self.u.mem_write(self.info,struct.pack('<I',32)+bytes.fromhex('12010002ff410140feca a340 0001 01020301'))
        self.u.hook_add(UC_HOOK_CODE,self.hook,begin=0x500000,end=0x50ffff)
        self.call(self.p.OPTIONAL_HEADER.AddressOfEntryPoint+0x10000,[0x10000,1,0])
    def put(self,a,n):self.u.mem_write(a,struct.pack('<I',n&0xffffffff))
    def get(self,a):return struct.unpack('<I',self.u.mem_read(a,4))[0]
    def call(self,address,args):
        sp=0x7ff000
        for i,r in enumerate(REGS):self.u.reg_write(r,args[i] if i<len(args) else 0)
        for i,v in enumerate(args[4:]):self.put(sp+i*4,v)
        self.u.reg_write(UC_ARM_REG_SP,sp);self.u.reg_write(UC_ARM_REG_LR,0x50fff0)
        self.u.emu_start(address,0,count=2000000)
        assert self.u.reg_read(UC_ARM_REG_PC)==0x50fff0,'execution limit'
        return self.u.reg_read(UC_ARM_REG_R0)
    def hook(self,u,a,size,ctx):
        if a==0x50fff0:u.emu_stop();return
        n=self.shims[a];v=[u.reg_read(r) for r in REGS]+list(struct.unpack('<4I',u.mem_read(u.reg_read(UC_ARM_REG_SP),16)));r=1
        if n=='GetTickCount':r=self.tick
        elif n=='Sleep':
            self.tick+=v[0]
            if self.tick>1800 and self.notify:
                # Set the driver stopping flag using the address recorded from atomic writes.
                self.put(self.stopaddr,1)
        elif n=='WaitForSingleObject':r=0
        elif n=='GetLastError':r=0
        elif n=='CreateMutexW':r=10
        elif n=='CreateFileMappingW':r=11 if v[4]==1372 else 13
        elif n=='MapViewOfFile':r=self.mail if v[0]==11 else 0x730000
        elif n=='GetModuleFileNameW':u.mem_write(v[1],'AzeraBridge.dll\0'.encode('utf-16le'));r=15
        elif n=='LoadLibraryW':r=0x10000
        elif n=='InterlockedCompareExchange':
            r=self.get(v[0]);
            if r==v[2]:self.put(v[0],v[1])
        elif n=='InterlockedExchange':
            r=self.get(v[0]);self.put(v[0],v[1])
            if v[1]==0 and not self.worker:self.stopaddr=v[0]
        elif n=='CreateThread':self.worker=v[2];r=0 if self.mode=='threadfail' else 12
        elif n=='register':self.notify=v[1]
        elif n=='unregister':self.calls.append('unregister')
        elif n=='info':r=self.info
        elif n=='vendor':
            req=struct.unpack('<BBHHH',u.mem_read(v[4],8));self.req=req;self.calls.append(req[1]);self.expected=req[4]
            if self.mode=='null':r=0
            else:
                if req[1]==0x40:
                    data=b'AZBR\x01\x14\x01\0'+struct.pack('<I',1)+b'\0'*4
                    # 2.0.14 firmware: byte 6 bit 1 = byte 7 counts frames waiting (1 on the first INFO only)
                    if self.mode=='counted':data=b'AZBR\x01\x14\x03'+bytes([1 if self.calls.count(0x40)==1 else 0])+struct.pack('<I',1)+b'\0'*4
                    if self.mode=='fingerprint':data=b'FAIL'+data[4:]
                    u.mem_write(v[5],data)
                elif req[1]==0x41:
                    u.mem_write(v[5],frame() if self.mode!='counted' or self.calls.count(0x41)==1 else b'\0'*20)
                    if self.mode=='good' and 0x43 not in self.calls:
                        # Application queues an outgoing frame after INFO established the epoch.
                        u.mem_write(self.mail+28,frame());self.put(self.mail+28+664,1)
                r=20
        elif n=='complete':r=int(self.mode not in ('timeout','stuck') or (self.aborted and self.mode=='timeout'))
        elif n=='abort':self.aborted=True;self.calls.append('abort')
        elif n=='close':self.calls.append('close')
        elif n=='status':self.put(v[1],self.expected-(1 if self.mode=='short' else 0));self.put(v[2],1 if self.mode=='usb_error' else 0)
        elif n not in ('ReleaseMutex','CloseHandle'):raise AssertionError(n)
        u.reg_write(UC_ARM_REG_R0,r);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
    def attach(self):
        address=next(e.address+0x10000 for e in self.p.DIRECTORY_ENTRY_EXPORT.symbols if e.name==b'USBDeviceAttach')
        return self.call(address,[99,self.table,0,0,self.accept,self.settings,0])
results=[]
for field,value in [('vid',0),('table',100),('unregister',0)]:
    v=VM();v.put(v.settings+4 if field=='vid' else v.table if field=='table' else v.table+16,value)
    assert v.attach()==0 and v.get(v.accept)==0;results.append('reject '+field)
for mode in ['good','counted','fingerprint','short','usb_error','null','timeout','stuck','threadfail']:
    v=VM(mode);r=v.attach()
    if mode=='threadfail':assert r==0 and 'unregister' in v.calls
    else:
        assert r==1 and v.get(v.accept)==1
        v.call(v.worker,[0])
        if mode=='counted':
            assert v.get(v.mail+28+672+664)==1 # the waiting frame arrived
            infos=[i for i,x in enumerate(v.calls) if x==0x40]
            assert len(infos)>=2,v.calls[:20]
            # once INFO reports nothing waiting, no AB_PEEK follows
            assert 0x41 not in v.calls[infos[1]:],v.calls[infos[1]:infos[1]+12]
        elif mode=='good':
            assert 0x42 in v.calls and 0x43 in v.calls and v.get(v.mail+28+664)==0
            assert v.get(v.mail+28+672+664)==1 # exactly one incoming frame despite retries
        # 2.0.8: one timed-out INFO is retried and the link recovers (car run: the first
        # request after attach failed); persistent failures still end in FAULT.
        elif mode=='timeout':assert v.get(v.mail+12)!=3 and v.calls[:3]==[0x40,'abort','close'] and v.calls.count(0x40)>=2,v.calls[:6]
        else:assert v.get(v.mail+12)==3
        if mode in ('timeout','stuck'):assert 'abort' in v.calls
        if mode=='stuck':assert 'close' not in v.calls and v.attach()==0
    results.append(mode)
report={'arm_binary_sha256':hashlib.sha256(PATH.read_bytes()).hexdigest(),'passed':results,'physical_hardware_tested':False}
(ROOT/'phone-bridge/dist/arm-test-results.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
