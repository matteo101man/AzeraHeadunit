"""Bounded CE registry configuration, default-off and retained-close behavior."""
from pathlib import Path
import contextlib,importlib.util,io,json,struct
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;OUT=HERE/'build/host-config-tests';OUT.mkdir(parents=True,exist_ok=True)
spec=importlib.util.spec_from_file_location('policy',HERE/'tests/validate_app_control.py');base=importlib.util.module_from_spec(spec)
with contextlib.redirect_stdout(io.StringIO()):spec.loader.exec_module(base)
sources=[HERE/'host-config.c',HERE/'tests/host-config-arm.c'];pins={str(p.relative_to(ROOT)):base.sha(p) for p in [*sources,HERE/'host-config.h',Path(__file__)]};objects=[]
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
cases=[];assert call(3)==448
reset();put('missing',2);assert call(0)==0 and raw('config',448)==bytes(448) and word('closes')==0
cases.append('missing key produces disabled configuration without writes or fallback paths')
reset();assert call(0)==0 and word('closes')==1 and raw('reader',4)==bytes(4) and call(2)==1
cases.append('valid typed enabled configuration accepts its bounded absolute private-store path and closes the key')
for n,v in [('version',2),('enabled',2),('flags',4),('flags',1),('value_type',1),('value_bytes',3)]:
 reset();put(n,v);assert call(0)==1 and raw('config',448)==bytes(448) and word('closes')==1
cases.append('unknown version, invalid enable/backend bits and malformed DWORD types/sizes fail closed')
for text in ['Private','\\\\server\\x','\\Private\\..','\\Private.','\\Private ','\\Private\\','\\Private\\\\X','\\Private/X','\\Private:X']:
 reset();data=(text+'\0').encode('utf-16-le');put('path',data);put('path_bytes',len(data));assert call(0)==1,text
cases.append('relative, UNC, traversal, empty/trailing components and unsafe separators are rejected')
for n,v in [('path_type',4),('path_bytes',1),('path_bytes',441),('path_bytes',16)]:
 reset();put(n,v);assert call(0) in [1,2] and raw('config',448)==bytes(448)
reset();put('path','\\Pr\0ivate\0'.encode('utf-16-le'));put('path_bytes',20);assert call(0)==1
cases.append('odd, oversized, unterminated, embedded-NUL and mistyped strings cannot supply a truncated directory')
reset();put('missing',5);assert call(0)==2 and raw('config',448)==bytes(448)
reset();put('query_fail',5);assert call(0)==2 and word('closes')==1 and raw('config',448)==bytes(448)
cases.append('registry access failures retain disabled output and retire the opened key')
reset();put('close_fail',5);assert call(0)==2 and word('reader')==100 and raw('config',448)==bytes(448);assert call(0)==1;put('close_fail',0);assert call(1)==0 and word('reader')==0
cases.append('failed registry close retains the handle and refuses reuse until cooperative cleanup succeeds')
report=dict(passed=True,compiledARM=True,groups=len(cases),checks=cases,sourceSHA256=pins,armSHA256=base.sha(OUT/'harness.elf'),configBytes=448,defaultEnabled=False,automaticProvisioning=False,nativeCETested=False)
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
