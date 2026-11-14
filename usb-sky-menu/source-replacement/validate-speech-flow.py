"""Production ARM flow planner against original factory ARM row lookup."""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1];sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import *
import pefile
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
names=('runtime/speech-flow.c','runtime/speech-flow.h','runtime/speech-flow-table.h','runtime/speech-result.h','runtime/speech-session.h','runtime/speech-library.h','runtime/speech-engine.h','runtime/speech-assets.h','runtime/protocol.h')
hashes={n:digest(HERE/n) for n in names};BUILD=HERE/'build/speech-flow-tests';BUILD.mkdir(parents=True,exist_ok=True)
partition_path=HERE.parent/'GMarket-replacement-v1-candidate/speech-flow-partition.json';partition=json.loads(partition_path.read_text());rows=partition['rows']
assert partition['producerSHA256']==digest(HERE/'prepare-speech-flow.py') and partition['headerSHA256']==hashes['runtime/speech-flow-table.h']
(BUILD/'harness.c').write_text(r'''
#include "../../runtime/speech-flow.c"
GM_SPEECH_CHOICE choice;GM_SPEECH_FLOW plan;
void Entry(void){GM_U32 i;for(i=0;i<sizeof choice;i++)((GM_U8*)&choice)[i]=0;for(i=0;i<sizeof plan;i++)((GM_U8*)&plan)[i]=0;}
GM_U32 Plan(GM_U32 epoch,GM_U32 context){return gm_speech_flow_plan(&choice,epoch,context,&plan);}
GM_U32 NullOutput(void){return gm_speech_flow_plan(&choice,7,6,0);}
GM_U32 NullChoice(void){return gm_speech_flow_plan(0,7,6,&plan);}
''')
(BUILD/'layout.ld').write_text('ENTRY(Entry)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
for cmd in ([str(zig),'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O0','-ffreestanding','-fno-builtin','-fshort-wchar','-c',str(BUILD/'harness.c'),'-o',str(BUILD/'harness.o')],
 [str(zig),'build-exe',str(BUILD/'harness.o'),'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',str(BUILD/'layout.ld'),'-fentry=Entry','-femit-bin='+str(BUILD/'harness.elf')]):
 r=subprocess.run(cmd,capture_output=True,text=True);assert r.returncode==0,r.stdout+r.stderr
with (BUILD/'harness.elf').open('rb') as f:
 elf=ELFFile(f);sections=[(s['sh_addr'],s.data()) for s in elf.iter_sections() if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS'];symbols={s.name:s['st_value'] for s in elf.get_section_by_name('.symtab').iter_symbols()}
cpu=Uc(UC_ARCH_ARM,UC_MODE_ARM);cpu.mem_map(0x10000,0x80000);cpu.mem_map(0x700000,0x20000)
for a,d in sections:cpu.mem_write(a,d)
regs=(UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)
def call(n,*args):
 for r,v in zip(regs,args):cpu.reg_write(r,v)
 cpu.reg_write(UC_ARM_REG_SP,0x71fff0);cpu.reg_write(UC_ARM_REG_LR,0x8fff0);cpu.emu_start(symbols[n],0x8fff0,count=1000000)
 assert cpu.reg_read(UC_ARM_REG_PC)==0x8fff0,n
 return cpu.reg_read(UC_ARM_REG_R0)
def value(n):return struct.unpack('<I',bytes(cpu.mem_read(symbols[n],4)))[0]

cases=[]
def check(n,ok):assert ok,n;cases.append(n)
def owned(text,valid=1,epoch=7,length=None):
 call('Entry');raw=text.encode() if isinstance(text,str) else text;cpu.mem_write(symbols['choice'],struct.pack('<III',valid,epoch,len(raw) if length is None else length)+raw+b'\0'*(512-len(raw)))
def plan():
 raw=bytes(cpu.mem_read(symbols['plan'],1176));fields=struct.unpack('<6I',raw[:24]);texts=[raw[a:b].split(b'\0')[0].decode() for a,b in ((24,536),(536,1048),(1048,1176))];return fields,texts
def zero():return not any(cpu.mem_read(symbols['plan'],1176))
# Execute original lookup with the factory-loaded table in private RAM.
original=ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/HGAVoiceHandler.exe'
pe=pefile.PE(str(original));data=pe.get_memory_mapped_image();base=pe.OPTIONAL_HEADER.ImageBase
orig=Uc(UC_ARCH_ARM,UC_MODE_ARM);orig.mem_map(base,(len(data)+4095)&~4095);orig.mem_write(base,data);orig.mem_map(0x700000,0x40000)
table=0x710000;cursor=0x711100
for row in rows:
 raw=row['event'].encode()+b'\0';orig.mem_write(cursor,raw);orig.mem_write(table+row['index']*16,struct.pack('<IIII',cursor,0,0,0));cursor+=len(raw)
orig.mem_write(table+len(rows)*16,b'\0'*16);orig.mem_write(0x74cf8,struct.pack('<I',table))
def cstring(mem,p):
 b=bytearray()
 while mem.mem_read(p,1)!=b'\0':b.extend(mem.mem_read(p,1));p+=1
 return bytes(b)
def hook(mem,address,size,user):
 if address==0x494ec:
  a=cstring(mem,mem.reg_read(UC_ARM_REG_R0));b=cstring(mem,mem.reg_read(UC_ARM_REG_R1));mem.reg_write(UC_ARM_REG_R0,0 if a==b else 1);mem.reg_write(UC_ARM_REG_PC,mem.reg_read(UC_ARM_REG_LR))
 elif address==0x49348:
  mem.reg_write(UC_ARM_REG_R0,len(cstring(mem,mem.reg_read(UC_ARM_REG_R0))));mem.reg_write(UC_ARM_REG_PC,mem.reg_read(UC_ARM_REG_LR))
orig.hook_add(UC_HOOK_CODE,hook)
def original_index(text):
 orig.mem_write(0x720000,text.encode()+b'\0');orig.reg_write(UC_ARM_REG_R0,0x720000);orig.reg_write(UC_ARM_REG_SP,0x73fff0);orig.reg_write(UC_ARM_REG_LR,0x730000);orig.emu_start(0x44468,0x730000,count=1000000);assert orig.reg_read(UC_ARM_REG_PC)==0x730000;return orig.reg_read(UC_ARM_REG_R0)
for row in rows:
 idx=original_index(row['event']);expected=rows[idx];owned(row['event']);result=call('Plan',7,6)
 if expected['allowed']:
  fields,texts=plan();check('original row and copied transition '+str(row['index']),result==0 and fields[:4]==(1,7,idx,expected['domain'] if expected['domain']!=7 else 6) and texts==[row['event'],expected['prompt'] or '',expected['dialogue'] or ''])
 else:check('navigation denied with cleared plan '+str(row['index']),result==2 and zero())
owned('>2.CD_changer_disc_track<');idx=original_index('>2.CD_changer_disc_track<');check('original s1 suffix alias preserves slot pair',call('Plan',7,3)==0 and plan()[0][2]==idx==65 and plan()[0][5]==2 and plan()[0][4]&1)
for text in ('>fake_radio<','>RADIO<','>map_zoom_in<','>s.dest_POI_phonenumber<'):
 owned(text);check('unknown/case/navigation refusal '+text,call('Plan',7,6)==2 and zero())
owned('>radio<');check('stale choice refused',call('Plan',8,6)==8 and zero())
owned('>radio<',valid=0);check('invalid owned choice refused',call('Plan',7,6)==8 and zero())
owned('>radio<');check('navigation context refused',call('Plan',7,0)==3 and zero())
check('zero epoch refused',call('Plan',0,6)==3 and zero())
check('null output refused',call('NullOutput')==3)
check('null input clears output',call('NullChoice')==3 and zero())
for raw,length in ((b'',0),(b'a'*511,512),(b'>radio<',6),(b'>ra\0dio<',8)):
 owned(raw,length=length);check('malformed copied choice '+str(length),call('Plan',7,6)==3 and zero())
owned('>next_page<');check('history requires explicit later resolution',call('Plan',7,1)==0 and plan()[0][4]&2 and plan()[1][2]=='dialogue[-0]')
owned('>s.line<');check('shared selector inherits non-navigation context',call('Plan',7,1)==0 and plan()[0][3]==1 and plan()[0][4]&8)
owned('>dial_number<');check('owned plan retains bytes after choice reset',call('Plan',7,6)==0);before=bytes(cpu.mem_read(symbols['plan'],1176));cpu.mem_write(symbols['choice'],b'\0'*524);check('no borrowed pointers in returned plan',bytes(cpu.mem_read(symbols['plan'],1176))==before)
report={'passed':True,'compiledARM':True,'caseCount':len(cases),'cases':cases,'sourceFilesSHA256':hashes,'producerSHA256':digest(Path(__file__)),'partitionSHA256':digest(partition_path),'originalFactorySHA256':digest(original),'originalLookupExecuted':True,'originalLookupAddress':'0x44468','originalLookupCalls':len(rows)+1,'scope':'Actual factory lookup ARM with private loaded table and CRT string hooks, compared with compiled maintained planner. Unknown choices intentionally reject rather than factory Back fallback. Plans only; no supplied speech, SDK transition execution, command dispatch or hardware proof.','physicalHardwareTested':False,'controllerIntegrated':False,'commandDispatchImplemented':False}
OUT=HERE.parent/'GMarket-replacement-v1-candidate';(OUT/'speech-flow-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({'passed':True,'caseCount':len(cases)},indent=2))
