"""Bounded navigation speech decoding compared with original ARM helpers.
No audio output, retained-engine initialization or hardware proof.
"""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
import pefile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
BUILD=HERE/'build/speech-body-tests';BUILD.mkdir(parents=True,exist_ok=True)
(BUILD/'harness.c').write_text('#include "../../runtime/speech-body.c"\nGM_U8 body[GM_NAV_VOICE_BODY+1],text[100],phonemes[81],output[128],tone[8];\nGM_U32 bytes;GM_SPEECH_HEADER header;GM_SPEECH_RECORD record;\nvoid Entry(void){}\nGM_U32 Header(GM_U32 n){return gm_speech_header(body,n,&header);}\nGM_U32 Record(GM_U32 n,GM_U32 index){return gm_speech_record(body,n,index,&record);}\nGM_U32 Text(void){return gm_speech_utf8(text,output,&bytes);}\nGM_U32 Phonemes(GM_U32 language){return gm_speech_phonemes(phonemes,language,output,&bytes);}\nGM_U32 Tone(GM_U32 n){return gm_speech_tone(body,n,tone);}\n')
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
 cpu.reg_write(UC_ARM_REG_SP,0x71fff0);cpu.reg_write(UC_ARM_REG_LR,0x8fff0)
 cpu.emu_start(symbols[name],0x8fff0,count=5000000)
 assert cpu.reg_read(UC_ARM_REG_PC)==0x8fff0,'Incomplete production call: '+name
 return cpu.reg_read(UC_ARM_REG_R0)
def data(name,n):return bytes(cpu.mem_read(symbols[name],n))

cases=[]
def check(name,ok):
 if not ok:raise AssertionError(name)
 cases.append(name)
voice=ROOT/'My Device/DiskA/application/ASR/Nuance/SpeechPAK/HGAVoiceHandler.exe'
pe=pefile.PE(str(voice));base=pe.OPTIONAL_HEADER.ImageBase;image=pe.get_memory_mapped_image()
vh=Uc(UC_ARCH_ARM,UC_MODE_ARM);vh.mem_map(base,(len(image)+4095)&~4095);vh.mem_write(base,image);vh.mem_map(0x700000,0x100000)
APP=0x700000;SOURCE=0x730000;OUTPUT=0x740000;LANGUAGE=0x750000
playback=[]
def string(u,a):
 result=bytearray()
 for i in range(4096):
  b=bytes(u.mem_read(a+i,1))
  if b==b'\0':return bytes(result)
  result.extend(b)
 raise AssertionError('Unbounded string fixture')
def hook(u,pc,size,unused):
 a,b,n=[u.reg_read(r) for r in regs[:3]]
 if pc==0x49348:result=len(string(u,a))
 elif pc in (0x494ec,0x49908):
  left,right=string(u,a),string(u,b)
  if pc==0x49908:left,right=left[:n],right[:n]
  result=(left>right)-(left<right)
 elif pc in (0x4955c,0x4956c):
  if pc==0x4956c:a+=len(string(u,a))
  u.mem_write(a,string(u,b)+b'\0');result=a
 elif pc in (0x49444,0x3d2f8,0x48d44,0x48d74,0x48d64,0x48db4,0x48da4,0x760000,0x760004,0x11994):result=0
 elif pc==0x48d54:
  if a in (12,13):
   flags=struct.unpack('<I',u.mem_read(APP+0x46c,4))[0]
   u.mem_write(APP+0x46c,struct.pack('<I',flags|(4 if a==12 else 8)))
  result=0
 elif pc==0x760008:playback.append(('tone',string(u,a),string(u,n)));result=0
 elif pc==0x76000c:
  submessage=u.reg_read(UC_ARM_REG_R3);sp=u.reg_read(UC_ARM_REG_SP)
  variables_pointer,variables_count=struct.unpack('<II',u.mem_read(sp,8))
  variables=[]
  for i in range(variables_count):
   address=struct.unpack('<I',u.mem_read(variables_pointer+i*4,4))[0];variables.append(string(u,address))
  playback.append(('guidance',string(u,a),n,submessage,variables));result=0
 elif pc==0x49338:u.mem_write(a,bytes([b&255])*n);result=a
 else:return
 u.reg_write(UC_ARM_REG_R0,result&0xffffffff);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
vh.hook_add(UC_HOOK_CODE,hook)
def original(fn,*args):
 for reg,value in zip(regs,args):vh.reg_write(reg,value)
 vh.reg_write(UC_ARM_REG_SP,0x7eef00);vh.reg_write(UC_ARM_REG_LR,0x7efff0)
 vh.emu_start(fn,0x7efff0,count=500000)
 assert vh.reg_read(UC_ARM_REG_PC)==0x7efff0
 return vh.reg_read(UC_ARM_REG_R0)
def run_phonemes(raw,language,label):
 assert len(raw)<=80
 vh.mem_write(SOURCE,raw+b'\0');vh.mem_write(OUTPUT,bytes(512))
 lang={1:b'ENU',2:b'FRC',3:b'SPM'}.get(language,b'ENU');vh.mem_write(LANGUAGE,lang+b'\0')
 expected_result=original(0x44004,LANGUAGE,SOURCE,OUTPUT,128)
 expected=string(vh,OUTPUT)+b'\0'
 cpu.mem_write(symbols['phonemes'],raw+b'\0');cpu.mem_write(symbols['output'],bytes([0xcc])*128);cpu.mem_write(symbols['bytes'],struct.pack('<I',999))
 result=call('Phonemes',language)
 if expected_result==0:
  check('OEM phoneme conversion '+label,result==0 and data('output',len(expected))==expected and struct.unpack('<I',data('bytes',4))[0]==len(expected))
 else:
  check('OEM error or bounded overflow '+label,result in (2,3) and data('output',128)==bytes([0xcc])*128 and data('bytes',4)==struct.pack('<I',999))
tables={}
for language,address in ((1,0x58878),(2,0x58aa8),(3,0x59040)):
 pairs=[]
 for i in range(512):
  a,b=struct.unpack_from('<II',image,address-base+i*8)
  if not a:break
  pairs.append((string(vh,a),string(vh,b)))
 tables[language]=pairs
 for i,(raw,_) in enumerate(pairs):run_phonemes(raw,language,f'{language}:{i}')
 for raw in (b'',b'aI',b'tS',b'?',b'~INVALID~',b'a'*80,b'"'*80,b'tS'*40):run_phonemes(raw,language,f'{language}:{raw!r}')
 # Preserve table ordering for prefix overlaps in multi-token utterances.
 for i in range(0,len(pairs)-2,3):
  raw=b''.join(a for a,_ in pairs[i:i+3])
  if len(raw)<=80:run_phonemes(raw,language,f'{language}:sequence:{i}')
for language in (0,4,255,0xffffffff):run_phonemes(b'aI',language,'language fallback '+str(language))
cpu.mem_write(symbols['phonemes'],b'a'*81);before=data('output',128)+data('bytes',4)
check('unterminated phoneme input refused',call('Phonemes',1)==3 and data('output',128)+data('bytes',4)==before)

patterns=['','turn right','Caf\u00e9','\u07ff\u0800\uffff','A'*49,'\u0800'*42]
patterns.extend(chr(c) for c in (1,0x7f,0x80,0x7ff,0x800,0xd7ff,0xe000,0xffff))
for i,text in enumerate(patterns):
 raw=text.encode('utf-16le')+b'\0\0';expected=text.encode('utf-8')+b'\0'
 vh.mem_write(SOURCE,raw);vh.mem_write(OUTPUT,bytes(256))
 result=original(0x137b0,APP,SOURCE,OUTPUT)
 cpu.mem_write(symbols['text'],raw+bytes(100-len(raw)))
 check('OEM UTF16 conversion '+str(i),call('Text')==0 and data('output',len(expected))==expected and struct.unpack('<I',data('bytes',4))[0]==result==len(expected) and bytes(vh.mem_read(OUTPUT,len(expected)))==expected)
for i,raw in enumerate((b'A\0'*50,b'\0\xd8'+bytes(98),b'\xff\xdf'+bytes(98),('\u0800'*43).encode('utf-16le')+bytes(14))):
 cpu.mem_write(symbols['text'],raw);before=data('output',128)+data('bytes',4)
 check('bounded or malformed Unicode refused '+str(i),call('Text')==3 and data('output',128)+data('bytes',4)==before)

def body(kind=0,count=1):return bytearray(struct.pack('<3I',kind,123,count)+bytes(2780))
def set_body(raw):cpu.mem_write(symbols['body'],bytes(raw))
for count in range(6):
 raw=body(count=count)
 for index in range(count):
  offset=12+index*556;struct.pack_into('<3I',raw,offset,3,10+index,20+index)
  for v in range(3):
   text=f'phrase {index}:{v}'.encode('utf-16le')+b'\0\0';raw[offset+12+v*100:offset+12+v*100+len(text)]=text
   phon=b'aI\0';raw[offset+312+v*81:offset+312+v*81+len(phon)]=phon
 set_body(raw);check('bounded header count '+str(count),call('Header',2792)==0 and data('header',12)==struct.pack('<3I',0,123,count))
 for index in range(count):
  offset=12+index*556
  expected=raw[offset:offset+12]+raw[offset+12:offset+312]+raw[offset+312:offset+555]
  check('owned copied guidance record '+str(count)+':'+str(index),call('Record',2792,index)==0 and data('record',555)==expected)
 before=data('record',556)
 check('index out of count immutable '+str(count),call('Record',2792,count)==3 and data('record',556)==before)
for kind in (0,1,2,3,4,0xffffffff):
 raw=body(kind=kind,count=0);set_body(raw);before=data('header',12)
 result=call('Header',2792)
 check('explicit type decoding '+str(kind),result==(0 if kind<4 else 2) and (kind<4 or data('header',12)==before))
 if kind!=0:
  before=data('record',556);check('nonguidance records unavailable '+str(kind),call('Record',2792,0)==2 and data('record',556)==before)
for n in (0,3,257,2791,2793):
 set_body(body());before=data('header',12)+data('record',556)
 check('exact ABI size '+str(n),call('Header',n)==3 and call('Record',n,0)==3 and data('header',12)+data('record',556)==before)
for count in (6,255,0xffffffff):
 set_body(body(count=count));before=data('header',12)
 check('record count overflow refused '+str(count),call('Header',2792)==3 and data('header',12)==before)
for variables in (4,255,0xffffffff):
 raw=body();struct.pack_into('<I',raw,12,variables);set_body(raw);before=data('record',556)
 check('variable count overflow refused '+str(variables),call('Record',2792,0)==3 and data('record',556)==before)
for fault in ('text','phonemes','surrogate'):
 raw=body();struct.pack_into('<I',raw,12,1)
 if fault=='text':raw[24:124]=b'A\0'*50
 elif fault=='phonemes':raw[324:405]=b'a'*81
 else:raw[24:26]=b'\0\xd8'
 set_body(raw);before=data('record',556)
 check('unsafe variable field refused '+fault,call('Record',2792,0)==3 and data('record',556)==before)
for kind,char in ((0,'1'),(1,'2'),(2,'3'),(3,'6'),(4,'1'),(0xffffffff,'1')):
 raw=body(kind=2);struct.pack_into('<I',raw,16,kind);set_body(raw)
 check('factory tone tag selection '+str(kind),call('Tone',2792)==0 and data('tone',8)==f'<navi{char}>\0'.encode())

def worker(raw,language):
 vh.mem_write(APP,bytes(0x20000));vh.mem_write(SOURCE,bytes(raw));playback.clear()
 for offset,value in ((0x1c,11),(0x448,(language&3)<<3),(0x4b4,12),(0x4b8,13),(0x11f9c,SOURCE),(0xf4c,0x760000),(0xf50,0x760004),(0xf44,0x760008),(0xf48,0x76000c),(0xf74,0x770000)):
  vh.mem_write(APP+offset,struct.pack('<I',value))
 vh.mem_write(0x770004,struct.pack('<I',0x770100));vh.mem_write(0x770100,struct.pack('<I',1))
 for i in range(3):vh.mem_write(APP+0x11fa4+i*4,struct.pack('<I',0x771000+i*128))
 result=original(0x31258,APP);check('original worker completes fixture',result==0)
 return list(playback)
for kind in (0,1,2,3,4,0xffffffff):
 raw=body(kind=2);struct.pack_into('<I',raw,16,kind);set_body(raw);call('Tone',2792)
 check('tone matches original worker '+str(kind),worker(raw,3)==[('tone',b'ENU',data('tone',8)[:-1])])
for language in (0,1,2,3):
 for count in range(6):
  raw=body(count=count)
  for i in range(count):struct.pack_into('<3I',raw,12+i*556,0,101+i,201+i)
  set_body(raw);expected=[]
  for i in range(count):
   call('Record',2792,i);variables,message,submessage=struct.unpack('<3I',data('record',12))
   expected.append(('guidance',{2:b'FRC',3:b'SPM'}.get(language,b'ENU'),message,submessage,[]))
  check(f'guidance record playback matches original worker {language}:{count}',worker(raw,language)==expected)
for language in (1,2,3):
 raw=body();struct.pack_into('<3I',raw,12,3,100,200)
 texts=['Main St','Caf\u00e9','\u0800'];phones=[b'aI',b'',b'tS']
 expected=[]
 for i in range(3):
  text=texts[i].encode('utf-16le')+b'\0\0';raw[24+i*100:24+i*100+len(text)]=text
  phon=phones[i]+b'\0';raw[324+i*81:324+i*81+len(phon)]=phon
  if phones[i]:
   cpu.mem_write(symbols['phonemes'],phon);check('phoneme variable preparation',call('Phonemes',language)==0)
  else:
   cpu.mem_write(symbols['text'],text+bytes(100-len(text)));check('text variable preparation',call('Text')==0)
  n=struct.unpack('<I',data('bytes',4))[0];expected.append(data('output',n)[:-1])
 set_body(raw);check('variable record decoded',call('Record',2792,0)==0)
 check('variable preparation matches original helper and worker '+str(language),worker(raw,language)==[('guidance',{1:b'ENU',2:b'FRC',3:b'SPM'}[language],100,200,expected)])

provenance=json.loads((HERE/'runtime/speech-tables-provenance.json').read_text())
check('conversion tables provenance',provenance['originalVoiceSHA256']==hashlib.sha256(voice.read_bytes()).hexdigest() and provenance['tablesSHA256']==hashlib.sha256((HERE/'runtime/speech-tables.h').read_bytes()).hexdigest() and provenance['entryCounts']=={'enu':69,'frc':178,'spm':64} and provenance['producerSHA256']==hashlib.sha256((HERE/'extract-speech-tables.py').read_bytes()).hexdigest())
report={'passed':True,'compiledARM':True,'caseCount':len(cases),'cases':cases,
 'scope':'Production bounded speech body parser; original ARM phoneme conversion, UTF16-to-UTF8 helpers and complete worker playback argument paths execute. CRT/OS/transport/Nuance callbacks simulated; message IDs, tones and variable arguments compared. Ordered ENU/FRC/SPM tables checked against image. No Nuance initialization, speech rendering, native endpoint or hardware proof.',
 'sourceFilesSHA256':{name:hashlib.sha256((HERE/name).read_bytes()).hexdigest() for name in ('runtime/speech-body.c','runtime/speech-body.h','runtime/speech-tables.h','runtime/speech-tables-provenance.json','runtime/nav-voice.h','runtime/protocol.h','extract-speech-tables.py','validate-speech-body.py')},
 'originalVoiceSHA256':hashlib.sha256(voice.read_bytes()).hexdigest(),'speechSynthesisImplemented':False,'physicalHardwareTested':False,'controllerIntegrated':False}
(HERE.parent/'GMarket-replacement-v1-candidate/speech-body-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','compiledARM','caseCount','scope')},indent=2))

