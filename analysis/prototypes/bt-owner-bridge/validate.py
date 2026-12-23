"""Compiled bridge -> unchanged original ARM controls -> explicit simulated PCM peer."""
from pathlib import Path
import sys,json,struct,hashlib,math,wave
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[2]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
sys.path.insert(0,str(ROOT/'analysis/bluetooth-re'))
from validate_recovered_contracts import setup
from elftools.elf.elffile import ELFFile
import pefile
from unicorn.arm_const import *

BASE=0x200000;DELTA=BASE-0x10000
with (HERE/'build/collector.elf').open('rb') as stream:
    elf=ELFFile(stream);symbols={s.name:s['st_value']+DELTA for s in elf.get_section_by_name('.symtab').iter_symbols() if s.name}
proxy=pefile.PE(str(HERE/'candidate/ABH.dll'))
names=json.loads((HERE/'candidate/owner-build.json').read_text())['proxy_exports'][:21]
class Peer:
    def __init__(self):self.playing=False;self.track=0;self.keys=[];self.samples=[];self.phase=0
    def command(self,key,pressed):
        self.keys.append((key,pressed))
        if not pressed:return
        if key==5:self.playing=True
        elif key==6:self.playing=False
        elif key==7:self.playing=False;self.phase=0
        elif key==8:self.track=(self.track+1)%3
        elif key==4:self.track=(self.track-1)%3
    def render(self,count=800):
        frequency=(220,330,440)[self.track]
        block=[int(6000*math.sin(2*math.pi*frequency*(self.phase+i)/8000)) if self.playing else 0 for i in range(count)]
        self.phase+=count;self.samples.extend(block);return block

class Bridge:
    def __init__(self):
        self.arm,self.ctrl,self.ui,self.commands=setup();a=self.arm;self.thread=17;self.tick=1000;self.files=set();self.file_attributes=lambda path:(0x20 if path in self.files else 0xffffffff);self.tls={};self.proc=None;self.forward_calls=[];self.peer=Peer()
        original_run=a.run
        def bounded_run(address,*args):a.done=False;original_run(address,*args)
        a.run=bounded_run
        image=bytearray(proxy.get_memory_mapped_image())
        for block in proxy.DIRECTORY_ENTRY_BASERELOC:
            for entry in block.entries:
                if entry.type==3:struct.pack_into('<I',image,entry.rva,(struct.unpack_from('<I',image,entry.rva)[0]+DELTA)&0xffffffff)
                else:assert entry.type==0
        a.u.mem_map(BASE,(len(image)+4095)&~4095);a.u.mem_write(BASE,bytes(image))
        def wide(pointer):
            out=bytearray()
            while True:
                word=bytes(a.u.mem_read(pointer,2));pointer+=2
                if word==b'\0\0':return out.decode('utf-16le')
                out.extend(word)
        def read(args):
            sizeptr=struct.unpack('<I',bytes(a.u.mem_read(a.u.reg_read(UC_ARM_REG_SP),4)))[0]
            try:data=bytes(a.u.mem_read(args[1],args[3]))
            except Exception:a.word(sizeptr,0);return 0
            a.u.mem_write(args[2],data);a.word(sizeptr,len(data));return 1
        def register(args):self.proc=struct.unpack('<I',bytes(a.u.mem_read(args[0]+4,4)))[0];return 1
        def load(args):assert wide(args[0])==r'\DiskA\Shared\hmi.dll';return 123
        def resolve(args):return 0x7c0000+names.index(wide(args[1]))*16
        api={'LoadLibraryW':load,'GetProcAddressW':resolve,'IsPrimaryThread':lambda args:int(self.thread==17),
             'ReadProcessMemory':read,'GetWindowThreadProcessId':lambda args:a.word(args[1],99) or 17,
             'OpenProcess':lambda args:321,'RegisterClassW':register,
             'CreateWindowExW':lambda args:0x444,'DefWindowProcW':lambda args:0,'OutputDebugStringW':lambda args:0,
             'GetFileAttributesW':lambda args:self.file_attributes(wide(args[0])),'CreateDirectoryW':lambda args:1,'GetTickCount':lambda args:self.tick,
             'EnterCriticalSection':lambda args:0,'LeaveCriticalSection':lambda args:0,
             'CreateFileMappingW':lambda args:(assert_snapshot_name(wide(struct.unpack('<I',bytes(a.u.mem_read(a.u.reg_read(UC_ARM_REG_SP)+4,4)))[0])),0x555)[1],'MapViewOfFile':lambda args:0x30000000}
        a.u.mem_map(0x30000000,0x1000)   # AB_SNAPSHOT shared block
        for dep in proxy.DIRECTORY_ENTRY_IMPORT:
            for imp in dep.imports:
                endpoint=0x7b0000+len(a.hooks)*16
                a.word(BASE+imp.address-0x10000,endpoint);a.hooks[endpoint]=api[imp.name.decode()]
        for index,name in enumerate(names):
            def forward(args,index=index,name=name):
                stack=list(struct.unpack('<II',bytes(a.u.mem_read(a.u.reg_read(UC_ARM_REG_SP),8))))
                self.forward_calls.append({'name':name,'registers':args,'stack':stack});return 1
            a.hooks[0x7c0000+index*16]=forward
        old=a.hooks[0x88b04]
        def module(args):
            result=old(args);key,pressed=struct.unpack('<II',bytes(a.u.mem_read(a.u.reg_read(UC_ARM_REG_SP),8)))
            assert args[2:]==[0x33,2];self.peer.command(key,pressed);return result
        a.hooks[0x88b04]=module
        a.run(BASE+proxy.OPTIONAL_HEADER.AddressOfEntryPoint,BASE,1,0)
        a.run(symbols['ab_hmi_18'],0x710400)
        assert self.proc
    def request(self,operation,sequence=1,argument=0,magic=0x41425431,version=1,length=24,tag=0x41425431):
        a=self.arm;payload=struct.pack('<6I',magic,version,24,sequence,operation,argument)
        a.u.mem_write(0x710000,payload);a.u.mem_write(0x710100,struct.pack('<III',tag,length,0x710000))
        a.run(self.proc,0x444,0x4a,0,0x710100);return a.u.reg_read(UC_ARM_REG_R0)

def assert_snapshot_name(name):assert name=='AzeraBtOwnerBridge1.Snapshot',name
cases=[]
def case(name,body):body();cases.append({'name':name,'passed':True})
for operation,key in ((1,5),(2,6),(3,7),(4,8),(5,4)):
    def verify(operation=operation,key=key):
        b=Bridge();assert b.request(operation)==1;assert b.peer.keys==[(key,1),(key,0)]
    case(f'compiled WM_COPYDATA operation {operation} executes original remote key {key}',verify)
for kwargs in ({'magic':0},{'version':2},{'length':23},{'length':25},{'tag':0},{'sequence':0}):
    def reject(kwargs=kwargs):
        b=Bridge();assert b.request(1,**kwargs)==2;assert not b.commands
    case('malformed request '+str(kwargs),reject)
def replay():
    b=Bridge();assert b.request(1,77)==1;assert b.request(1,77)==9;assert len(b.commands)==2
case('ambiguous timeout retry cannot duplicate last action',replay)
def wrong_thread():
    b=Bridge();b.thread=18;assert b.request(1)==8;assert not b.commands
case('wrong thread rejected',wrong_thread)
for offset in (0xd14,0xd17):
    def disconnected(offset=offset):
        b=Bridge();b.arm.u.mem_write(b.ctrl+offset,b'\0');assert b.request(1)==5;assert not b.commands
    case(f'disconnected owner field {offset:#x}',disconnected)
for offset in (0x2409,0x240c):
    def busy(offset=offset):
        b=Bridge();b.arm.u.mem_write(b.ui+offset,b'\1');assert b.request(1)==4;assert not b.commands
    case(f'call/voice busy {offset:#x}',busy)
def invalid_slot():
    b=Bridge();b.arm.u.mem_write(b.ctrl+0xcb2,b'\1');assert b.request(1)==3;assert not b.commands
case('slot equal to count rejected before buggy original getter',invalid_slot)
def unavailable():
    b=Bridge();b.arm.word(0xb5a70,0);assert b.request(1)==3
case('owner unavailable',unavailable)
def invalid_pointer():
    b=Bridge();b.arm.word(0xb5a70,0xdeadbeef);assert b.request(1)==3;assert not b.commands
case('unreadable owner pointer rejected without execution',invalid_pointer)
def missing_queue():
    b=Bridge();b.arm.word(b.ctrl+0x2cbc,0);assert b.request(1)==3;assert not b.commands
case('uninitialized command owner rejected',missing_queue)
def invalid_copy():
    b=Bridge();b.arm.run(b.proc,0x444,0x4a,0,0xdeadbeef)
    assert b.arm.u.reg_read(UC_ARM_REG_R0)==2;assert not b.commands
case('unreadable COPYDATA descriptor rejected',invalid_copy)
def stale_code():
    b=Bridge();b.arm.u.mem_write(0x69770,b'\0\0\0\0');b.arm.word(symbols['owner_thread'],0)
    b.arm.run(symbols['AbResolve'],18);assert b.request(1)==3;assert not b.commands
case('runtime code signature mismatch disables bridge',stale_code)
def unsupported():
    b=Bridge();assert b.request(42)==7;assert b.request(1,argument=1)==2;assert not b.commands
case('unsupported opcode and extra argument rejected',unsupported)
def state():
    b=Bridge();assert b.request(0)==0x40000001
    assert [b.request(6,argument=i)&255 for i in range(9)]==[1,1,255,0,0,1,0,0,1]
case('fresh numerical state reads and version handshake',state)
def snapshot():
 b=Bridge();assert b.request(16,sequence=55)==0x40000001
 s=struct.unpack('<25I',bytes(b.arm.u.mem_read(0x30000000,100)))
 assert s[0]==0x41425353 and s[2]==55 and s[3]==1
 single=[b.request(6,sequence=100+i,argument=i)&0xffffff for i in range(9)]
 assert list(s[4:13])==single,(s[4:13],single)
 assert s[13]==b.request(6,sequence=200,argument=9)&0xffffff and s[14]==b.request(6,sequence=201,argument=16)&0xffffff
 for i in range(s[12]):assert s[20+i]==b.request(6,sequence=300+i,argument=10+i)&0xffffff
 assert b.request(16,sequence=56,argument=1)==2 and not b.commands
case('AB_SNAPSHOT copies every polled STATE field in one read-only request',snapshot)
def forwards():
    b=Bridge();a=b.arm
    for i in range(21):
        a.word(0x7efff0,0x12345678);a.word(0x7efff4,0x23456789)
        a.run(symbols[f'ab_hmi_{i}'],0x1111,0x2222,0x3333,0x4444)
        assert b.forward_calls[-1]=={'name':names[i],'registers':[0x1111,0x2222,0x3333,0x4444],'stack':[0x12345678,0x23456789]}
case('all 21 proxy thunks preserve register and stacked arguments',forwards)
b=Bridge();assert not any(b.peer.render(4000))
assert b.request(1,1)==1;first=b.peer.render(4000);assert any(first)
assert b.request(4,2)==1;second=b.peer.render(4000);assert any(second) and first!=second
assert b.request(2,3)==1;assert not any(b.peer.render(4000))
assert b.request(1,4)==1;assert any(b.peer.render(4000))
assert b.request(3,5)==1;assert not any(b.peer.render(4000))
audio=HERE/'emulated-playback.wav'
with wave.open(str(audio),'wb') as out:
    out.setparams((1,2,8000,len(b.peer.samples),'NONE','not compressed'));out.writeframes(struct.pack('<'+'h'*len(b.peer.samples),*b.peer.samples))
cases.append({'name':'original remote keys drive explicit simulated track PCM/play/pause/stop transitions','passed':True})
report={'passed':True,'cases':cases,'case_count':len(cases),'bridge_sha256':hashlib.sha256((HERE/'candidate/ABH.dll').read_bytes()).hexdigest(),
        'owner_sha256':hashlib.sha256((ROOT/'My Device/DiskA/application/BT/btNeoP.exe').read_bytes()).hexdigest(),
        'audio':{'file':audio.name,'sha256':hashlib.sha256(audio.read_bytes()).hexdigest(),'frames':len(b.peer.samples),'rate':8000,'channels':1,'bits':16},
        'executed':['compiled proxy ARM forwarding thunks','compiled owner IPC window procedure and request validation','unchanged btNeo streaming operation 0x69770 and original gates'],
        'fixtures':['CE loading/export lookup, thread id, safe reads and window registration','owner initialization, numerical connection/service states','OS locks and secondary module/UI effects','terminal module builder intercepted; key events drive a generated-tone PCM peer'],
        'native_ce_verified':False,'original_module_serialization_end_to_end':False,'physical_audio_verified':False}
(HERE/'validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(f'{len(cases)} compiled bridge/original ARM/audio cases passed')
