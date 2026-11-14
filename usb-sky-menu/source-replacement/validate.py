"""Execute production ARM core with Unicorn; no reimplementation of its logic."""
from pathlib import Path
import json,struct,subprocess,sys,hashlib
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3
BUILD=HERE/'build/tests';BUILD.mkdir(parents=True,exist_ok=True)
source='''#include "../../runtime/core.c"
GM_CORE core;GM_COMMAND command,popped;GM_U8 packet[257];GM_U32 length;
void Entry(void) {gm_reset(&core,123);}
void Reset(void) {gm_reset(&core,123);}
GM_U32 Enqueue(GM_U32 n) {return gm_enqueue(&core,&command,n);}
GM_U32 Pop(void) {return gm_pop(&core,&popped);}
GM_U32 Encode(void) {return gm_encode(&core,&command,packet,&length);}
GM_U32 Receive(GM_U32 n,GM_U32 now) {return gm_receive(&core,packet,n,now);}
void Submitted(GM_U32 result,GM_U32 now) {gm_submitted(&core,&command,result,now);}
void Tick(GM_U32 now) {gm_tick(&core,now);}
GM_U32 Size(void) {return sizeof(core);}
GM_U32 StateSize(void) {return sizeof(core.state);}
void Enable(void) {core.state.hardware_ready=core.state.initialization_ready=1;}
'''
(BUILD/'harness.c').write_text(source)
(BUILD/'layout.ld').write_text('ENTRY(Entry)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
def run(args):
    result=subprocess.run(args,capture_output=True,text=True)
    if result.returncode:raise RuntimeError(result.stdout+result.stderr)
run([str(zig),'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O0','-ffreestanding','-fno-builtin','-c',str(BUILD/'harness.c'),'-o',str(BUILD/'harness.o')])
run([str(zig),'build-exe',str(BUILD/'harness.o'),'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',str(BUILD/'layout.ld'),'-fentry=Entry','-femit-bin='+str(BUILD/'harness.elf')])
with (BUILD/'harness.elf').open('rb') as f:
    elf=ELFFile(f);sections=[(s['sh_addr'],s.data()) for s in elf.iter_sections() if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS']
    symbols={s.name:s['st_value'] for s in elf.get_section_by_name('.symtab').iter_symbols()}
cpu=Uc(UC_ARCH_ARM,UC_MODE_ARM);cpu.mem_map(0x10000,0x80000);cpu.mem_map(0x700000,0x20000)
for a,data in sections:cpu.mem_write(a,data)
def call(name,*args):
    for reg,arg in zip((UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3),args):cpu.reg_write(reg,arg&0xffffffff)
    cpu.reg_write(UC_ARM_REG_SP,0x71fff0);cpu.reg_write(UC_ARM_REG_LR,0x8fff0)
    cpu.emu_start(symbols[name],0x8fff0,count=200000)
    return cpu.reg_read(UC_ARM_REG_R0)
def write(name,data):cpu.mem_write(symbols[name],data)
def read(name,n,offset=0):return bytes(cpu.mem_read(symbols[name]+offset,n))
def command(seq=1,op=1,arg=0,**kwargs):
    fields=[0x47524d31,1,32,123,seq,op,arg&0xffffffff,0]
    for field,value in kwargs.items():fields[int(field)]=value
    write('command',struct.pack('<8I',*fields))
def state():return struct.unpack('<'+str(call('StateSize')//4)+'I',read('core',call('StateSize')))
cases=[]
def check(name,condition):
    if not condition:raise AssertionError(name)
    cases.append({'name':name,'passed':True})
call('Entry');core_size=call('Size');state_size=call('StateSize')
check('no initialized hardware or invented state',state()[5]==0 and state()[21:23]==(0,0))
for length in (0,1,4,31,33,0xffffffff):
    command();before=read('core',core_size)
    check(f'reject command length {length}',call('Enqueue',length)==3 and read('core',core_size)==before)
for field,value in ((0,0),(1,2),(2,31),(3,0),(3,124),(4,0),(5,99),(7,1)):
    command(**{str(field):value});before=read('core',core_size)
    check(f'reject invalid command field {field}:{value}',call('Enqueue',32)==3 and read('core',core_size)==before)
for op,arg in ((2,0),(2,9),(3,0),(3,2),(4,0),(5,-1),(5,64),(6,2),(7,-1)):
    command(op=op,arg=arg);check(f'reject invalid operation argument {op}:{arg}',call('Enqueue',32)==3)
call('Reset')
for seq in range(1,17):command(seq);check(f'queue slot {seq}',call('Enqueue',32)==1)
command(17);check('queue full rejects without advancing replay counter',call('Enqueue',32)==4)
check('FIFO pop',call('Pop')==1 and struct.unpack('<8I',read('popped',32))[4]==1)
check('retry rejected queue admission is allowed with same sequence',call('Enqueue',32)==1)
check('duplicate accepted request rejected',call('Enqueue',32)==8)
for seq in range(2,18):check(f'FIFO preserved {seq}',call('Pop')==1 and struct.unpack('<8I',read('popped',32))[4]==seq)
check('empty queue',call('Pop')==0)
call('Reset');command(op=5,arg=12)
check('hardware readiness required',call('Encode')==2)
call('Enable')
for op,arg,expected in ((5,12,bytes([0xd0,3,0xa1,12,1])),(2,1,bytes([0x71,1,1])),(2,2,bytes([0x81,1,1])),(2,4,bytes([0xad,2,1,0]))):
    command(op=op,arg=arg);check(f'recovered serializer {op}:{arg}',call('Encode')==0 and read('packet',len(expected))==expected)
command(op=2,arg=8);check('unrecovered source is unavailable',call('Encode')==2)
command(op=3,arg=1);check('seek rejects unknown source state',call('Encode')==2)
def receive(data,now=100):write('packet',data);return call('Receive',len(data),now)
radio=bytes([0x81,16,0x59,0x81,24,0,0])+bytes(11)
check('radio decoded from exact bounded status',receive(radio)==1 and state()[8:10]==(0x81,9230))
check('radio packet alone does not invent source',state()[5]&16==0)
check('source comes from separate system event',receive(bytes([0xe0,5,0x14,0x71,0,0,0]))==1 and state()[7]==2)
command(op=3,arg=1);check('seek up uses observed radio band',call('Encode')==0 and read('packet',3)==bytes([0x81,1,0x27]))
command(op=4,arg=-1);check('tune down has zero payload',call('Encode')==0 and read('packet',4)==bytes([0x81,2,0x25,0]))
for data in (bytes([0xe0,2,0x14,0x71]),b'',b'\xd0',b'\xd0\x02',bytes([0xd0,0,0]),bytes([0xd0,2,0xb2,0x80]),radio[:-1],radio+bytes(1),bytes([0xe0,2,0x14,0x55])):
    before=read('core',state_size);check('invalid packet leaves snapshot byte identical '+data.hex(),receive(data)==0 and read('core',state_size)==before)
badbasic=bytes([0xd0,13,0x59,12,0x80])+bytes(10)
before=read('core',state_size);check('bad mute in basic status cannot partially change volume',receive(badbasic)==0 and read('core',state_size)==before)
check('fresh volume observed',receive(bytes([0xd0,2,0xb1,23]),150)==1 and state()[10]==23)
command(op=5,arg=23);call('Submitted',5,200)
receive(bytes([0xd0,2,0xb1,23]),250)
check('matching status is not command acknowledgement',state()[25]==5)
call('Tick',2199);check('before timeout stays submitted',state()[25]==5)
call('Tick',2200);check('timeout becomes unknown without retry',state()[25]==7)
call('Tick',3301);check('stale hardware state invalidates source, radio and volume',state()[5]&(1|2|16|8)==0)
call('Reset');receive(bytes([0xd0,2,0xb1,12]),100);receive(bytes([0xd0,2,0xb2,1]),3090);call('Tick',3101)
check('fresh mute cannot keep stale volume alive',state()[5]&2==0 and state()[5]&4!=0)
call('Reset');receive(bytes([0xe0,5,0x14,0x71,0,0,0]),100)
check('authority before band remains unknown source',state()[5]&16==0)
receive(radio,200);check('radio arriving after authority establishes observed source',state()[5]&16!=0 and state()[7]==2)
call('Tick',3301);receive(bytes([0xe0,5,0x14,0x71,0,0,0]),3302)
check('new authority does not revive expired band',state()[5]&16==0)
for mask in (0,1,2,4,8,0x80000000,0xffffffff):
    check(f'activation requires nonzero complete evidence {mask}',call('gm_ready_to_activate',mask,mask,mask,mask)==(mask!=0))
    if mask:check(f'missing physical proof locks activation {mask}',call('gm_ready_to_activate',mask,mask,mask,0)==0)
report={'passed':True,'compiledARM':True,'cases':cases,'caseCount':len(cases),'physicalHardwareTested':False,
        'productionCoreSHA256':hashlib.sha256((HERE/'runtime/core.c').read_bytes()).hexdigest()}
out=HERE.parent/'GMarket-replacement-v1-candidate';out.mkdir(exist_ok=True)
(out/'arm-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({'passed':True,'compiledARM':True,'cases':len(cases)},indent=2))
