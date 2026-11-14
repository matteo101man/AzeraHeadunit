"""Packaged CE ARM initialization helper fixtures. No real model claim."""
import sys,struct,json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[3];HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import *
pe=pefile.PE(str(HERE/'build-output/NuanceInitProbe.exe'));base=pe.OPTIONAL_HEADER.ImageBase;image=pe.get_memory_mapped_image()
with (HERE/'build/collector.elf').open('rb') as f:elf=ELFFile(f);symbols={s.name:s['st_value'] for s in elf.get_section_by_name('.symtab').iter_symbols()}
for name in ['config','prompts','profile','dsm','silence']:
 assert symbols[name]%8==0, 'original ARM word/PCM buffer alignment: '+name
for name in ['private_profile','private_dsm']:
 if name in symbols:assert symbols[name]%8==0, name
imports={i.address:i.name.decode() for e in pe.DIRECTORY_ENTRY_IMPORT for i in e.imports};REG=[UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3]
DONE=0x30000000;FNBASE=0x50000000;DYNBASE=FNBASE+0x1000
DYN=['lhs_CreateSpeechPAK','lhs_pakCreatePpl','lhs_pakPplClose','lhs_pakCreateCnc','lhs_pakDevResetSlots','lhs_pakDevCommitChangesToSlots','lhs_pakDevAddWordsToSlot','lhs_pakDevCreateDialog','lhs_pakClose','lhs_pakDevClose','lhs_pakDlgClose']
def test(name,fail=None,expected_stage=9,expected_status=0,entry=False,callback_rate=None,relocate=False):
 delta=0x21000000-pe.OPTIONAL_HEADER.ImageBase if relocate else 0
 base=pe.OPTIONAL_HEADER.ImageBase+delta
 local_symbols={k:v+delta for k,v in globals()['symbols'].items()}
 symbols=local_symbols
 loaded=bytearray(image)
 if delta:
  for block in pe.DIRECTORY_ENTRY_BASERELOC:
   for rel in block.entries:
    if rel.type==3:struct.pack_into('<I',loaded,rel.rva,(struct.unpack_from('<I',loaded,rel.rva)[0]+delta)&0xffffffff)
 for k in ['config','prompts','profile','dsm','silence']:assert symbols[k]%8==0
 u=Uc(UC_ARCH_ARM,UC_MODE_ARM);u.mem_map(base,(len(image)+4095)&~4095);u.mem_write(base,bytes(loaded))
 for a in [DONE,FNBASE,0x40000000]:u.mem_map(a,0x10000)
 def put(a,v):u.mem_write(a,struct.pack('<I',v))
 def word(a):return struct.unpack('<I',u.mem_read(a,4))[0]
 def wide(a):
  out=[]
  for i in range(1024):
   c=struct.unpack('<H',u.mem_read(a+i*2,2))[0]
   if not c:break
   out.append(chr(c))
  return ''.join(out)
 def ascii(a):return bytes(u.mem_read(a,128)).split(b'\0')[0].decode()
 hooks={};files={};trace=[];log_lines=[];suspended=[False]
 for i,(a,n) in enumerate(imports.items()):put(a+delta,FNBASE+i*16);hooks[FNBASE+i*16]=n
 for i,n in enumerate(DYN):hooks[DYNBASE+i*16]=n
 def code(m,a,size,user):
  if a==DONE:m.emu_stop();return
  if a not in hooks:return
  n=hooks[a];args=[m.reg_read(r) for r in REG];sp=m.reg_read(UC_ARM_REG_SP);ret=0;trace.append(n)
  if n=='CreateFileW':
   assert not suspended[0], 'resume before filesystem logging'
   path=wide(args[0])
   if args[1]==0x40000000:
    assert path=='\\DiskA\\__homebrew_test\\NuanceInitProbe.txt' and word(sp) in [2,4], 'diagnostic path confinement'
    ret=0x900
   elif 'myprofile' in path or 'mydsm' in path or fail=='assets':ret=0xffffffff
   else:
    assert args[1]==0x80000000 and args[2]==3 and word(sp)==3, 'read-only original asset'
    ret=0x700+len(files);files[ret]=b'fixture file bytes'
  elif n=='CloseHandle':ret=0 if fail=='thread-close' and args[0]==0x888 else 1
  elif n=='WriteFile':
   assert args[0]==0x900, 'only diagnostic file may be written'
   line=bytes(m.mem_read(args[1],args[2])).decode('utf-16le');log_lines.append(line);put(args[3],args[2]);ret=1
  elif n in ['SetFilePointer','FlushFileBuffers']:assert args[0]==0x900;ret=0 if n=='SetFilePointer' else 1
  elif n=='CreateDirectoryW':assert wide(args[0])=='\\DiskA\\__homebrew_test';ret=1
  elif n=='GetFileSize':ret=len(files[args[0]])
  elif n=='ReadFile':
   d=files[args[0]];m.mem_write(args[1],d);put(args[3],len(d));ret=1
  elif n=='CreateThread':
   assert args[2]==symbols['worker'];ret=0 if fail=='thread' else 0x888
  elif n=='WaitForSingleObject':
   assert args[0]==0x888 and args[1] in [5000,55000];ret=258 if fail=='timeout' or (fail in ['snapshot','context','suspend','resume','stack'] and args[1]==5000) else 0
  elif n=='SuspendThread':assert args[0]==0x888;suspended[0]=fail!='suspend';ret=0xffffffff if fail=='suspend' else 0
  elif n=='GetThreadContext':
   assert args[0]==0x888 and suspended[0] and word(args[1])==0x41
   put(args[1]+0x38,0x40102000);put(args[1]+0x3c,0x10293840);put(args[1]+0x40,0x12345678);put(args[1]+0x44,0x60000010);put(args[1]+0xf0,0xDEADBEEF);ret=0 if fail=='context' else 1
  elif n=='ResumeThread':assert args[0]==0x888 and suspended[0];suspended[0]=fail=='resume';ret=0xffffffff if fail=='resume' else 1
  elif n=='GetProcessIdOfThread':assert args[0]==0x888;ret=0x999
  elif n=='OpenProcess':
   assert args[1:3]==[0,0x999] and args[0] in [1,0x10];ret=0xAAA if args[0]==1 else 0xBBB
  elif n=='ReadProcessMemory':
   assert args[:2]==[0xBBB,0x40102000] and args[3]==256 and suspended[0], 'read only captured private worker stack'
   if fail=='stack':put(word(sp),0);ret=0
   else:m.mem_write(args[2],struct.pack('<64I',*([0]*49+[0xABCDEF00]+[0]*14)));put(word(sp),256);ret=1
  elif n=='TerminateProcess':
   assert args[:2]==[0xAAA,expected_status];suspended[0]=False;m.emu_stop();return
  elif n=='ExitThread':
   assert args[0]==expected_status;m.emu_stop();return
  elif n=='GetLastError':ret=126
  elif n=='LoadLibraryW':
   path=wide(args[0]);assert path.startswith('\\DiskA\\Application\\ASR\\Nuance\\SpeechPAK\\')
   ret=0 if (fail=='dll' and path.endswith('speechpak_hyundai_api.dll')) or (fail and path.endswith(fail+'.dll')) else 0x777
  elif n=='GetProcAddressW':
   export=wide(args[1]);ret=0 if fail=='exports' and export==DYN[0] else DYNBASE+DYN.index(export)*16
  elif n=='lhs_CreateSpeechPAK':
   stack=list(struct.unpack('<7I',m.mem_read(sp,28)))
   assert args[1]==len(b'fixture file bytes') and args[2:]==[0,0]
   assert args[0]%8==0 and (not args[2] or args[2]%8==0)
   assert stack[:2]==[0,0] and stack[5]==0
   assert word(stack[2])==28 and word(stack[3])==36 and word(stack[4])==36
   for table,size in [(stack[2],28),(stack[3],36),(stack[4],36)]:
    for j in range(8,size,4):assert base<=word(table+j)<base+len(image), 'private callbacks only'
   if fail==n:ret=0x55
   elif fail!=n+'-null':put(stack[6],0x71000000)
  elif n=='lhs_pakCreatePpl':
   assert args[0]==0x71000000 and 'lhs_CreateSpeechPAK' in trace
   count=trace.count(n)
   if count==1:
    assert args[1:3]==[0,0] and word(symbols['stage'])==0x31
    kind='ppl-empty';handle=0x74000000
   else:
    assert count==2 and args[1] and args[2]==len(b'fixture file bytes') and word(symbols['stage'])==0x32
    assert args[1]%8==0
    kind='ppl-prompts';handle=0x75000000
   assert 'lhs_pakCreateCnc' not in trace
   if fail==kind:ret=0x55
   elif fail!=kind+'-null':put(args[3],handle)
  elif n=='lhs_pakCreateCnc':
   stack=list(struct.unpack('<3I',m.mem_read(sp,12)))
   assert args[0]==0x71000000 and word(args[3])==16 and word(stack[0])==24 and word(stack[1])==12
   assert trace.count('lhs_pakCreatePpl')==2 and word(symbols['ppl_empty']) and word(symbols['ppl_prompts'])
   if fail==n:ret=0x55
   elif fail!=n+'-null':put(stack[2],0x72000000)
  elif n=='lhs_pakDevAddWordsToSlot':
   assert args[0]==0x72000000 and ascii(args[1])=='s.line_userselection' and args[3]==2
   ptrs=struct.unpack('<2I',m.mem_read(args[2],8));assert [ascii(p) for p in ptrs]==['hey jarvis','HEY JARVIS']
   ret=0x55 if fail==n else 0
  elif n=='lhs_pakDevCreateDialog':
   assert ascii(args[1])=='LineSelUser'
   if fail==n:ret=0x55
   elif fail!=n+'-null':put(args[2],0x73000000)
  elif n in ['lhs_pakClose','lhs_pakPplClose','lhs_pakDevClose','lhs_pakDlgClose']:put(args[0],0)
  elif n in ['lhs_pakDevResetSlots','lhs_pakDevCommitChangesToSlots']:ret=0x55 if fail==n else 0
  m.reg_write(UC_ARM_REG_R0,ret);m.reg_write(UC_ARM_REG_PC,m.reg_read(UC_ARM_REG_LR))
 u.hook_add(UC_HOOK_CODE,code);u.reg_write(UC_ARM_REG_R0,0);u.reg_write(UC_ARM_REG_SP,0x40008000);u.reg_write(UC_ARM_REG_LR,DONE)
 if callback_rate is not None:
  u.mem_write(symbols['private_pcm'],struct.pack('<6I',0x40000200,16,0,0,0,0));put(0x40000100,0);u.reg_write(UC_ARM_REG_R0,0x40000100);u.reg_write(UC_ARM_REG_R1,callback_rate)
 u.emu_start(symbols['ProbeOpen' if callback_rate is not None else 'CollectorEntry' if entry else 'worker'],DONE+4,count=100000)
 if callback_rate is not None:
  assert word(symbols['callback_id'])==1 and word(symbols['callback_arg'])==callback_rate
  assert word(symbols['callback_result'])==(0 if callback_rate==16000 else 1)
  assert word(0x40000100)==(symbols['private_pcm'] if callback_rate==16000 else 0), 'Open must store private state in engine handle cell'
 assert bytes(u.mem_read(symbols['complete'],1))[0]==(1 if entry and fail not in ['thread','resume','timeout','thread-close'] else 0)
 if entry and fail not in ['thread','resume','timeout','thread-close']: assert ' main_complete=00000001' in log_lines[-1]
 assert struct.unpack('<2I',u.mem_read(symbols['private_trace_guard'],8))==(0x4e505250,0x48595256)
 assert all(' guard0=4E505250 guard1=48595256' in line and (' guard_va=%08X stage_va=%08X' % (symbols['private_trace_guard'],symbols['stage'])) in line for line in log_lines if line.startswith('NuanceInitProbe stage='))
 assert not suspended[0]
 if fail=='stack':assert word(symbols['stack_ok'])==0 and word(symbols['stack_bytes'])==0 and trace.index('ReadProcessMemory')<trace.index('ResumeThread')
 if fail=='context':assert word(symbols['context_ok'])==0 and trace.index('GetThreadContext')<trace.index('ResumeThread')
 if fail=='suspend':assert 'GetThreadContext' not in trace and 'ResumeThread' not in trace
 if fail in ['timeout','snapshot']:
  assert word(symbols['context_ok'])==1 and word(symbols['context_pc'])==0x12345678
  assert trace.index('SuspendThread')<trace.index('GetThreadContext')<trace.index('ResumeThread')
 assert word(symbols['stage'])==expected_stage and word(symbols['status'])==expected_status,(name,word(symbols['stage']),word(symbols['status']))
 assert bytes(u.mem_read(symbols['ready'],1))[0]==(1 if expected_stage==9 and expected_status==0 else 0)
 if expected_stage==9:
  assert any('stage=00000009 status=00000000' in line and ' ready=1' in line for line in log_lines)
 assert not any(n in trace for n in ['waveInOpen','waveOutOpen','SendMessageW']),trace
 assert word(symbols['pak'])==word(symbols['cnc'])==word(symbols['dialog'])==word(symbols['ppl_empty'])==word(symbols['ppl_prompts'])==0
 assert log_lines and any('stage=00000001' in line for line in log_lines), 'stage1 before asset loading'
 if 'lhs_CreateSpeechPAK' in trace:assert any('stage=00000003 status=00000000' in line for line in log_lines), 'pre-constructor log'
 return {'case':name,'passed':True,'stage':expected_stage,'status':expected_status,'confined_diagnostic_lines':len(log_lines)}
cases=[test('private initialization path with explicit engine API fixture'),test('missing assets',fail='assets',expected_stage=1,expected_status=1),test('missing DLL',fail='dll',expected_stage=2,expected_status=2),test('missing export',fail='exports',expected_stage=2,expected_status=3)]
cases.append(test('relocated packaged ARM helper preserves aligned asset handoffs',relocate=True))
for idx,dep in enumerate(['vocon3200rsrc','comrsrc','combrk','rssoloapi','vocon3200api']):cases.append(test(dep+' dependency load failure',fail=dep,expected_stage=0x21+idx,expected_status=2))
cases.extend([test('input Open16000 diagnostic preserves accepted PCM format',callback_rate=16000,expected_stage=1),test('input Open22050 diagnostic preserves format rejection',callback_rate=22050,expected_stage=1)])
cases.append(test('denied private stack read resumes and reports no stack words',entry=True,fail='stack',expected_stage=1))
cases.append(test('failed private resume aborts private process without file logging',entry=True,fail='resume',expected_stage=1,expected_status=6))
cases.extend([test('failed private context retrieval still resumes before logging',entry=True,fail='context',expected_stage=1),test('failed private suspension skips context retrieval and completes',entry=True,fail='suspend',expected_stage=1)])
cases.append(test('private worker context snapshot resumes before logging and completes',entry=True,fail='snapshot',expected_stage=1))
cases.extend([test('native entry first-stage log and clean thread exit',entry=True,expected_stage=1),test('native entry worker creation failure',entry=True,fail='thread',expected_stage=1,expected_status=4),test('native entry worker timeout terminates only private process',entry=True,fail='timeout',expected_stage=99,expected_status=5)])
cases.append(test('private thread CloseHandle failure cannot mark completion',entry=True,fail='thread-close',expected_stage=1,expected_status=8))
for fn,stage in [('lhs_CreateSpeechPAK',3),('lhs_pakCreateCnc',4),('lhs_pakDevResetSlots',5),('lhs_pakDevAddWordsToSlot',6),('lhs_pakDevCommitChangesToSlots',7),('lhs_pakDevCreateDialog',8)]:cases.append(test(fn+' error cleanup',fail=fn,expected_stage=stage,expected_status=0x55))
for fn,stage in [('ppl-empty',0x31),('ppl-prompts',0x32)]:
 cases.append(test(fn+' failure stops before CNC',fail=fn,expected_stage=stage,expected_status=0x55))
for fn,stage in [('lhs_CreateSpeechPAK',3),('ppl-empty',0x31),('ppl-prompts',0x32),('lhs_pakCreateCnc',4),('lhs_pakDevCreateDialog',8)]:
 cases.append(test(fn+' zero handle cannot report ready',fail=fn+'-null',expected_stage=stage,expected_status=7))
report={'scope':'Packaged ARM CE helper with explicit engine API fixtures only. Original assets read-only, writes confined to disposable __homebrew_test/NuanceInitProbe.txt, private callback handoff and failure cleanup tested; actual model initialization remains pending native runtime.','cases':cases}
(HERE/'init-validation.json').write_text(json.dumps(report,indent=2),encoding='utf-8');print(json.dumps(report,indent=2))
