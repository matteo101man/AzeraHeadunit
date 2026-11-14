"""Production ARM mode coordinator differentially executed against original LibSystem ARM.
Both sides run the same inputs; only original imports/production port callbacks are fixtures.
No native library, transport, driver or readiness activation.
"""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1];OUT=HERE.parent/'GMarket-replacement-v1-candidate'
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
REGS=(UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)
def digest(path):return hashlib.sha256(Path(path).read_bytes()).hexdigest()
def s32(v):v&=0xffffffff;return v-(1<<32) if v&0x80000000 else v

# ---- production side
BUILD=HERE/'build/mode-tests';BUILD.mkdir(parents=True,exist_ok=True)
(BUILD/'harness.c').write_text(r'''
#include "../../runtime/mode.c"
GM_MODE mode;int start_result;GM_U32 events[96];GM_U32 count;GM_U8 packet[260];
static void put(GM_U32 a,GM_U32 b,GM_U32 c){if(count<93){events[count]=a;events[count+1]=b;events[count+2]=c;count+=3;}}
static int p_start(void*x,GM_U32 m,int a){(void)x;put(1,m,(GM_U32)a);return start_result;}
static void p_end(void*x,GM_U32 m,GM_U32 h){(void)x;put(2,m,h);}
static void p_send(void*x,GM_U32 c,GM_U32 v){(void)x;put(3,c,v);}
static void p_auth(void*x,GM_U32 v){(void)x;put(4,v,0);}
static void p_refresh(void*x){(void)x;put(5,0,0);}
static void p_backup(void*x){(void)x;put(6,0,0);}
static void p_lcd(void*x,GM_U32 v){(void)x;put(7,v,0);}
const GM_MODE_PORT port={0,p_start,p_end,p_send,p_auth,p_refresh,p_backup,p_lcd};
void Entry(void){}
void Set(int selected,GM_U32 restart,GM_U32 power,GM_U32 acc){gm_mode_reset(&mode);mode.selected=selected;mode.restart=restart;mode.power=power;mode.acc=acc;count=0;}
void Fixture(GM_U32 authority,int start){mode.authority=authority;start_result=start;}
int SourceOn(GM_U32 s){return gm_mode_source_on(&mode,&port,s);}
int AccOff(void){return gm_mode_acc_off(&mode,&port);}
int PowerOff(GM_U32 a,GM_U32 b){return gm_mode_power_off(&mode,&port,a,b);}
void Power(GM_U32 p){gm_mode_power(&mode,p);}
int Switch(GM_U32 m,int a){return gm_mode_switch(&mode,&port,m,a);}
GM_U32 Receive(GM_U32 n){int out=0x5a5a;GM_U32 r=gm_mode_receive(&mode,&port,packet,n,&out);return r|((GM_U32)(out&0xffff)<<8);}
GM_U32 Value(GM_U32 i){return i==0?(GM_U32)mode.selected:i==1?mode.acc:i==2?mode.restart:i==3?mode.previous_power:i==4?mode.power:mode.authority;}
''')
(BUILD/'layout.ld').write_text('ENTRY(Entry)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
for cmd in ([str(zig),'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O0','-ffreestanding','-fshort-wchar','-fno-builtin','-c',str(BUILD/'harness.c'),'-o',str(BUILD/'harness.o')],
            [str(zig),'build-exe',str(BUILD/'harness.o'),'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',str(BUILD/'layout.ld'),'-fentry=Entry','-femit-bin='+str(BUILD/'harness.elf')]):
    r=subprocess.run(cmd,capture_output=True,text=True);assert r.returncode==0,r.stdout+r.stderr
with (BUILD/'harness.elf').open('rb') as f:
    elf=ELFFile(f);sections=[(s['sh_addr'],s.data()) for s in elf.iter_sections() if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS']
    symbols={s.name:s['st_value'] for s in elf.get_section_by_name('.symtab').iter_symbols()}
prod=Uc(UC_ARCH_ARM,UC_MODE_ARM);prod.mem_map(0x10000,0x80000);prod.mem_map(0x700000,0x20000)
for a,data in sections:prod.mem_write(a,data)
def pcall(name,*args):
    for reg,arg in zip(REGS,args):prod.reg_write(reg,arg&0xffffffff)
    prod.reg_write(UC_ARM_REG_SP,0x71fff0);prod.reg_write(UC_ARM_REG_LR,0x8fff0);prod.emu_start(symbols[name],0x8fff0,count=200000)
    assert prod.reg_read(UC_ARM_REG_PC)==0x8fff0,'Incomplete production call '+name
    return prod.reg_read(UC_ARM_REG_R0)
def pword(name,i=0):return struct.unpack('<I',prod.mem_read(symbols[name]+4*i,4))[0]
NAMES={1:'start',2:'end',3:'send',4:'authority',5:'refresh',6:'backup',7:'lcd'}
def pevents():
    raw=[pword('events',i) for i in range(pword('count'))]
    out=[]
    for i in range(0,len(raw),3):
        kind=NAMES[raw[i]]
        if kind=='start':out.append((kind,raw[i+1],s32(raw[i+2]) if raw[i+1] in (1,6) else None))
        elif kind in ('end','send'):out.append((kind,raw[i+1],raw[i+2]))
        elif kind in ('authority','lcd'):out.append((kind,raw[i+1]))
        else:out.append((kind,))
    return out
def pstate():return (s32(pcall('Value',0)),)+tuple(pcall('Value',i) for i in range(1,5))

# ---- original side
LIB=ROOT/'My Device/DiskA/application/AV/LibSystem.dll';pe=pefile.PE(str(LIB));base=pe.OPTIONAL_HEADER.ImageBase
orig=Uc(UC_ARCH_ARM,UC_MODE_ARM);orig.mem_map(base,(pe.OPTIONAL_HEADER.SizeOfImage+4095)&~4095);orig.mem_write(base,pe.get_memory_mapped_image());orig.mem_map(0x700000,0x30000)
STATE=0x700000;DATA=0x70e000;ordinals=json.loads((ROOT/'analysis/bluetooth-re/ordinal-maps.json').read_text());stubs={}
for descriptor in pe.DIRECTORY_ENTRY_IMPORT:
    for imp in descriptor.imports:
        address=0x720000+len(stubs)*16
        stubs[address]=imp.name.decode() if imp.name else ordinals.get(descriptor.dll.decode().lower(),{}).get(str(imp.ordinal),str(imp.ordinal))
        orig.mem_write(imp.address,struct.pack('<I',address))
LIBMODE={'lRadio':1,'lIPOD':5,'lXM':6,'lCDP':9,'lAux':0x12,'lUSB':0x14,'lTMU':0x21}
# Logging, the TMU GPS-time acknowledgement and stack-cookie helpers are outside the coordinator contract.
IGNORED={'lCommRetailMsg','OutputDebugStringW','lTMUAckGPSTime','__security_check_cookie','__GSHandlerCheck','lSoundGetSoundAuthority'}
fixture={'authority':0,'start':1};oevents=[];ignored_seen=set();used=set()
def ohook(machine,address,size,unused):
    name=stubs.get(address)
    if name is None:return
    used.add(name);args=[machine.reg_read(r) for r in REGS];result=1
    if name=='lSoundGetSoundAuthority':result=fixture['authority']
    elif name=='lCommSendData':
        assert args[0]==0xe0 and args[2]==1,'unexpected original send '+str(args)
        oevents.append(('send',args[1],machine.mem_read(args[3],1)[0]))
    elif name.endswith('ModeStart'):
        mode=LIBMODE[name[:-len('ModeStart')]];oevents.append(('start',mode,s32(args[0]) if mode in (1,6) else None));result=fixture['start']
    elif name.endswith('ModeEnd'):oevents.append(('end',LIBMODE[name[:-len('ModeEnd')]],args[0]))
    elif name=='lSoundSetSoundAuthority':oevents.append(('authority',args[0]))
    elif name=='lSoundRequestBasicStatus':oevents.append(('refresh',))
    elif name=='lVideoRequestOffStatus':
        assert oevents and oevents[-1]==('refresh',),'video off request without preceding basic status'
    elif name=='lBackupSaveBackupData':oevents.append(('backup',))
    elif name=='lVideoSaveLCDBright':oevents.append(('lcd',args[0]))
    elif name in IGNORED:ignored_seen.add(name)
    else:ignored_seen.add(name)
    if name in ('__security_check_cookie','__GSHandlerCheck'):result=0
    machine.reg_write(UC_ARM_REG_R0,result&0xffffffff);machine.reg_write(UC_ARM_REG_PC,machine.reg_read(UC_ARM_REG_LR))
orig.hook_add(UC_HOOK_CODE,ohook,begin=0x720000,end=0x720000+16*len(stubs))
def oput(offset,value):orig.mem_write(STATE+offset,struct.pack('<I',value&0xffffffff))
def oword(offset):return struct.unpack('<I',orig.mem_read(STATE+offset,4))[0]
def ocall(address,*args):
    for reg,value in zip(REGS,args):orig.reg_write(reg,value&0xffffffff)
    orig.reg_write(UC_ARM_REG_SP,0x71ef00);orig.reg_write(UC_ARM_REG_LR,0x72fff0);orig.emu_start(address,0x72fff0,count=500000)
    assert orig.reg_read(UC_ARM_REG_PC)==0x72fff0,'Incomplete original call'
    return orig.reg_read(UC_ARM_REG_R0)
def ostate():return (s32(oword(8)),oword(0xc),oword(0x58),oword(0x9c),oword(0xa0))

# ---- differential driver
cases=0;groups={};first_failures=[]
def setup(selected,restart,power,acc,authority,start):
    orig.mem_write(STATE,bytes(0x10000));oput(8,selected);oput(0x58,restart);oput(0xa0,power);oput(0xc,acc)
    fixture['authority']=authority;fixture['start']=start;oevents.clear()
    pcall('Set',selected,restart,power,acc);pcall('Fixture',authority,start)
def compare(group,label,oret,pret):
    global cases
    o=(s32(oret),ostate(),list(oevents));p=(s32(pret),pstate(),pevents())
    if o!=p:
        first_failures.append({'group':group,'case':label,'original':repr(o),'production':repr(p)})
        raise AssertionError(f'{group} {label}\noriginal  ={o}\nproduction={p}')
    cases+=1;groups[group]=groups.get(group,0)+1
for source in range(256):
    for selected in ('same','different',-1,0):
        sel=source if selected=='same' else (0xa5 if source==0x81 else 0x81) if selected=='different' else selected
        for restart in (0,1):
            for start in (1,7,0,-1):
                for acc in (0,3):
                    setup(sel,restart,0,acc,1,start);orig.mem_write(DATA,bytes([source,0,0,0]))
                    compare('source-on',f'src={source:02x} sel={sel} restart={restart} start={start} acc={acc}',ocall(0x10302c,STATE,1,DATA),pcall('SourceOn',source))
for authority in list(range(0x24))+[0xff,0xffffffff]:
    for source in (0x71,0x81,0x90,0xa1,0xa5,0xad,0xc0,0xc9,0x42):
        setup(0x82,0,2,1,authority,1);orig.mem_write(DATA,bytes([source,0,0,0]))
        compare('authority-handoff',f'auth={authority:x} src={source:02x}',ocall(0x10302c,STATE,1,DATA),pcall('SourceOn',source))
    for mode in (0,1,5,6,9,0x12,0x14,0x20,0x21,0x22,7):
        for start in (1,0):
            setup(0x81,0,1,2,authority,start)
            compare('coordinator-switch',f'auth={authority:x} mode={mode:x} start={start}',ocall(0x102b4c,STATE,mode,0x81),pcall('Switch',mode,0x81))
    for acc in range(4):
        setup(0x81,0,1,acc,authority,1);compare('acc-off',f'auth={authority:x} acc={acc}',ocall(0x102d08,STATE),pcall('AccOff'))
for d0 in (0,1,0x7f,0xfe,0xff):
    for d1 in (0,1,2,0xff):
        for selected in (-1,0,0x81,0xc9):
            for power in range(6):
                for authority in (0,1,0x20):
                    setup(selected,0,power,2,authority,1);orig.mem_write(DATA,bytes([d0,d1,0,0]))
                    compare('power-off',f'd={d0:02x}{d1:02x} sel={selected} power={power} auth={authority:x}',ocall(0x102d90,STATE,2,DATA),pcall('PowerOff',d0,d1))
for current in range(6):
    for power in range(8):
        setup(0x81,0,current,2,1,1);ocall(0x102800,STATE,power);pcall('Power',power)
        compare('power-transition',f'{current}->{power}',0,0)
# Production-only framing: receive wrapper must equal the direct handlers and refuse malformed packets.
framing=[]
def prx(data):prod.mem_write(symbols['packet'],bytes(data));v=pcall('Receive',len(data));return v&0xff,s32((v>>8)&0xffff|(0xffff0000 if v&0x800000 else 0))
pcall('Set',-1,0,0,0);pcall('Fixture',0,1)
for name,data,expect in [('short',[0xe0],3),('length mismatch',[0xe0,5,0x14,0x81],3),('non-E0',[0x71,2,0x14,0x81],2),('other E0',[0xe0,2,0x12,1],2),
                         ('source without data',[0xe0,1,0x14],3),('power-off one byte',[0xe0,2,0x15,0],3)]:
    status,_=prx(data);assert status==expect,(name,status);framing.append(name)
pcall('Set',-1,0,0,0);pcall('Fixture',0,1);status,ret=prx([0xe0,5,0x14,0x81,0,0,0]);assert status==0 and ret==1 and pevents()==[('start',1,0x81),('send',4,0x81),('refresh',)],(status,ret,pevents());framing.append('complete source-on')
pcall('Set',0x81,0,1,2);pcall('Fixture',1,1);status,ret=prx([0xe0,3,0x15,0,1]);assert status==0 and ret==0x67 and pevents()==[('end',1,0),('send',5,0x70)];framing.append('complete power-off')
pcall('Set',0x81,0,1,2);pcall('Fixture',1,1);status,ret=prx([0xe0,1,0x11]);assert status==0 and ret==0x64 and pevents()==[('backup',),('end',1,0),('send',1,0x70)];framing.append('complete ACC-off')
unexpected=sorted(ignored_seen-IGNORED);assert not unexpected,'Unclassified original imports: '+str(unexpected)
report={'passed':True,'differentialCaseCount':cases,'groups':groups,'framingChecks':framing,
 'compared':'signed return, selected/acc/restart/previous/power state, ordered ModeStart(mode,argument for radio/XM)/ModeEnd(mode,handoff)/E0 notifications/SoundAuthority setter/basic+video status refresh/backup/LCD save',
 'excludedOriginalEffects':sorted(IGNORED&used),
 'originalSHA256':digest(LIB),'producerSHA256':digest(Path(__file__)),
 'sourceFilesSHA256':{str(p.relative_to(ROOT)):digest(p) for p in (HERE/'runtime/mode.c',HERE/'runtime/mode.h',HERE/'runtime/protocol.h')},
 'scope':'Production runtime/mode.c ARM executed against original LibSystem ARM 10302C/102B4C/102D08/102D90/102800 on identical inputs. Subsystem ModeStart results, SoundAuthority getter and controller send are fixtures on both sides. Not integrated proof, native run, audible routing or physical acceptance.',
 'nativeRun':False,'physicalHardwareTested':False}
(OUT/'mode-arm-validation.json').write_text(json.dumps(report,indent=1))
print(json.dumps({k:report[k] for k in ('passed','differentialCaseCount','groups','framingChecks','excludedOriginalEffects')},indent=1))
