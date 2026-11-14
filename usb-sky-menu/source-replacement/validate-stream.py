"""Execute production ARM assembly and original MIM_Read/PreClose branches.
Driver API boundaries are fixtures; this is not a physical/CE integration test.
"""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
import pefile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_PC,UC_ARM_REG_SP,UC_ARM_REG_LR
BUILD=HERE/'build/stream-tests';BUILD.mkdir(parents=True,exist_ok=True)
(BUILD/'harness.c').write_text('''#include "../../runtime/core.c"
GM_CORE core;GM_U8 input[4096];GM_U32 observed;
void Entry(void){gm_reset(&core,123);}
void Reset(void){gm_reset(&core,123);}
GM_U32 Ingest(GM_U32 n){return gm_ingest(&core,input,n,100,&observed);}
GM_U32 Byte(GM_U32 b){return gm_stream_byte(&core.stream,b);}
void Disconnect(void){gm_disconnected(&core,100);}
GM_U32 Stream(void){return (GM_U32)&core.stream;}
GM_U32 StateSize(void){return sizeof core.state;}
void Pending(void){GM_COMMAND q={GM_MAGIC,GM_VERSION,sizeof q,123,1,GM_VOLUME,12,0};gm_submitted(&core,&q,GM_SUBMITTED,99);q.sequence=2;gm_enqueue(&core,&q,sizeof q);}
GM_U32 History(GM_U32 i){return core.history[i].result;}
GM_U32 Queued(void){return core.count;}
GM_U32 Highest(void){return core.highest_sequence;}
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
def call(name,*args):
 for reg,arg in zip(regs,args):cpu.reg_write(reg,arg&0xffffffff)
 cpu.reg_write(UC_ARM_REG_SP,0x71ef00);cpu.reg_write(UC_ARM_REG_LR,0x8fff0)
 cpu.emu_start(symbols[name],0x8fff0,count=200000);return cpu.reg_read(UC_ARM_REG_R0)
def ingest(p):
 if p:cpu.mem_write(symbols['input'],p)
 return call('Ingest',len(p))
def obs():return struct.unpack('<I',cpu.mem_read(symbols['observed'],4))[0]
def fields():return struct.unpack('<4I',cpu.mem_read(call('Stream')+260,16))
def state():return struct.unpack('<'+str(call('StateSize')//4)+'I',cpu.mem_read(symbols['core'],call('StateSize')))
cases=[]
def check(name,condition):
 if not condition:raise AssertionError(name)
 cases.append({'name':name,'passed':True})
for length in (1,2,13,16,127,254,255):
 p=bytes([0x90,length,0x59])+bytes((i%256 for i in range(length-1)))
 for split in range(1,len(p)):
  call('Reset');check(f'incomplete {length}:{split}',ingest(p[:split])==0 and fields()[0]==split and fields()[3]==0 and obs()==0)
  check(f'complete {length}:{split}',ingest(p[split:])==0 and fields()[0]==0 and fields()[3]==1 and bytes(cpu.mem_read(call('Stream'),len(p)))==p)
call('Reset');check('empty read has no effect',ingest(b'')==0 and fields()==(0,0,0,0))
volume=bytes([0xd0,2,0xb1,23]);mute=bytes([0xd0,2,0xb2,1])
call('Reset');check('one-byte header waits',ingest(volume[:1])==0 and state()[5]==0)
check('split status decodes once at completion',ingest(volume[1:])==0 and obs()==1 and state()[10]==23)
check('coalesced packets delivered in order',ingest(mute+volume)==0 and obs()==2 and fields()[3]==3 and state()[11]==0)
call('Pending');call('Disconnect')
check('disconnect invalidates observations and cancels unsent',state()[5]==0 and state()[7:16]==(-1&0xffffffff,)*9 and call('History',0)==7 and call('History',1)==9 and call('Queued')==0)
check('disconnect preserves anti-replay counter',call('Highest')==2)
for bad in (bytes([0xe0,0]),bytes([0xd0,0,0xb1,23])):
 call('Reset');ingest(volume);call('Pending');check('bad stream closes state '+bad.hex(),ingest(bad)==3 and state()[5]==0 and fields()[2]==1 and call('Queued')==0)
 check('fault cannot silently resynchronize '+bad.hex(),ingest(volume)==3 and state()[5]==0)
 call('Disconnect');check('explicit reconnect reset can accept new packet',ingest(volume)==0 and obs()==1 and state()[10]==23)
call('Reset');before=fields();check('oversized feed rejected before reading input',call('Ingest',4097)==3 and fields()==before)
# Execute original stream-driver code with exact instance layout from MIM_Read.
driver=ROOT/'analysis/firmware/os-extracted/fs/Windows/omap2430_micommgr_cdp.dll'
pe=pefile.PE(str(driver));base=pe.OPTIONAL_HEADER.ImageBase;image=pe.get_memory_mapped_image()
oem=Uc(UC_ARCH_ARM,UC_MODE_ARM);oem.mem_map(base,(len(image)+4095)&~4095);oem.mem_write(base,image);oem.mem_map(0x700000,0x20000)
HANDLE=0x700000;INSTANCE=0x700100;DEVICE=0x701000;DATA=0x710000;OUTPUT=0x711000
events=[];waits=[]
def put(address,v):oem.mem_write(address,struct.pack('<I',v))
def value(address):return struct.unpack('<I',oem.mem_read(address,4))[0]
def hook(u,address,size,unused):
 if address==0xc0937d28:
  dst=u.reg_read(UC_ARM_REG_R0);src=u.reg_read(UC_ARM_REG_R1);n=u.reg_read(UC_ARM_REG_R2)
  u.mem_write(dst,bytes(u.mem_read(src,n)));u.reg_write(UC_ARM_REG_R0,dst)
 elif address in (0xc0937a10,0xc09379f0,0xc0937a90):pass # locks and diagnostics
 elif address==0xc09379e0:events.append((u.reg_read(UC_ARM_REG_R0),u.reg_read(UC_ARM_REG_R1)));u.reg_write(UC_ARM_REG_R0,1)
 elif address==0xc0937a60:
  waits.append(u.reg_read(UC_ARM_REG_R1));put(DEVICE+0x17c,1);u.reg_write(UC_ARM_REG_R0,0)
 elif address==0xc0937af0:pass # SetLastError
 else:return
 u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
oem.hook_add(UC_HOOK_CODE,hook)
def oemcall(address,*args):
 for r,a in zip(regs,args):oem.reg_write(r,a)
 oem.reg_write(UC_ARM_REG_SP,0x71ef00);oem.reg_write(UC_ARM_REG_LR,0x71fff0)
 oem.emu_start(address,0x71fff0,count=100000);return oem.reg_read(UC_ARM_REG_R0)
def setup(p):
 oem.mem_write(HANDLE,bytes(1024));oem.mem_write(DEVICE,bytes(1024));events.clear();waits.clear()
 put(HANDLE,INSTANCE);put(HANDLE+4,0xc0000000);put(INSTANCE,DEVICE);put(INSTANCE+4,1)
 put(DEVICE+0x18c,1);put(DEVICE+0x170,1);put(DEVICE+0x1e0,1)
 put(DEVICE+0x98,77);put(DEVICE+0x50,78);put(HANDLE+0x10,79)
 put(DEVICE+0x160,1);put(DEVICE+0x164,0);put(DEVICE+0xa8,DATA)
 put(0xc09390d4,0);oem.mem_write(DATA,p)
for length in (1,2,13,16,127,254,255):
 p=bytes([0x90,length,0x59])+bytes((i%256 for i in range(length-1)))
 for chunk in (1,2,3,4,16,128,256,257):
  setup(p);call('Reset');combined=b''
  while value(DEVICE+0x164)==0:
   n=oemcall(0xc0932e6c,HANDLE,OUTPUT,chunk)
   check(f'driver bounded read {length}:{chunk}:{len(combined)}',0<n<=chunk and n<=len(p)-len(combined))
   data=bytes(oem.mem_read(OUTPUT,n));combined+=data
   check(f'production accepts actual OEM fragment {length}:{chunk}:{len(combined)}',ingest(data)==0)
  check(f'OEM split parity {length}:{chunk}',combined==p and fields()[3]==1 and fields()[0]==0 and value(0xc09390d4)==0)
setup(volume);put(DEVICE+0x160,0)
check('empty queue cancellation branch terminates',oemcall(0xc0932e6c,HANDLE,OUTPUT,257)==0xffffffff and waits==[0xffffffff])
setup(volume);oemcall(0xc0932a7c,HANDLE)
check('PreClose clears ownership and signals receive',value(DEVICE+0x18c)==0 and value(DEVICE+0x17c)==1 and (77,3) in events)
check('Read after PreClose rejects detached channel',oemcall(0xc0932e6c,HANDLE,OUTPUT,257)==0xffffffff)
report={'passed':True,'compiledARM':True,'caseCount':len(cases),'cases':cases,
 'scope':'Production stream assembly/disconnect and original MIM_Read/PreClose ARM branches; memory, wait, locks and event API boundaries simulated',
 'originalDriverSHA256':hashlib.sha256(driver.read_bytes()).hexdigest(),
 'productionStreamSHA256':hashlib.sha256((HERE/'runtime/stream.c').read_bytes()).hexdigest(),
 'productionCoreSHA256':hashlib.sha256((HERE/'runtime/core.c').read_bytes()).hexdigest(),
 'physicalHardwareTested':False,'nativeCETransportTested':False}
(HERE.parent/'GMarket-replacement-v1-candidate/stream-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','compiledARM','caseCount','scope')},indent=2))
