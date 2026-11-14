"""Original static VDE resource ABI and maintained bounded callback owner."""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1];sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import *
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
names=('runtime/speech-vde.c','runtime/speech-vde.h','runtime/protocol.h','validate-speech-vde.py')
hashes={n:digest(HERE/n) for n in names};B=HERE/'build/speech-vde-tests';B.mkdir(parents=True,exist_ok=True)
(B/'harness.c').write_text(r'''
#include "../../runtime/speech-vde.c"
GM_SPEECH_VDE owner;GM_SPEECH_VDE_COMMAND saved;
GM_U32 calls,fault,result,length,kind;const char*out;char text[513],slot[513];const char*slots[12];
GM_U32 Sink(void*c,const GM_SPEECH_VDE_COMMAND*r){calls++;saved=*r;if(fault==2)gm_speech_vde_revoke(&owner);if(fault==3)gm_vde_command(&owner,"again",0);return fault==1?GM_UNKNOWN:GM_OK;}
void Entry(void){GM_U32 i;gm_speech_vde_init(&owner);calls=fault=0;for(i=0;i<513;i++)text[i]=slot[i]='x';text[511]=slot[511]=0;for(i=0;i<12;i++)slots[i]=0;}
GM_U32 Bind(GM_U32 epoch,GM_U32 missing){GM_SPEECH_VDE_API a={0,missing?0:Sink};return gm_speech_vde_bind(&owner,&a,epoch);}
GM_U32 Path(GM_U32 which,GM_U32 id,GM_U32 nullout){out=(const char*)0xdeadbeef;length=123;kind=456;return which==0?gm_vde_context(&owner,id,nullout?0:&out,&length,&kind):which==1?gm_vde_pronunciation(&owner,id,nullout?0:&out,&length,&kind):gm_vde_address(&owner,id,nullout?0:&out);}
GM_U32 Command(GM_U32 mode,GM_U32 count){GM_U32 i;for(i=0;i<12;i++)slots[i]=i<count?slot:0;return gm_vde_command(&owner,mode==1?0:text,mode==2?0:slots);}
void Size(GM_U32 n){GM_U32 i;for(i=0;i<513;i++)text[i]='x';if(n<513)text[n]=0;}
void Mutate(void){text[0]='y';slot[0]='z';}void LongSlot(void){slot[511]='x';slot[512]=0;}
void Fault(GM_U32 n){fault=n;}void Wrap(void){owner.sequence=0xffffffffu;}
void Retire(void){gm_speech_vde_revoke(&owner);}
GM_U32 List(void){return gm_vde_list(&owner,0,0,0,(const char*)0xdeadbeef,0);}
GM_U32 Get(GM_U32 n){switch(n){case 0:return calls;case 1:return owner.failed;case 2:return owner.error;case 3:return owner.sequence;case 4:return (GM_U32)out;case 5:return length;case 6:return kind;case 7:return saved.count;case 8:return saved.mask;case 9:return saved.epoch;case 10:return saved.sequence;case 11:return owner.armed;case 12:return owner.table[0];case 13:return owner.table[1]==(GM_U32)&owner;case 14:return (GM_U32)saved.command;case 15:return (GM_U32)saved.slots[0];}return 0;}
''')
(B/'layout.ld').write_text('ENTRY(Entry)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
for args in ([str(zig),'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O0','-fshort-wchar','-ffreestanding','-fno-builtin','-c',str(B/'harness.c'),'-o',str(B/'harness.o')],
 [str(zig),'build-exe',str(B/'harness.o'),'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',str(B/'layout.ld'),'-fentry=Entry','-femit-bin='+str(B/'harness.elf')]):
 r=subprocess.run(args,capture_output=True,text=True);assert r.returncode==0,r.stdout+r.stderr
with (B/'harness.elf').open('rb') as f:
 elf=ELFFile(f);sections=[(s['sh_addr'],s.data()) for s in elf.iter_sections() if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS'];symbols={s.name:s['st_value'] for s in elf.get_section_by_name('.symtab').iter_symbols()}
cpu=Uc(UC_ARCH_ARM,UC_MODE_ARM);cpu.mem_map(0x10000,0x80000);cpu.mem_map(0x700000,0x20000)
for a,b in sections:cpu.mem_write(a,b)
regs=(UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)
def call(name,*args):
 for r,a in zip(regs,args):cpu.reg_write(r,a&0xffffffff)
 cpu.reg_write(UC_ARM_REG_SP,0x71fff0);cpu.reg_write(UC_ARM_REG_LR,0x8fff0);cpu.emu_start(symbols[name],0x8fff0,count=1000000)
 assert cpu.reg_read(UC_ARM_REG_PC)==0x8fff0,name
 return cpu.reg_read(UC_ARM_REG_R0)
def string(u,a):return bytes(u.mem_read(a,512)).split(b'\0')[0].decode()
cases=[]
def check(name,v):assert v,name;cases.append(name)
def setup():call('Entry');assert call('Bind',7,0)==0
voice=ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/HGAVoiceHandler.exe'
pe=pefile.PE(str(voice));im=pe.get_memory_mapped_image();base=pe.OPTIONAL_HEADER.ImageBase
original=Uc(UC_ARCH_ARM,UC_MODE_ARM);original.mem_map(base,(len(im)+4095)&~4095);original.mem_write(base,im);original.mem_map(0x700000,0x20000)
original_cases=[]
for identifier in (98,99):
 original.mem_write(0x701000,struct.pack('<III',0xdeadbeef,123,456));original.reg_write(UC_ARM_REG_R0,0xdeadbeef);original.reg_write(UC_ARM_REG_R1,identifier)
 original.reg_write(UC_ARM_REG_R2,0x701000);original.reg_write(UC_ARM_REG_R3,0x701004);original.reg_write(UC_ARM_REG_SP,0x71fff0);original.mem_write(0x71fff0,struct.pack('<I',0x701008));original.reg_write(UC_ARM_REG_LR,0x71ffe0)
 original.emu_start(0x486c8,0x71ffe0,count=10000);assert original.reg_read(UC_ARM_REG_PC)==0x71ffe0
 ptr,length,kind=struct.unpack('<III',original.mem_read(0x701000,12));path=string(original,ptr)
 setup();check(f'factory resource {identifier}',call('Path',0,identifier,0)==original.reg_read(UC_ARM_REG_R0)==0 and string(cpu,call('Get',4))==path and call('Get',5)==length==123 and call('Get',6)==kind==456)
 original_cases.append({'id':identifier,'path':path,'lengthUnchanged':length,'kindUnchanged':kind})
call('Entry');check('missing sink',call('Bind',7,1)==2);check('zero epoch',call('Bind',0,0)==3)
setup();check('table ABI',call('Get',12)==28 and call('Get',13)==1);check('double bind',call('Bind',8,0)==4)
call('Entry');check('early callback refused',call('Path',0,99,0)!=0);check('failed owner cannot bind',call('Bind',7,0)==4)
for which in range(3):
 for identifier in (0,9,10,97,100,10000,99001,99999,100000,399999,400000,0xffffffff):
  setup();check(f'excluded resource {which}/{identifier}',call('Path',which,identifier,0)!=0 and call('Get',4)==0 and call('Get',0)==0)
 setup();check(f'null output {which}',call('Path',which,99,1)!=0 and call('Get',1)==1)
setup();check('excluded list ignores borrowed text',call('List')!=0 and call('Get',0)==0)
for count in (0,1,9,10):
 setup();check(f'owned vector {count}',call('Command',0,count)==0 and call('Get',0)==1 and call('Get',7)==count and call('Get',8)==(1<<count)-1 and call('Get',9)==7 and call('Get',10)==1)
 check(f'command copied {count}',string(cpu,call('Get',14))=='x'*511)
 if count:check(f'slot copied {count}',string(cpu,call('Get',15))=='x'*511)
 check(f'order {count}',call('Command',2,0)==0 and call('Get',3)==2 and call('Get',7)==0)
setup();check('vector overflow refused',call('Command',0,11)!=0 and call('Get',0)==0 and call('Get',1)==1)
setup();call('LongSlot');check('slot overflow refused',call('Command',0,1)!=0 and call('Get',0)==0)
setup();check('copy setup',call('Command',0,1)==0);call('Mutate');check('borrowed memory independent',string(cpu,call('Get',14))=='x'*511 and string(cpu,call('Get',15))=='x'*511)
setup();check('null command',call('Command',1,0)!=0 and call('Get',0)==0)
for size in (0,1,510,511,512):
 setup();call('Size',size);check(f'command length {size}',(call('Command',2,0)==0)==(size<512) and call('Get',0)==int(size<512))
for fault in (1,2,3):
 setup();call('Fault',fault);check(f'provider fault {fault}',call('Command',2,0)!=0 and call('Get',0)==1 and call('Get',1)==1)
 check(f'provider never replayed {fault}',call('Command',2,0)!=0 and call('Get',0)==1)
setup();call('Wrap');check('sequence wrap',call('Command',2,0)!=0 and call('Get',0)==0)
setup();call('Retire');check('retired command',call('Command',2,0)!=0 and call('Get',0)==0)
setup();call('Retire');check('retired resource',call('Path',0,99,0)!=0 and call('Get',4)==0)
assert all(digest(HERE/n)==v for n,v in hashes.items())
report={'passed':True,'compiledARM':True,'caseCount':len(cases),'cases':cases,'originalResourceCases':original_cases,'originalVoiceHandlerSHA256':digest(voice),
 'sourceFilesSHA256':hashes,'producerSHA256':digest(Path(__file__)),'speechEngineInitialized':False,'controllerIntegrated':False,'physicalHardwareTested':False,
 'scope':'Actual factory ARM static-resource callback for IDs 98/99; maintained 28-byte table, navigation resource refusal, bounded copied command vectors, required synchronous provider, retirement/reentrancy/fault guards. Command interpretation, SDK invocation, worker threading and physical voice behavior remain pending.'}
(HERE.parent/'GMarket-replacement-v1-candidate/speech-vde-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:report[k] for k in ('passed','caseCount','scope')},indent=2))
