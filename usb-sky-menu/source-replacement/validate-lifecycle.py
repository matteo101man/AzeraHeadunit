"""Production ARM lifecycle observations compared with original StandBy code.
OS logging, message routing and next-state entry are fixtures; packet accessors
and original state mutations run unchanged. No hardware readiness is established.
"""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
import pefile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
BUILD=HERE/'build/lifecycle-tests';BUILD.mkdir(parents=True,exist_ok=True)
(BUILD/'harness.c').write_text('''#include "../../runtime/core.c"
GM_LIFECYCLE state;GM_CORE core;GM_U8 packet[257];
void Entry(void){gm_life_reset(&state);}
int Begin(void){return gm_life_begin(&state);}
GM_U32 Receive(GM_U32 n,int app,int auth,GM_U32 now){return gm_life_receive(&state,packet,n,app,auth,now);}
void Disconnect(void){gm_life_disconnect(&state);}
void CoreReset(void){gm_reset(&core,123);}
void CoreTick(GM_U32 now){gm_tick(&core,now);}
int CoreReceive(GM_U32 n,GM_U32 now){return gm_receive(&core,packet,n,now);}
GM_U32 CoreApp(GM_U32 n,int auth,GM_U32 now){return gm_app_event(&core,packet,n,auth,now);}
GM_U32 CoreLife(void){return (GM_U32)&core.life;}
GM_U32 CoreGates(void){return core.state.hardware_ready|core.state.initialization_ready;}
GM_U32 CoreValid(void){return core.state.valid;}
void CoreDisconnect(void){gm_disconnected(&core,123);}
void CoreHandoff(void){GM_U8 p[257],acc[4]={0xe0,2,0x12,1},ready[3]={0xe0,1,0x13};GM_U32 n,t;
 gm_boot_attach(&core.boot,100,5000);gm_boot_next(&core.boot,p,&n,&t);
 gm_boot_written(&core.boot,core.boot.epoch,t,1,n,0);
 gm_receive(&core,acc,4,101);gm_receive(&core,ready,3,102);
 gm_boot_next(&core.boot,p,&n,&t);gm_boot_written(&core.boot,core.boot.epoch,t,1,n,0);
}
''')
(BUILD/'layout.ld').write_text('ENTRY(Entry)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
def run(args):
 r=subprocess.run(args,capture_output=True,text=True)
 if r.returncode:raise RuntimeError(r.stdout+r.stderr)
run([str(zig),'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O0','-ffreestanding','-fno-builtin','-c',str(BUILD/'harness.c'),'-o',str(BUILD/'harness.o')])
run([str(zig),'build-exe',str(BUILD/'harness.o'),'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',str(BUILD/'layout.ld'),'-fentry=Entry','-femit-bin='+str(BUILD/'harness.elf')])
with (BUILD/'harness.elf').open('rb') as f:
 elf=ELFFile(f);sections=[(s['sh_addr'],s.data()) for s in elf.iter_sections() if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS'];symbols={s.name:s['st_value'] for s in elf.get_section_by_name('.symtab').iter_symbols()}
cpu=Uc(UC_ARCH_ARM,UC_MODE_ARM);cpu.mem_map(0x10000,0x80000);cpu.mem_map(0x700000,0x20000)
for a,data in sections:cpu.mem_write(a,data)
regs=(UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)
def invoke(u,address,*args):
 for reg,arg in zip(regs,args):u.reg_write(reg,arg&0xffffffff)
 u.reg_write(UC_ARM_REG_SP,0x71ef00);u.reg_write(UC_ARM_REG_LR,0x71fff0)
 u.emu_start(address,0x71fff0,count=100000);return u.reg_read(UC_ARM_REG_R0)
def call(name,*args):return invoke(cpu,symbols[name],*args)
def snapshot():return bytes(cpu.mem_read(symbols['state'],48))
def fields():return struct.unpack('<10I',snapshot()[:40])
def receive(p,app=0,auth=1,now=123):
 cpu.mem_write(symbols['packet'],p+bytes(257-len(p)));return call('Receive',len(p),app,auth,now)
original=ROOT/'My Device/DiskA/application/UComH_New.exe'
pe=pefile.PE(str(original));image=pe.get_memory_mapped_image();base=pe.OPTIONAL_HEADER.ImageBase
oem=Uc(UC_ARCH_ARM,UC_MODE_ARM);oem.mem_map(base,(len(image)+4095)&~4095);oem.mem_write(base,image);oem.mem_map(0x700000,0x20000)
STATE=0x700000;APP=0x701000;MSG=0x702000;VTABLE=0x703000;QUERY=0x704000
oem.mem_write(QUERY,bytes.fromhex('0ef0a0e1'));oem.mem_write(VTABLE,struct.pack('<II',0,QUERY))
entered=[]
def hook(u,address,size,unused):
 if address in (0x14550,0x222c4,0x22328):pass
 elif address==0x166d8:entered.append(u.reg_read(UC_ARM_REG_R0))
 else:return
 u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
oem.hook_add(UC_HOOK_CODE,hook)
def original_reset():oem.mem_write(STATE,bytes(32));oem.mem_write(APP,bytes(1024));entered.clear()
def original_receive(p,app):
 oem.mem_write(MSG,struct.pack('<I',VTABLE)+bytes(13)+p+bytes(260-len(p)))
 invoke(oem,0x1632c,STATE,APP,MSG,app)
cases=[]
def check(name,ok):
 if not ok:raise AssertionError(name)
 cases.append(name)
call('Entry');check('detached admission is unavailable',receive(bytes([0xe0,2,0x12,1]))==2)
check('standby admission only once',call('Begin')==1 and call('Begin')==0)
for fun in (0x14,0x15):
 for raw in range(256):
  call('Entry');call('Begin');original_reset()
  payload=bytes([raw,raw^0xa5,(raw+1)&255,255-raw]);p=bytes([0xe0,5,fun])+payload
  check(f'power event {fun}:{raw}',receive(p)==0);original_receive(p,0)
  offset=7 if fun==0x14 else 11
  check(f'original four-byte parity {fun}:{raw}',snapshot()[40+(0 if fun==0x14 else 4):44+(0 if fun==0x14 else 4)]==bytes(oem.mem_read(STATE+offset,4))==payload)
  check(f'power event never selects phase {fun}:{raw}',fields()[0]==1 and not entered)
for raw in range(256):
 call('Entry');call('Begin');original_reset();p=bytes([0xe0,2,0x12,raw])
 check(f'ACC observation {raw}',receive(p)==0);original_receive(p,0)
 check(f'ACC opaque parity {raw}',fields()[3]==oem.mem_read(APP+0x15c,1)[0]==raw)
 for fun in (4,5):
  call('Entry');call('Begin');original_reset();p=bytes([0xe0,2,fun,raw])
  check(f'authenticated request {fun}:{raw}',receive(p,1)==1);original_receive(p,1)
  check(f'original request branch {fun}:{raw}',fields()[0]==(2 if fun==4 else 3) and fields()[4]==oem.mem_read(APP+0x12a,1)[0]==raw and entered==[0x442d0])
  if fun==5:check(f'original standby off flag {raw}',fields()[5]==oem.mem_read(APP+0x131,1)[0]==(raw==0))
  check(f'request grants no MCU status {fun}:{raw}',fields()[1]==8)
call('Entry');call('Begin')
for p in (b'',b'\xe0',b'\xe0\x01',b'\xe0\x01\x12',b'\xe0\x00\x14',b'\xe0\x02\x14\0',b'\xe0\x06\x14\0\0\0\0\0',b'\xe0\x01\x04',b'\xe0\x03\x05\0\0'):
 before=snapshot();check('malformed packet '+p.hex(),receive(p,1 if len(p)>2 and p[2] in (4,5) else 0)==3 and snapshot()==before)
before=snapshot();check('unauthenticated request immutable',receive(b'\xe0\x02\x04\x60',1,0)==8 and snapshot()==before)
check('standby shutdown not inferred',receive(b'\xe0\x01\x11')==2 and snapshot()==before)
check('power request accepted only as intent',receive(b'\xe0\x02\x04\x60',1)==1)
check('shutdown phase invalidates all observations',receive(b'\xe0\x01\x11')==1 and fields()[0]==4 and fields()[1]==0)
before=snapshot();check('shutdown terminal until disconnect',receive(b'\xe0\x02\x12\x01')==2 and snapshot()==before)
call('Disconnect');check('disconnect clears status preserving epoch',fields()[:4]==(0,0,1,0xffffffff))
check('new lifecycle epoch',call('Begin')==1 and fields()[2]==2)
def core_fields():return struct.unpack('<10I',cpu.mem_read(call('CoreLife'),40))
def core_receive(p,now=200):
 cpu.mem_write(symbols['packet'],p);return call('CoreReceive',len(p),now)
call('CoreReset');call('CoreTick',100)
check('core detached until exact bootstrap handoff',core_fields()[0]==0 and call('CoreGates')==0)
call('CoreHandoff');check('handoff itself cannot grant readiness',call('CoreGates')==0)
call('CoreTick',103);check('handoff begins lifecycle on worker tick',core_fields()[:3]==(1,0,1))
check('post-bootstrap ACC reaches lifecycle',core_receive(b'\xe0\x02\x12\x42')==1 and core_fields()[3]==0x42)
check('full power status reaches lifecycle and radio authority',core_receive(b'\xe0\x05\x14\x71\x11\x22\x33')==1 and call('CoreValid')!=0)
before=bytes(cpu.mem_read(call('CoreLife'),48));valid=call('CoreValid')
check('short power cannot mutate lifecycle or authority',core_receive(b'\xe0\x02\x14\x71')==0 and bytes(cpu.mem_read(call('CoreLife'),48))==before and call('CoreValid')==valid)
check('short off cannot revoke authority',core_receive(b'\xe0\x02\x15\x71')==0 and bytes(cpu.mem_read(call('CoreLife'),48))==before and call('CoreValid')==valid)
check('full off revokes source authority immediately',core_receive(b'\xe0\x05\x15\x71\x11\x22\x33')==1 and call('CoreValid')==0)
call('CoreTick',3201);check('independent lifecycle observation expiry',core_fields()[1]==0)
cpu.mem_write(symbols['packet'],b'\xe0\x02\x04\x60')
check('core app authentication required',call('CoreApp',4,0,3202)==8 and core_fields()[0]==1)
check('core app request changes intent only',call('CoreApp',4,1,3202)==1 and core_fields()[0]==2 and call('CoreGates')==0 and call('CoreValid')==0)
check('core shutdown intent clears gates',core_receive(b'\xe0\x01\x11',3203)==1 and core_fields()[0]==4 and call('CoreGates')==0)
call('CoreDisconnect');check('core disconnect preserves lifecycle epoch',core_fields()[:4]==(0,0,1,0xffffffff))
call('CoreHandoff');call('CoreTick',103);check('core reconnect advances lifecycle epoch',core_fields()[:3]==(1,0,2))
report={'passed':True,'compiledARM':True,'caseCount':len(cases),'cases':cases,
 'scope':'Original StandBy power/ACC observation and power-request branch parity; bounded parsing and disconnect semantics. Later initialization, shutdown actions and hardware arbitration are not tested.',
 'originalSHA256':hashlib.sha256(original.read_bytes()).hexdigest(),
 'productionCoreSHA256':hashlib.sha256((HERE/'runtime/core.c').read_bytes()).hexdigest(),
 'productionLifecycleSHA256':hashlib.sha256((HERE/'runtime/lifecycle.c').read_bytes()).hexdigest(),
 'productionLifecycleHeaderSHA256':hashlib.sha256((HERE/'runtime/lifecycle.h').read_bytes()).hexdigest(),
 'physicalHardwareTested':False,'completeInitializationTested':False,'hardwareActionsEnabled':False}
out=HERE.parent/'GMarket-replacement-v1-candidate';(out/'lifecycle-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','compiledARM','caseCount','scope')},indent=2))
