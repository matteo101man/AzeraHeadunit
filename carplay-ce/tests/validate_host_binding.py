"""Session-bound configuration handoff and retained CE resource ownership."""
from pathlib import Path
import contextlib,importlib.util,io,json,struct
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;OUT=HERE/'build/host-binding-tests';OUT.mkdir(parents=True,exist_ok=True)
spec=importlib.util.spec_from_file_location('policy',HERE/'tests/validate_app_control.py');base=importlib.util.module_from_spec(spec)
with contextlib.redirect_stdout(io.StringIO()):spec.loader.exec_module(base)
sources=[HERE/'host-config.c',HERE/'host-binding.c',HERE/'tests/host-binding-arm.c'];pins={str(p.relative_to(ROOT)):base.sha(p) for p in [*sources,HERE/'host-config.h',HERE/'host-binding.h',HERE/'app-control.h',HERE/'tests/host-config-arm.c',Path(__file__)]};objects=[]
for p in sources:
 obj=OUT/(p.stem+'.o');base.run([base.zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O2','-ffreestanding','-fno-builtin','-fshort-wchar','-I',HERE,'-c',p,'-o',obj]);objects.append(obj)
(OUT/'layout.ld').write_text((base.OUT/'layout.ld').read_text());base.run([base.zig,'build-exe',*objects,'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',OUT/'layout.ld','-fentry=Run','-femit-bin='+str(OUT/'harness.elf')])
u=base.Uc(base.UC_ARCH_ARM,base.UC_MODE_ARM);u.mem_map(0x10000,0x500000);u.mem_map(0x700000,0x100000)
with (OUT/'harness.elf').open('rb') as f:
 e=base.ELFFile(f);sym={s.name:s['st_value'] for s in e.get_section_by_name('.symtab').iter_symbols()}
 for s in e.iter_sections():
  if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS':u.mem_write(s['sh_addr'],s.data())
def put(n,p):u.mem_write(sym[n],struct.pack('<I',p) if isinstance(p,int) else bytes(p))
def raw(n,size):return bytes(u.mem_read(sym[n],size))
def word(n):return struct.unpack('<I',raw(n,4))[0]
def call(op):
 u.reg_write(base.UC_ARM_REG_R0,op);u.reg_write(base.UC_ARM_REG_SP,0x7ff000);u.reg_write(base.UC_ARM_REG_LR,0x500000);u.emu_start(sym['Run'],0x500000,count=10000000);assert u.reg_read(base.UC_ARM_REG_PC)==0x500000;return u.reg_read(base.UC_ARM_REG_R0)
def reset():
 put('config',bytes(448));put('reader',bytes(8));put('path','\\Private\0'.encode('utf-16-le')+bytes(422))
 for n,v in [('missing',0),('version',1),('enabled',1),('flags',3),('value_type',4),('value_bytes',4),('path_type',1),('path_bytes',18),('query_fail',0),('close_fail',0),('closes',0)]:put(n,v)
cases=[];assert call(5)==464 and call(6)==24
reset();assert call(0)==0 and call(2)==5 and raw('copied',448)==bytes(448)
cases.append('absent publisher returns no configuration, keys or fallback directory')
reset();assert call(0)==0 and call(1)==0 and call(2)==0 and raw('copied',448)==raw('config',448) and word('gate_held')==0
put('session',72);assert call(2)==2 and raw('copied',448)==bytes(448)
cases.append('enabled configuration copies only to its exact resident generation')
reset();assert call(0)==0;put('config',bytes(448));assert call(1)==0 and call(2)==5 and raw('copied',448)==bytes(448)
cases.append('disabled host cannot supply an enabled configuration')
reset();assert call(0)==0 and call(1)==0;put('wait_result',258);assert call(2)==3 and word('gate_held')==0
put('wait_result',128);assert call(2)==2 and word('gate_held')==0;put('wait_result',0)
cases.append('contended or abandoned gate denies configuration and releases acquired ownership')
assert call(2)==0;put('release_fail',1);assert call(2)==3 and raw('copied',448)==bytes(448) and word('gate_held')==1
assert call(4)==3;put('release_fail',0);assert call(4)==0 and word('gate_held')==0
cases.append('failed gate release suppresses copied output and retains ownership for cleanup')
reset();assert call(0)==0 and call(1)==0 and call(2)==0;put('unmap_fail',1);assert call(3)==3 and raw('descriptor',464)==bytes(464) and word('publisher')!=0
assert call(2)==5;put('unmap_fail',0);assert call(3)==0
put('handle_fail',1);assert call(4)==3 and word('borrower')!=0;put('handle_fail',0);assert call(4)==0
cases.append('publisher withdraws configuration before handle retirement; failed unmap/close retain retryable resources')
reset();assert call(0)==0 and call(1)==0 and call(2)==0 and call(3)==0
put('session',72);assert call(1)==0;put('session',71);assert call(2)==2;put('session',72);assert call(2)==0
cases.append('a retained borrower mapping cannot reuse configuration across publisher replacement')
for offset,value in [(0,1),(4,460),(8,2),(12,0),(16,2),(20,4)]:
 reset();assert call(0)==0 and call(1)==0;u.mem_write(sym['descriptor']+offset,struct.pack('<I',value));assert call(2)==5 and raw('copied',448)==bytes(448)
cases.append('malformed descriptor size, version, session, enable and backend flags fail closed')
report=dict(passed=True,compiledARM=True,groups=len(cases),checks=cases,sourceSHA256=pins,armSHA256=base.sha(OUT/'harness.elf'),descriptorBytes=464,bindingContextBytes=24,containsIdentityKeys=False,nativeCETested=False)
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
