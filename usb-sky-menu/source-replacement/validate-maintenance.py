"""Fault-inject CE filesystem APIs while executing production ARM storage code."""
from pathlib import Path
import hashlib,json,re,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_PC
BUILD=HERE/'build/maintenance-tests';BUILD.mkdir(parents=True,exist_ok=True)
code='''#include "../../maintenance/storage.c"
void Entry(void){}
int Install(void){return gmm_install();}
int Quarantine(void){return gmm_quarantine();}
int Uninstall(void){return gmm_uninstall();}
'''
(BUILD/'harness.c').write_text(code)
names=list(dict.fromkeys(re.findall(r'extern\s+[^;\n]*?\b(\w+)\s*\(',(HERE/'maintenance/storage.c').read_text())))
names+=['Snapshot','First','More','CloseSnapshot']
(BUILD/'stubs.s').write_text('.syntax unified\n.arm\n.text\n'+''.join(f'.global {name}\n{name}:\nbx lr\n' for name in names))
(BUILD/'layout.ld').write_text('ENTRY(Entry)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
def run(args):
    r=subprocess.run(args,capture_output=True,text=True)
    if r.returncode:raise RuntimeError(r.stdout+r.stderr)
common=[str(zig),'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm']
run(common+['-O1','-ffreestanding','-fshort-wchar','-fno-builtin','-c',str(BUILD/'harness.c'),'-o',str(BUILD/'harness.o')])
run(common+['-c',str(BUILD/'stubs.s'),'-o',str(BUILD/'stubs.o')])
run([str(zig),'build-exe',str(BUILD/'harness.o'),str(BUILD/'stubs.o'),'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',str(BUILD/'layout.ld'),'-fentry=Entry','-femit-bin='+str(BUILD/'harness.elf')])
with (BUILD/'harness.elf').open('rb') as f:
    elf=ELFFile(f);sections=[(s['sh_addr'],s.data()) for s in elf.iter_sections() if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS']
    symbols={s.name:s['st_value'] for s in elf.get_section_by_name('.symtab').iter_symbols()}
CONFIG='\\diska\\application\\systemcfg.xml';TARGET='\\diska3\\gmarket-replacement-v1\\gmarket.exe'
BACKUP='\\diska3\\gmarketreplacementrecovery-v1\\systemcfg.original.xml'
original=(ROOT/'My Device/DiskA/application/systemCfg.xml').read_bytes()
payload=(HERE.parent/'GMarket-replacement-v1-candidate/GMarket.exe').read_bytes()
class Fixture:
    def __init__(self,fault=None,running=False):
        self.cpu=Uc(UC_ARCH_ARM,UC_MODE_ARM);self.cpu.mem_map(0x10000,0x200000);self.cpu.mem_map(0x700000,0x20000)   # the manager is 1.33 MB now
        for a,data in sections:self.cpu.mem_write(a,data)
        self.files={CONFIG:original};self.dirs={'\\diska','\\diska\\application','\\diska3'}
        self.handles={};self.next_handle=100;self.error=0;self.fault=fault;self.running=running;self.writes=0
        self.addresses={symbols[name]:name for name in names};self.cpu.hook_add(UC_HOOK_CODE,self.hook)
    def wide(self,address):
        if not address:return ''
        text=[]
        for i in range(260):
            value=struct.unpack('<H',self.cpu.mem_read(address+2*i,2))[0]
            if not value:return ''.join(text).lower()
            text.append(chr(value))
        raise AssertionError('unbounded path')
    def word(self,address,value):self.cpu.mem_write(address,struct.pack('<I',value))
    def handle(self,path):
        result=self.next_handle;self.next_handle+=1;self.handles[result]=[path,0];return result
    def hook(self,cpu,address,size,data):
        name=self.addresses.get(address)
        if not name:return
        args=[cpu.reg_read(r) for r in (UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)]
        stack=cpu.reg_read(UC_ARM_REG_SP)
        result=1
        if name=='GetFileAttributesW':
            path=self.wide(args[0]);result=16 if path in self.dirs else 32 if path in self.files else 0xffffffff;self.error=2 if result==0xffffffff else 0
        elif name=='CreateDirectoryW':
            path=self.wide(args[0]);result=int(self.fault!='directory' and path not in self.dirs)
            if result:self.dirs.add(path)
        elif name=='CreateFileW':
            path=self.wide(args[0]);disposition=struct.unpack('<I',cpu.mem_read(stack,4))[0]
            if disposition==1:
                if path in self.files or self.fault=='create':result=0xffffffff;self.error=80
                else:self.files[path]=b'';result=self.handle(path)
            elif disposition==3:
                result=self.handle(path) if path in self.files else 0xffffffff
                if result==0xffffffff:self.error=2
            else:raise AssertionError('unsupported file disposition')
        elif name=='ReadFile':
            path,pos=self.handles[args[0]];chunk=self.files[path][pos:pos+args[2]]
            if self.fault=='read' and '.pending-' in path:result=0;chunk=b''
            if self.fault=='shortread' and '.pending-' in path and chunk:chunk=chunk[:-1]
            cpu.mem_write(args[1],chunk) if chunk else None;self.word(args[3],len(chunk));self.handles[args[0]][1]+=len(chunk)
        elif name=='WriteFile':
            path,pos=self.handles[args[0]];self.writes+=1;chunk=bytes(cpu.mem_read(args[1],args[2]))
            if self.fault=='shortwrite' and '.pending-' in path:chunk=chunk[:len(chunk)//2]
            if self.fault=='zerowrite' and '.pending-' in path:chunk=bytes(len(chunk))
            if self.fault=='write' and '.pending-' in path:result=0;chunk=b''
            prior=self.files[path];self.files[path]=prior[:pos]+chunk+prior[pos+len(chunk):];self.handles[args[0]][1]+=len(chunk);self.word(args[3],len(chunk))
        elif name=='FlushFileBuffers':result=int(self.fault!='flush')
        elif name=='CloseHandle':
            path=self.handles.pop(args[0],[None])[0];result=int(not(self.fault=='close' and path and '.pending-' in path))
        elif name=='MoveFileW':
            source=self.wide(args[0]);target=self.wide(args[1]);result=int(self.fault!='rename' and source in self.files and target not in self.files)
            if result:
                self.files[target]=self.files.pop(source)
                if self.fault=='activation-corrupt' and target==TARGET:self.files[target]=b'broken'
        elif name=='DeleteFileW':
            path=self.wide(args[0]);result=int(self.fault!='delete' and path in self.files)
            if result:del self.files[path]
        elif name=='GetLastError':result=self.error
        elif name=='LoadLibraryW':result=0 if self.fault=='toolhelp' else 10
        elif name=='FreeLibrary':result=1
        elif name=='GetProcAddressW':
            mapping={'createtoolhelp32snapshot':'Snapshot','process32first':'First','process32next':'More','closetoolhelp32snapshot':'CloseSnapshot'}
            result=symbols[mapping[self.wide(args[1])]]
        elif name=='Snapshot':result=0xffffffff if self.fault=='snapshot' else 20
        elif name=='First':
            if self.fault=='first':result=0
            else:
                executable='GMarket.exe' if self.running else 'explorer.exe';cpu.mem_write(args[1]+36,(executable+'\0').encode('utf-16le'))
        elif name=='More':result=0
        elif name=='CloseSnapshot':result=1
        else:raise AssertionError(name)
        cpu.reg_write(UC_ARM_REG_R0,result&0xffffffff);cpu.reg_write(UC_ARM_REG_PC,cpu.reg_read(UC_ARM_REG_LR))
    def call(self,name):
        self.cpu.reg_write(UC_ARM_REG_SP,0x71fff0);self.cpu.reg_write(UC_ARM_REG_LR,0x10fff0)
        self.cpu.emu_start(symbols[name],0x10fff0,count=30000000)
        if self.cpu.reg_read(UC_ARM_REG_PC)!=0x10fff0:raise AssertionError('instruction bound exceeded')
        return self.cpu.reg_read(UC_ARM_REG_R0)
cases=[]
def check(label,fixture,operation,expected):
    result=fixture.call(operation)
    if result!=expected:raise AssertionError((label,result,expected))
    if fixture.files.get(CONFIG)!=original:raise AssertionError('factory configuration changed')
    cases.append({'name':label,'passed':True});return fixture
f=check('fresh verified internal stage',Fixture(),'Install',1)
assert f.files[TARGET]==payload and f.files[BACKUP]==original
check('repair exact candidate without rewriting',f,'Install',1)
check('verified candidate quarantine',f,'Quarantine',1);assert TARGET not in f.files and any('.quarantine-' in p for p in f.files)
check('offline repair after quarantine',f,'Install',1);check('delete only exact managed candidate',f,'Uninstall',1)
assert TARGET not in f.files and BACKUP in f.files
for fault in ('directory','create','write','shortwrite','zerowrite','read','shortread','flush','close','rename','activation-corrupt','toolhelp','snapshot','first'):
    f=check('install refuses '+fault,Fixture(fault),'Install',0)
    assert TARGET not in f.files
    if fault in ('write','shortwrite','zerowrite','read','shortread','close','rename','activation-corrupt'):assert any('.pending-' in p or '.failed-' in p for p in f.files)
f=Fixture();f.files[TARGET]=b'unknown'
for operation in ('Install','Quarantine','Uninstall'):check('preserve unknown candidate during '+operation,f,operation,0);assert f.files[TARGET]==b'unknown'
f=Fixture();f.files[BACKUP]=b'unknown';check('preserve unknown original backup',f,'Install',0);assert f.files[BACKUP]==b'unknown' and TARGET not in f.files
f=Fixture(running=True)
for operation in ('Install','Quarantine','Uninstall'):check('refuse running app during '+operation,f,operation,0)
f=Fixture('delete');f.files[TARGET]=payload;check('delete failure preserves candidate',f,'Uninstall',0);assert f.files[TARGET]==payload
f=Fixture('rename');f.files[TARGET]=payload;check('quarantine rename failure preserves candidate',f,'Quarantine',0);assert f.files[TARGET]==payload
f=Fixture();f.files[TARGET]=payload+b'EXTRA';check('trailing bytes refuse candidate',f,'Uninstall',0)
report={'passed':True,'compiledARM':True,'caseCount':len(cases),'cases':cases,'filesystemAPIs':'in-memory fixtures',
        'actualCEFilesystemTested':False,'physicalCarTested':False,'payloadSHA256':hashlib.sha256(payload).hexdigest(),
        'storageSourceSHA256':hashlib.sha256((HERE/'maintenance/storage.c').read_bytes()).hexdigest()}
out=HERE.parent/'GMarket-replacement-v1-candidate'
(out/'maintenance-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({'passed':True,'compiledARM':True,'cases':len(cases)},indent=2))
