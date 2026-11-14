"""Compiled ARM asset ownership tests and actual factory language selection."""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
import pefile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import *
B=HERE/'build/speech-assets-tests';B.mkdir(parents=True,exist_ok=True)
(B/'harness.c').write_text(r'''
#include "../../runtime/speech-assets.c"
GM_SPEECH_ASSETS state;GM_U32 fault,target,current,offset,allocated,freed,opens,closes;
GM_U8 pool[6][32];
GM_U32 O(const unsigned short*p,GM_U32*h){current=opens++;offset=0;if(fault==1&&current==target)return 2;if(fault==2&&current==target)return 5;if(fault==12)return 0;*h=current+1;return 0;}
GM_U32 S(GM_U32 h,GM_U32*n){*n=fault==3&&current==target?0:fault==4&&current==target?GM_SPEECH_ASSET_LIMIT+1:4;return fault==5&&current==target?31:0;}
GM_U32 R(GM_U32 h,void*p,GM_U32 n,GM_U32*got){GM_U32 i;if(fault==7&&current==target)return 31;*got=offset?(fault==9&&current==target?1:0):(fault==8&&current==target?3:4);for(i=0;i<*got;i++)((GM_U8*)p)[i]=current+17;offset+=*got;return 0;}
GM_U32 C(GM_U32 h){closes++;return fault==10&&current==target?31:0;}
void*A(GM_U32 n){if(fault==6&&current==target)return 0;return pool[allocated++];}
GM_U32 F(void*p){if(fault==11)return 31;freed++;return 0;}
GM_SPEECH_ASSET_API api={O,S,R,C,A,F};
void Entry(void){gm_speech_assets_init(&state);fault=target=current=offset=allocated=freed=opens=closes=0;}
void Fault(GM_U32 f,GM_U32 t){fault=f;target=t;}
GM_U32 Load(GM_U32 l){return gm_speech_assets_load(&state,&api,l);}
GM_U32 Pin(void){return gm_speech_assets_pin(&state);}
GM_U32 Unpin(void){return gm_speech_assets_unpin(&state);}
GM_U32 Clear(void){return gm_speech_assets_clear(&state);}
GM_U32 Path(GM_U32 l,GM_U32 i){return (GM_U32)gm_speech_asset_path(l,i);}
GM_U32 Phase(void){return state.phase;}
GM_U32 Cause(void){return state.cause_error;}
GM_U32 File(void){return state.file;}
GM_U32 Missing(GM_U32 i){return state.items[i].missing;}
GM_U32 Bytes(GM_U32 i){return state.items[i].bytes;}
GM_U32 Value(GM_U32 i){return ((GM_U8*)state.items[i].data)[0];}
''')
(B/'layout.ld').write_text('ENTRY(Entry)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
def run(args):
 p=subprocess.run(args,capture_output=True,text=True);assert p.returncode==0,p.stdout+p.stderr
flags=['-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O0','-fshort-wchar','-ffreestanding','-fno-builtin']
run([str(zig),'cc',*flags,'-c',str(B/'harness.c'),'-o',str(B/'harness.o')])
run([str(zig),'cc',*flags,'-c',str(HERE/'runtime/speech-assets-ce.c'),'-o',str(B/'ce.o')])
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
def wide(u,a):
 out=[]
 for i in range(1024):
  n=struct.unpack('<H',u.mem_read(a+i*2,2))[0]
  if not n:return ''.join(out)
  out.append(chr(n))
 raise AssertionError('unterminated')
cases=[]
def check(name,ok):
 assert ok,name
 cases.append(name)
voice=ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/HGAVoiceHandler.exe'
p=pefile.PE(str(voice));im=p.get_memory_mapped_image();base=p.OPTIONAL_HEADER.ImageBase
o=Uc(UC_ARCH_ARM,UC_MODE_ARM);o.mem_map(base,(len(im)+4095)&~4095);o.mem_write(base,im);o.mem_map(0x700000,0x20000)
selected=[]
def hook(u,pc,size,unused):
 if pc==0x4951c:
  selected.append(wide(u,u.reg_read(UC_ARM_REG_R1)));u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
o.hook_add(UC_HOOK_CODE,hook)
commands={}
for language in (1,2,3):
 selected.clear();o.reg_write(UC_ARM_REG_R5,0x700000);o.mem_write(0x700448,struct.pack('<I',language<<3))
 o.emu_start(0x40290,0x402bc,count=100)
 paths=[wide(cpu,call('Path',language,i)) for i in range(6)]
 check('actual ARM factory six paths language '+str(language),selected==[' '.join(paths)])
 commands[language]=selected[0]
 call('Entry');check('all six assets acquired '+str(language),call('Load',language)==0 and call('Phase')==2)
 for i in range(6):check('private bytes '+str((language,i)),call('Bytes',i)==4 and call('Value',i)==17+i)
 check('pin prevents release '+str(language),call('Pin')==0 and call('Pin')==4 and call('Clear')==4)
 check('no reload live assets '+str(language),call('Load',language)==4)
 check('explicit unpin cleanup '+str(language),call('Unpin')==0 and call('Clear')==0 and call('Phase')==0)
for language in (0,4,0xffffffff):
 call('Entry');check('invalid language '+str(language),call('Load',language)==3 and call('Path',language,0)==0)
check('bounded asset index',call('Path',1,6)==0)
for target in range(6):
 call('Entry');call('Fault',1,target);result=call('Load',1)
 check('missing required vs optional '+str(target),result==(8 if target in (1,2) else 0) and (target in (1,2) or call('Missing',target)==1))
 call('Fault',0,0);check('missing cleanup '+str(target),call('Clear')==0)
for fault in range(2,11):
 for target in (0,2,5):
  call('Entry');call('Fault',fault,target);result=call('Load',1)
  if fault==3 and target!=2:
   check('empty optional asset '+str(target),result==0 and call('Missing',target)==2 and call('Bytes',target)==0)
   check('empty optional cleanup '+str(target),call('Clear')==0)
   continue
  check('fault retains failure '+str((fault,target)),result==(7 if fault==10 else 8) and call('Cause')!=0)
  check('fault cannot expose ready assets '+str((fault,target)),call('Pin')==2 and call('Load',1)==4)
  cause=call('Cause');call('Fault',0,0)
  check('fault explicit cleanup '+str((fault,target)),call('Clear')==0 and call('File')==0 and call('Cause')==cause)
call('Entry');call('Load',1);call('Fault',11,0)
check('allocator release failure retains unknown',call('Clear')==7 and call('Phase')==4)
call('Fault',0,0);check('allocator explicit recovery',call('Clear')==0)
call('Entry');call('Fault',12,0)
check('open success without handle unknown',call('Load',1)==7 and call('Phase')==4)
check('unidentified ownership cannot be cleared',call('Clear')==7 and call('Load',1)==4)
report={'passed':True,'compiledARM':True,'caseCount':len(cases),'cases':cases,'factoryCommands':commands,
 'scope':'Actual original ARM language selector compared with six maintained paths. Asset lifecycle uses fixture file/allocator APIs; CE backend compiles only. No real CE asset loading or SpeechPAK initialization proof.',
 'sourceFilesSHA256':{n:hashlib.sha256((HERE/n).read_bytes()).hexdigest() for n in ('runtime/speech-assets.c','runtime/speech-assets.h','runtime/speech-assets-ce.c','runtime/protocol.h','validate-speech-assets.py')},
 'originalVoiceSHA256':hashlib.sha256(voice.read_bytes()).hexdigest(),'controllerIntegrated':False,'physicalHardwareTested':False}
(HERE.parent/'GMarket-replacement-v1-candidate/speech-assets-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','caseCount','scope')},indent=2))
