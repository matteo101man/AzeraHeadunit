"""Compiled engine lifecycle and original ARM creation-call comparison.
Engine, file, allocator and OS boundaries are fixtures, never synthesis proof.
"""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
import pefile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import *
B=HERE/'build/speech-engine-tests';B.mkdir(parents=True,exist_ok=True)
(B/'harness.c').write_text(r'''
#include "../../runtime/speech-assets.c"
#include "../../runtime/speech-engine.c"
GM_SPEECH_ENGINE engine;GM_SPEECH_ASSETS assets;GM_SPEECH_CALLBACKS callbacks;
GM_U32 fail,nooutput,clearerror,sequence,records[32][13];GM_U8 blobs[6][16];
GM_U32 logcall(GM_U32 kind,GM_U32 n,const GM_U32*a,GM_U32*out){GM_U32 i;records[sequence][0]=kind;for(i=0;i<n;i++)records[sequence][i+1]=a[i];sequence++;if(out&&!nooutput)*out=100+kind;return fail==kind?31:0;}
GM_U32 Root(const void*a,GM_U32 b,const void*c,GM_U32 d,const void*e,GM_U32 f,void*g,void*h,void*i,GM_U32 j,GM_U32*k){GM_U32 args[11]={(GM_U32)a,b,(GM_U32)c,d,(GM_U32)e,f,(GM_U32)g,(GM_U32)h,(GM_U32)i,j,(GM_U32)k};return logcall(1,11,args,k);}
GM_U32 Ppl(GM_U32 a,const void*b,GM_U32 c,GM_U32*d){GM_U32 args[4]={a,(GM_U32)b,c,(GM_U32)d};return logcall(b?3:2,4,args,d);}
GM_U32 Vad(GM_U32 a,const void*b,GM_U32 c,const void*d,GM_U32 e,const void*f,GM_U32 g,void*h,void*i,void*j,GM_U32*k){GM_U32 args[11]={a,(GM_U32)b,c,(GM_U32)d,e,(GM_U32)f,g,(GM_U32)h,(GM_U32)i,(GM_U32)j,(GM_U32)k};return logcall(4,11,args,k);}
GM_U32 Vde(GM_U32 a,GM_U32 b,const void*c,GM_U32 d,GM_U32 e,GM_U32 f,void*g,void*h,void*i,GM_U32*j){GM_U32 args[10]={a,b,(GM_U32)c,d,e,f,(GM_U32)g,(GM_U32)h,(GM_U32)i,(GM_U32)j};return logcall(5,10,args,j);}
GM_U32 Cnc(GM_U32 a,const void*b,GM_U32 c,void*d,void*e,void*f,GM_U32*g){GM_U32 args[7]={a,(GM_U32)b,c,(GM_U32)d,(GM_U32)e,(GM_U32)f,(GM_U32)g};return logcall(6,7,args,g);}
GM_U32 Suffix(GM_U32 a,const char*b){GM_U32 args[2]={a,(GM_U32)b};return logcall(7,2,args,0);}
GM_U32 Dct(GM_U32 a,GM_U32 b){GM_U32 args[2]={a,b};return logcall(8,2,args,0);}
GM_U32 CloseOne(GM_U32*p){GM_U32 args[1]={*p},kind=*p-100+10,e=logcall(kind,1,args,0);if(!e||clearerror)*p=0;return e;}
GM_SPEECH_ENGINE_API api;static const GM_SPEECH_ENGINE_API defaults={Root,Ppl,Vad,Vde,Cnc,Suffix,Dct,CloseOne,CloseOne,CloseOne};
void Table(GM_U32*p,GM_U32 n){GM_U32 i;p[0]=n*4;for(i=1;i<n;i++)p[i]=0x500+i;}
void Entry(GM_U32 language){GM_U32 i;api=defaults;gm_speech_engine_init(&engine);gm_speech_assets_init(&assets);assets.phase=GM_ASSETS_READY;assets.language=language;for(i=0;i<6;i++){assets.items[i].data=blobs[i];assets.items[i].bytes=10+i;}Table(callbacks.service,7);Table(callbacks.audio_in,9);Table(callbacks.audio_out,9);Table(callbacks.generic,4);Table(callbacks.stream,6);Table(callbacks.vad,10);Table(callbacks.vde,7);Table(callbacks.cnc,3);callbacks.cnc[2]=0;sequence=fail=nooutput=clearerror=0;}
GM_U32 Begin(GM_U32 expert){return gm_speech_engine_begin(&engine,&assets,&api,&callbacks,expert);}
GM_U32 Step(void){return gm_speech_engine_step(&engine);}
GM_U32 Close(void){return gm_speech_engine_close(&engine);}
GM_U32 Phase(void){return engine.phase;}
GM_U32 Pin(void){return assets.pinned;}
GM_U32 Cause(void){return engine.cause_error;}
GM_U32 Count(void){return sequence;}
GM_U32 Ptr(GM_U32 kind){switch(kind){case 0:return (GM_U32)&engine.root;case 1:return (GM_U32)&engine.plain;case 2:return (GM_U32)&engine.ppl;case 3:return (GM_U32)&engine.vad;case 4:return (GM_U32)&engine.vde;case 5:return (GM_U32)&engine.cnc;case 6:return (GM_U32)engine.callbacks.service;case 7:return (GM_U32)engine.callbacks.audio_in;case 8:return (GM_U32)engine.callbacks.audio_out;case 9:return (GM_U32)engine.callbacks.generic;case 10:return (GM_U32)engine.callbacks.stream;case 11:return (GM_U32)engine.callbacks.vad;case 12:return (GM_U32)engine.callbacks.vde;case 13:return (GM_U32)engine.callbacks.cnc;}return 0;}
void Fault(GM_U32 f,GM_U32 n,GM_U32 c){fail=f;nooutput=n;clearerror=c;}
void Bad(GM_U32 what){if(what==1)callbacks.service[0]=1;if(what==2)callbacks.audio_out[4]=0;if(what==3)assets.phase=0;if(what==4)assets.pinned=1;if(what==5)api.create=0;if(what==6)assets.items[1].data=0;}
''')
(B/'layout.ld').write_text('ENTRY(Entry)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
def run(args):
 p=subprocess.run(args,capture_output=True,text=True);assert p.returncode==0,p.stdout+p.stderr
run([str(zig),'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O0','-fshort-wchar','-ffreestanding','-fno-builtin','-c',str(B/'harness.c'),'-o',str(B/'harness.o')])
run([str(zig),'build-exe',str(B/'harness.o'),'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',str(B/'layout.ld'),'-fentry=Entry','-femit-bin='+str(B/'harness.elf')])
with (B/'harness.elf').open('rb') as f:
 e=ELFFile(f);sections=[(s['sh_addr'],s.data()) for s in e.iter_sections() if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS'];symbols={s.name:s['st_value'] for s in e.get_section_by_name('.symtab').iter_symbols()}
cpu=Uc(UC_ARCH_ARM,UC_MODE_ARM);cpu.mem_map(0x10000,0x80000);cpu.mem_map(0x700000,0x20000)
for a,d in sections:cpu.mem_write(a,d)
regs=(UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)
def call(name,*args):
 for reg,arg in zip(regs,args):cpu.reg_write(reg,arg&0xffffffff)
 cpu.reg_write(UC_ARM_REG_SP,0x71fff0);cpu.reg_write(UC_ARM_REG_LR,0x8fff0);cpu.emu_start(symbols[name],0x8fff0,count=1000000)
 assert cpu.reg_read(UC_ARM_REG_PC)==0x8fff0,name
 return cpu.reg_read(UC_ARM_REG_R0)
def records():return [struct.unpack('<13I',cpu.mem_read(symbols['records']+i*52,52)) for i in range(call('Count'))]
cases=[]
def check(name,ok):
 assert ok,name
 cases.append(name)
# Execute original initializer through real table construction and creation
# calls. File, allocation, mutex, memory and engine boundaries are fixtures.
voice=ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/HGAVoiceHandler.exe'
pe=pefile.PE(str(voice));im=pe.get_memory_mapped_image();base=pe.OPTIONAL_HEADER.ImageBase
o=Uc(UC_ARCH_ARM,UC_MODE_ARM);o.mem_map(base,(len(im)+4095)&~4095);o.mem_write(base,im);o.mem_map(0x700000,0x20000)
original=[];closed=[];loaded=0;original_failure=0
counts={0x49134:(1,11),0x49094:(2,4),0x49124:(4,11),0x49114:(5,10),0x49104:(6,7)}
def hook(u,pc,size,unused):
 global loaded
 args=[u.reg_read(r) for r in regs];a,b,c,d=args
 if pc==0x495bc:result=0x701000;u.mem_write(result,bytes(a))
 elif pc==0x48f44:result=2
 elif pc in (0x48e04,0x48d54,0x48d44,0x48aa4,0x495cc,0x441b4,0x48628):result=0
 elif pc==0x48bb4:result=77
 elif pc==0x49338:u.mem_write(a,bytes([b&255])*c);result=a
 elif pc==0x42f64:
  i=loaded;loaded+=1;u.mem_write(b,struct.pack('<I',symbols['blobs']+i*16));u.mem_write(c,struct.pack('<I',10+i));result=0
 elif pc in (0x49184,0x49044,0x49174):
  value=struct.unpack('<I',u.mem_read(a,4))[0];closed.append(value-100+10);u.mem_write(a,struct.pack('<I',0));result=0
 elif pc in counts:
  kind,n=counts[pc];sp=u.reg_read(UC_ARM_REG_SP)
  if n>4:args+=list(struct.unpack('<'+'I'*(n-4),u.mem_read(sp,4*(n-4))))
  if kind==2 and args[1]:kind=3
  original.append((kind,args));u.mem_write(args[-1],struct.pack('<I',100+kind));result=31 if original_failure==kind else 0
 else:return
 u.reg_write(UC_ARM_REG_R0,result);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
o.hook_add(UC_HOOK_CODE,hook)
for language in (1,2,3):
 for expert in (0,1):
  call('Entry',language);check('begin pins '+str((language,expert)),call('Begin',expert)==1 and call('Pin')==1 and call('Count')==0)
  check('begin singleton '+str((language,expert)),call('Begin',expert)==4)
  for i in range(8):check('step '+str((language,expert,i)),call('Step')==(0 if i==7 else 1))
  check('ready state '+str((language,expert)),call('Phase')==2 and call('Step')==2)
  maintained=records();original.clear();loaded=0
  o.mem_write(0x700100,struct.pack('<6I',*[0x710000+i*16 for i in range(6)]))
  o.reg_write(UC_ARM_REG_R0,language==1);o.reg_write(UC_ARM_REG_R2,0x700100);o.reg_write(UC_ARM_REG_SP,0x71f000)
  o.emu_start(0x449b4,0x450e8,count=100000)
  check('original initialization creation path completed '+str(language),o.reg_read(UC_ARM_REG_PC)==0x450e8)
  table_offsets={6:0xfc,7:0x3c,8:0x60,9:0xd4,10:0xe4,11:0x84,12:0xac,13:0xc8}
  mapping={call('Ptr',i):0x701000+off for i,off in table_offsets.items()}
  mapping.update({call('Ptr',i):0x701000+off for i,off in {0:0,2:4,3:8,4:12,5:16}.items()});mapping[call('Ptr',1)]=0x74644
  for row,(kind,args) in zip(maintained,original):
   actual=[mapping.get(v,v) for v in row[1:len(args)+1]]
   check('exact original engine arguments '+str((language,expert,kind)),row[0]==kind and actual==args)
  check('creation count '+str((language,expert)),len(original)==(6 if language==1 else 4))
  suffix=[r for r in maintained if r[0]==7];dct=[r for r in maintained if r[0]==8]
  check('expert suffix policy '+str((language,expert)),len(suffix)==(not expert) and (expert or bytes(cpu.mem_read(suffix[0][2],8))==b'_expert\0'))
  check('abbreviation dictionary '+str(language),len(dct)==1 and dct[0][1:3]==(103,2))
  before=call('Count');check('close releases pin '+str(language),call('Close')==0 and call('Pin')==0 and call('Phase')==0)
  expected=[15,14,16,13,12,11] if language==1 else [15,13,12,11]
  check('factory close order '+str(language),[r[0] for r in records()[before:]]==expected)
  closed.clear();o.reg_write(UC_ARM_REG_SP,0x71f000);o.reg_write(UC_ARM_REG_LR,0x71fff0)
  o.emu_start(0x454fc,0x71fff0,count=100000)
  check('actual original close execution '+str((language,expert)),o.reg_read(UC_ARM_REG_PC)==0x71fff0 and closed==expected)
for what,result in ((1,3),(2,3),(3,2),(4,2),(5,2),(6,2)):
 call('Entry',1);call('Bad',what);check('invalid startup no engine call '+str(what),call('Begin',1)==result and call('Count')==0)
call('Entry',1);check('invalid expert state no pin',call('Begin',2)==3 and call('Pin')==0)
call('Entry',1);call('Begin',1)
check('cancel before first call releases pin',call('Close')==0 and call('Count')==0 and call('Pin')==0)
call('Entry',1);call('Begin',1);call('Step')
check('partial startup explicit close',call('Close')==0 and call('Pin')==0 and [r[0] for r in records()]==[1,11])
call('Entry',1);call('Begin',1)
cpu.mem_write(symbols['callbacks'],bytes(220))
check('caller callback-table edits do not alter owned copy',call('Step')==1 and struct.unpack('<I',cpu.mem_read(call('Ptr',6),4))[0]==28)
call('Close')
for failure in range(1,9):
 call('Entry',1);call('Begin',0);call('Fault',failure,0,0)
 for i in range(8):
  r=call('Step')
  if r==7:break
 check('failed call retains pin '+str(failure),r==7 and call('Phase')==3 and call('Pin')==1 and call('Cause')==31)
 count=call('Count');check('failed call no retry '+str(failure),call('Step')==2 and call('Begin',0)==4 and call('Count')==count)
 call('Fault',0,0,0);check('explicit failure cleanup '+str(failure),call('Close')==0 and call('Pin')==0 and call('Cause')==31)
call('Entry',1);call('Begin',1);call('Fault',1,1,0)
check('unidentified created ownership retained',call('Step')==7 and call('Close')==7 and call('Pin')==1)
for failure in (15,14,16,13,12,11):
 call('Entry',1);call('Begin',1)
 for i in range(8):call('Step')
 call('Fault',failure,0,0);check('close error retains engine assets '+str(failure),call('Close')==7 and call('Pin')==1)
 call('Fault',0,0,0);check('explicit close retry '+str(failure),call('Close')==0 and call('Pin')==0 and call('Cause')==31)
call('Entry',1);call('Begin',1)
for i in range(8):call('Step')
call('Fault',15,0,1);check('ambiguous cleared close token forbids retry',call('Close')==7 and call('Close')==7 and call('Pin')==1)
report={'passed':True,'compiledARM':True,'caseCount':len(cases),'cases':cases,
 'scope':'Maintained engine lifecycle with fixture engine APIs. Actual original ARM initializer executes table construction and CreateSpeechPAK/PPL/VAD/VDE/CNC calls; actual cleanup executes device/PPL/root close order. OS/CRT/assets/engine boundaries are simulated. No native DLL initialization, callbacks, synthesis, microphone or physical readiness proof.',
 'sourceFilesSHA256':{n:hashlib.sha256((HERE/n).read_bytes()).hexdigest() for n in ('runtime/speech-engine.c','runtime/speech-engine.h','runtime/speech-assets.c','runtime/speech-assets.h','runtime/protocol.h','validate-speech-engine.py')},
 'originalVoiceSHA256':hashlib.sha256(voice.read_bytes()).hexdigest(),'controllerIntegrated':False,'physicalHardwareTested':False,'nativeEngineInitialized':False}
(HERE.parent/'GMarket-replacement-v1-candidate/speech-engine-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','caseCount','scope')},indent=2))
