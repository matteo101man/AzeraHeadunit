"""Execute production transactional speech storage ARM against faulted file APIs."""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import *
B=HERE/'build/speech-store-tests';B.mkdir(parents=True,exist_ok=True)
(B/'harness.c').write_text(r'''
#include "../../runtime/speech-store.c"
typedef struct {char name[48];GM_U32 bytes;GM_U8 data[8192];} FILE;
FILE files[24];GM_U32 count,pos,active,writing,fault,closes,flushes,publishes,allocs;
GM_SPEECH_STORE state;GM_U8 input[8192],allocation[8192];void*out;GM_U32 outn;
char key[256]="/cache/DiskA/model.bin";
int same(const char*a,const char*b){while(*a&&*a==*b){a++;b++;}return *a==*b;}
void copyname(char*a,const char*b){while((*a++=*b++));}
GM_U32 Scan(void*c,const char*base,GM_U32*last,GM_U32*any){GM_U32 i,j,g;*last=*any=0;if(fault&1)return GM_REJECTED;for(i=0;i<count;i++){for(j=0;j<17&&files[i].name[j]==base[j];j++);if(j!=17)continue;g=0;for(j=17;j<25;j++)g=(g<<4)|(files[i].name[j]<='9'?files[i].name[j]-'0':files[i].name[j]-'A'+10);if(g>*any)*any=g;if(same(files[i].name+25,".bin")&&g>*last)*last=g;}return GM_OK;}
GM_U32 Open(void*c,const char*name,GM_U32 write,GM_U32*h){GM_U32 i;*h=0;if(active)return GM_BUSY;if((write&&(fault&2))||(!write&&(fault&64)))return GM_REJECTED;
 for(i=0;i<count;i++)if(same(files[i].name,name))break;
 if(write){if(i<count||count>=24)return GM_REJECTED;i=count++;copyname(files[i].name,name);files[i].bytes=0;}
 else if(i==count)return GM_REJECTED;
 if(!write&&(fault&2048)&&publishes&&same(name+25,".bin"))files[i].data[0]^=1;
 active=i+1;pos=0;writing=write;*h=active;return fault&16384?GM_REJECTED:GM_OK;}
GM_U32 Read(void*c,GM_U32 h,void*p,GM_U32 n,GM_U32*got){GM_U32 i;*got=0;if(fault&128)return GM_REJECTED;if(h!=active||writing)return GM_REJECTED;if(n>files[h-1].bytes-pos)n=files[h-1].bytes-pos;if((fault&256)&&n)n--;for(i=0;i<n;i++)((GM_U8*)p)[i]=files[h-1].data[pos+i];pos+=n;*got=n;return GM_OK;}
GM_U32 Write(void*c,GM_U32 h,const void*p,GM_U32 n,GM_U32*got){GM_U32 i;*got=0;if(fault&4)return GM_REJECTED;if(h!=active||!writing||n>8192-pos)return GM_REJECTED;if((fault&8)&&n)n--;for(i=0;i<n;i++)files[h-1].data[pos+i]=((const GM_U8*)p)[i];pos+=n;files[h-1].bytes=pos;*got=n;return GM_OK;}
GM_U32 Flush(void*c,GM_U32 h){flushes++;return fault&16?GM_REJECTED:GM_OK;}
GM_U32 Close(void*c,GM_U32 h){closes++;if(fault&32)return GM_REJECTED;active=0;return GM_OK;}
GM_U32 Publish(void*c,const char*a,const char*b){GM_U32 i,j;publishes++;if(fault&512)return GM_REJECTED;for(i=0;i<count;i++)if(same(files[i].name,a))break;for(j=0;j<count;j++)if(same(files[j].name,b))return GM_REJECTED;if(i==count)return GM_REJECTED;copyname(files[i].name,b);return fault&1024?GM_REJECTED:GM_OK;}
void*Allocate(GM_U32 n){allocs++;if(fault&4096||n>sizeof allocation)return 0;return allocation;}
GM_U32 Reserve(void*c,GM_U32 n){return fault&32768?GM_REJECTED:GM_OK;}
GM_SPEECH_STORE_API api={0,Scan,Reserve,Open,Read,Write,Flush,Close,Publish,Allocate};
void Restart(void){gm_speech_store_init(&state);gm_speech_store_begin(&state,&api);out=0;outn=0;active=0;}
void Entry(void){GM_U32 i;count=pos=active=writing=fault=closes=flushes=publishes=allocs=0;for(i=0;i<sizeof input;i++)input[i]=(i*17+9)&255;Restart();}
GM_U32 Save(GM_U32 n){return gm_speech_store_save(&state,key,input,n);}
GM_U32 Load(void){return gm_speech_store_load(&state,key,&out,&outn);}
GM_U32 Unknown(void){return state.unknown;}
GM_U32 Handle(void){return state.handle;}
GM_U32 Generation(void){return state.generation;}
void Fault(GM_U32 n){fault=n;}
void ForgetRead(void){out=0;outn=0;}
void Corrupt(GM_U32 index,GM_U32 offset){files[index].data[offset]^=1;}
void Truncate(GM_U32 index){files[index].bytes--;}
void Extend(GM_U32 index){files[index].data[files[index].bytes++]=1;}
''')
(B/'layout.ld').write_text('ENTRY(Entry)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
def run(args):
 r=subprocess.run(args,capture_output=True,text=True);assert r.returncode==0,r.stdout+r.stderr
common=[str(zig),'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O0','-fshort-wchar','-ffreestanding','-fno-builtin']
run(common+['-c',str(B/'harness.c'),'-o',str(B/'harness.o')])
run(common+['-c',str(HERE/'runtime/speech-store-ce.c'),'-o',str(B/'ce.o')])
run([str(zig),'build-exe',str(B/'harness.o'),'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',str(B/'layout.ld'),'-fentry=Entry','-femit-bin='+str(B/'harness.elf')])
with (B/'harness.elf').open('rb') as f:
 e=ELFFile(f);sections=[(s['sh_addr'],s.data()) for s in e.iter_sections() if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS'];symbols={s.name:s['st_value'] for s in e.get_section_by_name('.symtab').iter_symbols()}
cpu=Uc(UC_ARCH_ARM,UC_MODE_ARM);cpu.mem_map(0x10000,0x100000);cpu.mem_map(0x700000,0x20000)
for a,d in sections:cpu.mem_write(a,d)
regs=(UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)
def call(name,*args):
 for reg,arg in zip(regs,args):cpu.reg_write(reg,arg&0xffffffff)
 cpu.reg_write(UC_ARM_REG_SP,0x71fff0);cpu.reg_write(UC_ARM_REG_LR,0x10fff0);cpu.emu_start(symbols[name],0x10fff0,count=12000000)
 assert cpu.reg_read(UC_ARM_REG_PC)==0x10fff0,name
 return cpu.reg_read(UC_ARM_REG_R0)
def value(name):return struct.unpack('<I',cpu.mem_read(symbols[name],4))[0]
def data(name,n):return bytes(cpu.mem_read(symbols[name],n))
cases=[]
def check(name,ok):
 assert ok,name;cases.append(name)
for n in (1,4,4096,5000):
 call('Entry');check('absent record '+str(n),call('Load')==2 and value('out')==0 and value('outn')==0)
 check('stage flush verify publish '+str(n),call('Save',n)==0 and value('flushes')==1 and value('publishes')==1 and value('count')==1 and call('Handle')==0)
 check('load exact bytes '+str(n),call('Load')==0 and value('outn')==n and data('allocation',n)==data('input',n))
 check('never overwrite caller pointer '+str(n),call('Load')==3)
 call('Restart');check('restart recovers latest '+str(n),call('Load')==0 and value('outn')==n)
 check('immutable second generation '+str(n),call('Save',n+1)==0 and value('count')==2 and call('Generation')==2)
 call('Restart');check('restart latest revision '+str(n),call('Load')==0 and value('outn')==n+1)
for fault in (1,2,4,8,16,64,128,256,32,512,1024,2048):
 call('Entry');call('Fault',fault);result=call('Save',4)
 uncertain=fault in (32,512,1024,2048)
 check('save fault classified '+str(fault),result==(7 if uncertain else 8) and call('Unknown')==uncertain)
 if fault in (4,8,16):check('failed staging never published '+str(fault),value('count')==1 and value('publishes')==0 and call('Handle')==0)
 if fault==32:check('close failure retains handle',call('Handle')!=0)
 call('Fault',0)
 if uncertain:check('unknown forbids retry '+str(fault),call('Save',4)==7 and call('Load')==7)
 else:
  before=value('count');check('known failed stage gets new generation '+str(fault),call('Save',4)==0 and value('count')==before+1)
for fault in (4,8,16):
 call('Entry');call('Save',4);call('Fault',fault);check('old generation retained on write failure '+str(fault),call('Save',8)==8)
 call('Fault',0);call('Restart');check('unpublished staging ignored '+str(fault),call('Load')==0 and value('outn')==4)
 check('skip incomplete generation '+str(fault),call('Save',8)==0 and call('Generation')==3)
for offset in (0,4,8,12,16,20,24,45,49):
 call('Entry');call('Save',4);call('Corrupt',0,offset);call('Restart')
 check('corrupt committed record refused '+str(offset),call('Load')==8)
 check('corrupt original is never extended '+str(offset),call('Save',4)==8 and value('count')==1)
for mutation in ('Truncate','Extend'):
 call('Entry');call('Save',4);call(mutation,0);call('Restart');check('length mismatch refused '+mutation,call('Load')==8)
call('Entry');call('Save',4);call('Save',8);call('Corrupt',1,0);call('Restart');check('no silent rollback from corrupt latest',call('Load')==8)
for fault in (1,64,128,256,32,4096):
 call('Entry');call('Save',4);call('Fault',fault);check('load fault '+str(fault),call('Load')==(7 if fault==32 else 8))
 check('load failure does not leak open handle '+str(fault),bool(call('Handle'))==(fault==32))
call('Entry');check('bound rejects without IO',call('Save',0)==3 and call('Save',0xffffffff)==3 and value('count')==0)
call('Entry');call('Fault',16384);check('failed open returning a handle is unknown',call('Save',4)==7 and call('Handle')!=0 and call('Unknown')==1)
call('Fault',0);check('ambiguous open handle cannot be retried',call('Save',4)==7 and call('Load')==7)
call('Entry');call('Fault',32768);check('storage budget refuses before create',call('Save',4)==8 and value('count')==0 and value('publishes')==0 and not call('Unknown'))
call('Entry');cpu.mem_write(symbols['key'],b'/'+b'x'*254+b'\0');check('maximum key accepted',call('Save',4)==0)
call('Entry');cpu.mem_write(symbols['key'],b'x\0');check('relative key refused',call('Save',4)==3 and value('count')==0)
report={'passed':True,'compiledARM':True,'compiledCEBinding':True,'caseCount':len(cases),'cases':cases,
 'scope':'Production ARM record format and persistence state machine with fixture file boundaries. CE binding compiled only; native IO, power-loss durability, real engine callbacks and physical readiness remain unverified.',
 'sourceFilesSHA256':{n:hashlib.sha256((HERE/n).read_bytes()).hexdigest() for n in ('runtime/speech-store.c','runtime/speech-store.h','runtime/speech-store-ce.c','runtime/speech-services.h','runtime/speech-engine.h','runtime/speech-assets.h','runtime/protocol.h','validate-speech-store.py')},
 'controllerIntegrated':False,'nativeStorageTested':False,'physicalHardwareTested':False}
(HERE.parent/'GMarket-replacement-v1-candidate/speech-store-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','caseCount','scope')},indent=2))
