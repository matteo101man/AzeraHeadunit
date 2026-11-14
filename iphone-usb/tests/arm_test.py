"""Execute actual ARM PE with simulated USB/CE; never accesses USB hardware."""
from pathlib import Path
import sys,struct,json,hashlib
ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
REGS=[UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3]
PATH=ROOT/'iphone-usb/dist/AzeraIPhone.dll'
DEVICE=bytes.fromhex('1201000200000040ac05a812000101020301')
CONFIG=bytes.fromhex('0902200001010080320904000002fffe02000705020200020007058102000200')
def mux_packet(version,protocol,payload,seq):
    h=struct.pack('>II',protocol,(16 if version==2 else 8)+len(payload))
    if version==2:h+=struct.pack('>IHH',0xfeedface,seq,0)
    return h+payload
def tcp(version,seq,ack,flags,data,muxseq):
    return mux_packet(version,6,struct.pack('>HHIIBBHHH',32413,1,seq,ack,80,flags,256,0,0)+data,muxseq)
class VM:
    def __init__(self,mode='good',version=2,command=2):
        self.mode=mode;self.version=version;self.command=command;self.tick=100;self.worker=0;self.shims={};self.calls=[]
        self.files={};self.write_path='';self.aborted=False;self.rxqueue=[];self.tx=[];self.launched=False;self.captured=None;self.last_request='';self.result_count=0
        self.p=pefile.PE(str(PATH));self.u=Uc(UC_ARCH_ARM,UC_MODE_ARM);data=self.p.get_memory_mapped_image()
        self.u.mem_map(0x10000,(len(data)+4095)&~4095);self.u.mem_write(0x10000,data)
        self.u.mem_map(0x500000,0x10000);self.u.mem_map(0x700000,0x200000)
        for d in self.p.DIRECTORY_ENTRY_IMPORT:
            for i in d.imports:
                a=0x500000+4*len(self.shims);self.shims[a]=i.name.decode();self.put(i.address,a)
        self.table=0x710000;self.settings=0x711000;self.accept=0x712000;self.info=0x713000;self.native=0x715000;self.mail=0x730000
        self.put(self.table,172)
        for index,name in {3:'register',4:'unregister',7:'find',13:'info',14:'vendor',17:'descriptor',23:'openpipe',26:'closepipe',29:'bulk',32:'complete',33:'status',35:'abort',36:'close'}.items():
            a=0x501000+index*4;self.shims[a]=name;self.put(self.table+index*4,a)
        self.u.mem_write(self.settings,struct.pack('<10I',40,0x05ac,0x12a8,*([0xffffffff]*7)))
        self.u.mem_write(self.info,struct.pack('<I',32)+DEVICE+b'\0\0'+struct.pack('<II',0,0x714000))
        self.u.mem_write(self.native,struct.pack('<I',28)+CONFIG[9:18]+b'\0'*15)
        self.u.mem_write(0x714000,struct.pack('<I',28)+CONFIG[:9]+b'\0'*15)
        self.u.hook_add(UC_HOOK_CODE,self.hook,begin=0x500000,end=0x50ffff)
        self.call(0x10000+self.p.OPTIONAL_HEADER.AddressOfEntryPoint,[0x10000,1,0])
    def put(self,a,v):self.u.mem_write(a,struct.pack('<I',v&0xffffffff))
    def get(self,a):return struct.unpack('<I',self.u.mem_read(a,4))[0]
    def call(self,address,args):
        sp=0x8ff000
        for i,r in enumerate(REGS):self.u.reg_write(r,args[i] if i<len(args) else 0)
        for i,v in enumerate(args[4:]):self.put(sp+i*4,v)
        self.u.reg_write(UC_ARM_REG_SP,sp);self.u.reg_write(UC_ARM_REG_LR,0x50fff0)
        self.u.emu_start(address,0,count=4000000)
        assert self.u.reg_read(UC_ARM_REG_PC)==0x50fff0,'instruction limit'
        return self.u.reg_read(UC_ARM_REG_R0)
    def hook(self,u,a,size,ctx):
        if a==0x50fff0:u.emu_stop();return
        name=self.shims[a];v=[u.reg_read(r) for r in REGS]+list(struct.unpack('<6I',u.mem_read(u.reg_read(UC_ARM_REG_SP),24)));ret=1
        self.calls.append(name)
        if name=='GetTickCount':ret=self.tick
        elif name=='CryptAcquireContextW':self.put(v[0],55);ret=1
        elif name=='CryptGenRandom':u.mem_write(v[2],bytes((i%255+1 for i in range(v[1]))));ret=1
        elif name=='CryptReleaseContext':ret=1
        elif name=='SetLastError':ret=0
        elif name=='GetLastError':ret=123
        elif name=='CreateFileW':
            raw=bytearray();ptr=v[0]
            while bytes(u.mem_read(ptr,2))!=b'\0\0':raw.extend(u.mem_read(ptr,2));ptr+=2
            self.write_path=raw.decode('utf-16le');ret=42 if v[1]==0x40000000 else 0xffffffff
        elif name=='WriteFile':self.files[self.write_path]=bytes(u.mem_read(v[1],v[2]));self.put(v[3],v[2])
        elif name=='FlushFileBuffers':ret=1
        elif name=='Sleep':
            self.tick+=v[0];stage=self.get(self.mail+12)
            if stage==2 and not self.launched:
                self.launched=True
                if self.mode=='collectonly':self.captured=self.summary();self.put(self.stopaddr,1)
                else:self.put(self.mail+24,self.command)
            if stage in (6,7,8,9) and v[0]==50:
                self.captured=self.summary();self.put(self.stopaddr,1)
            if self.tick>40000:self.put(self.stopaddr,1)
        elif name=='WaitForSingleObject':ret=0
        elif name=='CreateMutexW':ret=10
        elif name=='CreateFileMappingW':ret=14 if v[4]==40 else 15 if v[4]==6160 else 11
        elif name=='MapViewOfFile':ret=0x740000 if v[0]==14 else 0x750000 if v[0]==15 else self.mail
        elif name=='GetModuleFileNameW':u.mem_write(v[1],'AzeraIPhone.dll\0'.encode('utf-16le'));ret=15
        elif name=='LoadLibraryW':ret=0x10000
        elif name=='InterlockedCompareExchange':
            ret=self.get(v[0]);
            if ret==v[2]:self.put(v[0],v[1])
        elif name=='InterlockedExchange':
            ret=self.get(v[0]);self.put(v[0],v[1])
            if v[1]==0 and not self.worker:self.stopaddr=v[0]
        elif name=='CreateThread':self.worker=v[2];ret=0 if self.mode=='threadfail' else 12
        elif name=='register':self.notify=v[1]
        elif name=='info':ret=self.info
        elif name=='find':ret=0 if self.mode=='cache_mismatch' else self.native
        elif name=='descriptor':
            self.last_request='descriptor';self.aborted=False
            d=DEVICE if v[4]==1 else CONFIG
            if self.mode=='measured_config3':
                raw=(ROOT/'iphone-usb/evidence/car-after-setup-fix/AzeraIPhone-report.bin').read_bytes()
                d=raw[88:106] if v[4]==1 else raw[336+v[5]*4096:336+v[5]*4096+struct.unpack_from('<I',raw,304+v[5]*4)[0]]
            if self.mode=='malformed_config' and v[4]==2:d=d[:18]+b'\0'+d[19:]
            if self.mode=='inactive_mux' and v[4]==2:d=d[:5]+b'\x02'+d[6:]
            d=d[:v[7]];u.mem_write(v[8],d);self.transferred=len(d);ret=20
        elif name=='vendor':
            self.last_request='vendor';self.aborted=False
            req=bytes(u.mem_read(v[4],8));assert req[:2]==b'\x80\x08','only GET_CONFIGURATION'
            u.mem_write(v[5],b'\x03' if self.mode=='measured_config3' else b'\x01');self.transferred=1;ret=20
        elif name=='openpipe':
            desc=bytes(u.mem_read(v[1],7));assert desc[1]==5 and desc[3]==2
            if self.mode=='measured_config3':assert desc[2] in (4,0x85)
            ret=0 if self.mode=='pipefail' else 31 if desc[2]&128 else 30
        elif name=='bulk':
            self.last_request='bulk';self.aborted=False
            if v[0]==30:
                b=bytes(u.mem_read(v[5],v[4]));self.tx.append(b);self.transferred=len(b)
                if not b:ret=20
                elif b==struct.pack('>IIIII',0,20,2,0,0):
                    response=struct.pack('>IIIII',0,20,self.version,0,0)
                    if self.mode=='bad_version':response=struct.pack('>IIIII',0,20,3,0,0)
                    self.rxqueue.append(response)
                elif struct.unpack_from('>I',b)[0]==6:
                    h=16 if self.version==2 else 8;flags=b[h+13];payload=b[h+20:]
                    if flags==2:self.rxqueue.append(tcp(self.version,100,1,4 if self.mode=='refused' else 18,b'',17))
                    elif payload:
                        nonce=payload[8:12];app=b'AZP1\x02\0\0\x05'+nonce+b'hello'
                        if self.mode=='wrong_nonce':app=app[:8]+b'\0'*4+app[12:]
                        response=tcp(self.version,101,13,16,app,18)
                        if self.mode=='coalesced':response=tcp(self.version,101,13,16,b'',18)+tcp(self.version,101,13,16,app,19)
                        if self.mode=='app_fragment':
                            self.rxqueue.append(tcp(self.version,101,13,16,app[:8],18));response=tcp(self.version,109,13,16,app[8:],19)
                        self.rxqueue.append(response)
            else:
                assert v[3]&0x200,'short input flag missing'
                if self.rxqueue:
                    response=self.rxqueue.pop(0)
                    if self.mode=='usb_fragment' and len(response)>5:
                        self.rxqueue.insert(0,response[5:]);response=response[:5]
                    u.mem_write(v[5],response);self.transferred=len(response)
                else:self.transferred=0
            ret=20
        elif name=='complete':ret=int(self.mode not in ('timeout','stuck') or self.last_request!='bulk' or (self.aborted and self.mode=='timeout'))
        elif name=='abort':self.aborted=True
        elif name=='status':
            self.put(v[1],self.transferred-(1 if self.mode=='short_descriptor' and self.last_request=='descriptor' else 0))
            self.put(v[2],1 if self.mode=='usb_error' else 0)
        elif name=='close':ret=0 if self.mode=='closefail' else 1
        elif name not in ('ReleaseMutex','CloseHandle','closepipe','unregister'):raise AssertionError(name)
        u.reg_write(UC_ARM_REG_R0,ret);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
    def attach(self,iface=0):
        a=next(x.address+0x10000 for x in self.p.DIRECTORY_ENTRY_EXPORT.symbols if x.name==b'USBDeviceAttach')
        return self.call(a,[99,self.table,iface,0,self.accept,self.settings,0])
    def summary(self):
        return {'state':self.get(self.mail+12),'error':hex(self.get(self.mail+16)),
                'version':self.get(self.mail+60),'text':bytes(self.u.mem_read(self.mail+108,self.get(self.mail+84))).decode()}
results=[]
class ReceiveProfiles(VM):
    def __init__(self,success_at):self.success_at=success_at;self.read_sizes=[];self.pending=False;super().__init__('profiles',command=1)
    def hook(self,u,a,size,ctx):
        name=self.shims.get(a);v=[u.reg_read(r) for r in REGS]+list(struct.unpack('<6I',u.mem_read(u.reg_read(UC_ARM_REG_SP),24)))
        intercepted=False;ret=1
        if name=='bulk' and v[0]==31:
            self.read_sizes.append(v[4]);self.pending=len(self.read_sizes)!=self.success_at
            if self.pending:self.aborted=False;self.last_request='bulk';self.transferred=0;ret=20;intercepted=True
        elif name=='complete' and self.pending:ret=int(self.aborted);intercepted=True
        elif name=='status' and self.pending:self.put(v[1],0);self.put(v[2],0);intercepted=True
        if intercepted:u.reg_write(UC_ARM_REG_R0,ret);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR));return
        super().hook(u,a,size,ctx)
sys.path.insert(0,str(ROOT/'iphone-usb/tools'))
from read_transfers import decode as decode_transfers
for success_at in [2,3,99]:
    v=ReceiveProfiles(success_at);assert v.attach()==1;v.call(v.worker,[0])
    assert v.read_sizes==([20,512] if success_at==2 else [20,512,16384])
    assert sum(b==struct.pack('>IIIII',0,20,2,0,0) for b in v.tx)==1
    assert v.captured['state']==(7 if success_at==99 else 8)
    trace=decode_transfers(bytes(v.u.mem_read(0x750000,6160)));reads=[x for x in trace['entries'] if x['kind']=='bulk_in']
    assert [x['requested'] for x in reads]==v.read_sizes
    assert all(x['elapsed_ms']>=8000 and x['returned']==0 for x in reads[:min(success_at-1,3)])
    results.append({'case':'single hello, receive profile '+str(success_at),'passed':True,'read_sizes':v.read_sizes})
v=VM('measured_config3',command=1)
raw=(ROOT/'iphone-usb/evidence/car-after-setup-fix/AzeraIPhone-report.bin').read_bytes()
v.u.mem_write(v.info+4,raw[88:106]);config3=raw[336+2*4096:336+2*4096+62]
v.u.mem_write(0x714004,config3[:9]);v.u.mem_write(v.native+4,config3[39:48])
assert v.attach()==1;v.call(v.worker,[0]);assert v.captured['state']==8 and v.get(v.mail+44)==3 and v.get(v.mail+48)==1 and v.get(v.mail+52)==0x85 and v.get(v.mail+56)==4
results.append({'case':'measured four-config phone descriptors, config3 cache, and version test','passed':True,'result':v.captured})
v=VM();assert v.attach()==1 and v.attach()==0
assert v.call(v.notify,[0,999,0,0,0,0])==0
assert v.call(v.notify,[0,1,0,0,0,0])==1
v.call(v.worker,[0]);assert v.get(v.mail+12)==0 and 'descriptor' not in v.calls
assert v.attach()==1 and v.get(v.mail+8)==2
v.call(v.worker,[0]);assert v.captured['state']==6
results.append({'case':'actual detach callback, live attach rejected, and reconnect','passed':True})
for rejection in ['vendor','pid','table','function','interface']:
    v=VM()
    if rejection=='vendor':v.put(v.settings+4,0)
    if rejection=='pid':v.put(v.settings+8,0)
    if rejection=='table':v.put(v.table,100)
    if rejection=='function':v.put(v.table+116,0)
    assert v.attach(v.native if rejection=='interface' else 0)==0 and not v.get(v.accept)
    assert v.get(0x740000)==0x32504941 and v.get(0x740008)==1
    assert v.get(0x74000c)=={'vendor':1,'pid':1,'table':2,'function':4,'interface':3}[rejection]
    results.append({'case':'reject '+rejection,'passed':True})
for mode in ['good','usb_fragment','app_fragment','coalesced','collectonly','inactive_mux','cache_mismatch','malformed_config','short_descriptor','usb_error','bad_version','pipefail','refused','wrong_nonce','timeout','stuck','closefail','threadfail','versiononly','v1']:
    v=VM(mode,1 if mode=='v1' else 2,1 if mode=='versiononly' else 2);r=v.attach()
    if mode=='threadfail':assert r==0 and 'unregister' in v.calls;summary={'attach_rejected':True}
    else:
        assert r==1;v.call(v.worker,[0]);summary=v.captured or v.summary()
        if mode in ('good','usb_fragment','app_fragment','coalesced','v1'):assert summary['state']==6 and summary['text']=='hello',summary
        elif mode=='versiononly':assert summary['state']==8 and summary['version']==2 and not any(b and b[:4]==b'\0\0\0\x06' for b in v.tx),summary
        elif mode=='collectonly':assert summary['state']==2 and not v.tx,summary
        else:assert summary['state']==7,summary
        if mode in ('stuck','closefail'):assert v.attach()==0
        if mode=='stuck':assert 'abort' in v.calls and 'closepipe' not in v.calls
    results.append({'case':mode,'passed':True,'result':summary})
class ServiceVM(VM):
    def __init__(self,case):self.service_case=case;super().__init__('service',command=3)
    def hook(self,u,a,size,ctx):
        name=self.shims.get(a);v=[u.reg_read(r) for r in REGS]+list(struct.unpack('<6I',u.mem_read(u.reg_read(UC_ARM_REG_SP),24)))
        if name=='bulk' and v[0]==30:
            b=bytes(u.mem_read(v[5],v[4]));h=16
            if b and struct.unpack_from('>I',b)[0]==6:
                assert struct.unpack_from('>H',b,h+2)[0]==62078
                self.tx.append(b);self.last_request='bulk';self.aborted=False;self.transferred=len(b)
                flags=b[h+13];payload=b[h+20:]
                def reply(seq,ack,flags,data,muxseq):
                    p=bytearray(tcp(2,seq,ack,flags,data,muxseq));struct.pack_into('>H',p,16,62078);return bytes(p)
                if flags==2:self.rxqueue.append(reply(100,1,4 if self.service_case=='refused' else 18,b'',17))
                elif payload:
                    assert struct.unpack_from('>I',payload)[0]==len(payload)-4
                    assert b'<string>QueryType</string>' in payload
                    xml=b'<?xml version="1.0"?><plist version="1.0"><dict><key>Request</key><string>QueryType</string><key>Type</key><string>com.apple.mobile.lockdown</string></dict></plist>'
                    if self.service_case=='bad_type':xml=xml.replace(b'com.apple.mobile.lockdown',b'other')
                    if self.service_case=='error':xml=xml.replace(b'<key>Type</key>',b'<key>Error</key>')
                    app=struct.pack('>I',9000 if self.service_case=='oversize' else len(xml))+xml
                    ack=1+len(payload)
                    if self.service_case=='fragment':self.rxqueue.extend([reply(101,ack,16,app[:3],18),reply(104,ack,16,app[3:],19)])
                    else:self.rxqueue.append(reply(101,ack,16,app,18))
                u.reg_write(UC_ARM_REG_R0,20);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR));return
        super().hook(u,a,size,ctx)
for case in ['good','fragment','bad_type','error','oversize','refused']:
    v=ServiceVM(case);assert v.attach()==1;v.call(v.worker,[0]);summary=v.captured
    assert summary['state']==(9 if case in ('good','fragment') else 7),summary
    if case=='refused':assert summary['error']=='0x2110'
    if case in ('good','fragment'):assert summary['text']=='iPhone service confirmed over USB'
    results.append({'case':'built-in phone service '+case,'passed':True,'result':summary})
sys.path.insert(0,str(ROOT/'iphone-usb/tools'))
from read_report import decode_report
raw=bytes(v.u.mem_read(v.mail,33104));decoded=decode_report(raw)
assert decoded['pid']==0x12a8 and decoded['configurations'][0]['decoded']['interfaces'][0]['usbmux_candidate']
results.append({'case':'CE snapshot ABI and offline report decoder','passed':True})
report={'binary_sha256':hashlib.sha256(PATH.read_bytes()).hexdigest(),'hardware_tested':False,'cases':results}
(ROOT/'iphone-usb/dist/arm-test-results.json').write_text(json.dumps(report,indent=2));print(json.dumps(report,indent=2))
