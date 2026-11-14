"""Build the private preserved-DDI guest bootstrap; never run the emulator."""
from pathlib import Path
import re, struct, subprocess, sys, hashlib, json
ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'analysis'/'collector-tools'))
from elftools.elf.elffile import ELFFile
import pefile
SRC=Path(__file__).resolve().parent
source=SRC/'private'/'brightness-bootstrap.c'
BUILD=SRC/'build'/'brightness-bootstrap'; BUILD.mkdir(parents=True,exist_ok=True)
ZIG=ROOT/'analysis'/'collector-tools'/'ziglang'/'zig.exe'
BASE=0x10000
def align(n,a):return (n+a-1)&~(a-1)
def source_tree(path,seen=None):
    seen=set() if seen is None else seen
    path=path.resolve()
    if path in seen:return ''
    seen.add(path);text=path.read_text()
    for include in re.findall(r'^#include "([^"]+)"',text,re.M):
        text+='\n'+source_tree(path.parent/include,seen)
    return text
included=set();combined_source=source_tree(source,included)
source_hashes={str(p.relative_to(SRC)).replace('\\','/'):hashlib.sha256(p.read_bytes()).hexdigest() for p in included}
names=re.findall(r'extern\s+[^;\n]*?\b(\w+)\s*\(',combined_source)
names=list(dict.fromkeys(names))
asm=['.syntax unified','.arm','.section .text.api,"ax",%progbits']
for i,name in enumerate(names):
    asm += [f'.global {name}',f'.type {name},%function',f'{name}:',f'ldr ip, =iat_{i}','ldr ip, [ip]','bx ip','.ltorg']
asm += ['.section .idata,"aw",%progbits','.balign 8','imports:',
        '.long ilt-0x10000,0,0,dllname-0x10000,iat-0x10000','.long 0,0,0,0,0','ilt:']
asm += [f'.long hint_{i}-0x10000' for i in range(len(names))]+['.long 0','iat:']
for i in range(len(names)):asm += [f'iat_{i}:',f'.long hint_{i}-0x10000']
asm += ['.long 0','dllname:','.asciz "k.coredll.dll"']
for i,name in enumerate(names):asm += ['.balign 2',f'hint_{i}:','.short 0',f'.asciz "{name}"']
(BUILD/'imports.s').write_text('\n'.join(asm)+'\n')
(BUILD/'layout.ld').write_text('''ENTRY(CollectorEntry)
SECTIONS {
 . = 0x11000;
 .text : { *(.text*) *(.rodata*) }
 . = ALIGN(4096);
 .data : { *(.data*) }
 .bss : { *(.bss*) *(COMMON) }
 . = ALIGN(4096);
 .idata : { *(.idata) }
 /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) *(.comment*) *(.note*) }
}
''')
common=[str(ZIG),'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm']
def command(args):
    r=subprocess.run(args,cwd=BUILD,capture_output=True,text=True)
    if r.returncode:raise RuntimeError(r.stdout+r.stderr)
    if r.stderr:print(r.stderr)
command(common+['-O1','-ffreestanding','-fshort-wchar','-fno-builtin','-fno-pic','-fno-stack-protector','-fno-unwind-tables','-fno-asynchronous-unwind-tables','-c',str(source),'-o','collector.o'])
command(common+['-c','imports.s','-o','imports.o'])
command([str(ZIG),'build-exe','collector.o','imports.o','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T','layout.ld','--emit-relocs','-femit-bin=collector.elf','-fentry=CollectorEntry'])
with (BUILD/'collector.elf').open('rb') as f:
    elf=ELFFile(f);syms=elf.get_section_by_name('.symtab')
    unresolved=[s.name for s in syms.iter_symbols() if s['st_shndx']=='SHN_UNDEF' and s.name]
    assert not unresolved,unresolved
    sections=[]
    for name,flags in [('.text',0x60000020),('.data',0xc0000040),('.idata',0xc0000040)]:
        sec=elf.get_section_by_name(name);data=sec.data();vs=sec['sh_size']
        if name=='.data':
            bss=elf.get_section_by_name('.bss')
            vs=max(vs,bss['sh_addr']+bss['sh_size']-sec['sh_addr'])
        sections.append(dict(name=name,rva=sec['sh_addr']-BASE,data=data,vs=vs,flags=flags))
    relocs=[];types={}
    for sec in elf.iter_sections():
        if sec['sh_type']!='SHT_REL':continue
        target=elf.get_section(sec['sh_info'])
        if not target['sh_flags'] & 2:continue # Debug metadata is not loaded into the PE.
        if target.name=='.idata':continue # These entries are RVAs, never relocate them.
        assert target.name in ('.text','.data'),target.name
        for r in sec.iter_relocations():
            t=r['r_info_type'];types[t]=types.get(t,0)+1
            if t==2:
                assert target['sh_addr'] <= r['r_offset'] < target['sh_addr']+target['sh_size']
                relocs.append(r['r_offset']-BASE) # R_ARM_ABS32 -> PE HIGHLOW
            elif t not in (0,3,28,29):raise ValueError(f'Unsupported relocation {t} at {r["r_offset"]:#x}')
    entry=elf.header['e_entry']-BASE
relocdata=b''
for page in sorted({x&~4095 for x in relocs}):
    values=[0x3000|(x&4095) for x in sorted(set(relocs)) if x&~4095==page]
    if len(values)&1:values.append(0)
    relocdata+=struct.pack('<II',page,8+len(values)*2)+struct.pack('<'+'H'*len(values),*values)
last=sections[-1];rrva=align(last['rva']+last['vs'],4096)
sections.append(dict(name='.reloc',rva=rrva,data=relocdata,vs=len(relocdata),flags=0x42000040))
headersize=align(0x80+24+224+len(sections)*40,512)
rawpos=headersize
for sec in sections:
    sec['raw']=rawpos;sec['rawsize']=align(len(sec['data']),512);rawpos+=sec['rawsize']
header=bytearray(headersize);header[:2]=b'MZ';struct.pack_into('<I',header,0x3c,0x80)
header[0x80:0x84]=b'PE\0\0'
struct.pack_into('<HHIIIHH',header,0x84,0x1c2,len(sections),0,0,0,224,0x102)
o=0x98;struct.pack_into('<HBBIIIIII',header,o,0x10b,1,0,sections[0]['rawsize'],sum(s['rawsize'] for s in sections[1:]),0,entry,sections[0]['rva'],sections[1]['rva'])
struct.pack_into('<III',header,o+28,BASE,4096,512)
struct.pack_into('<HHHHHH',header,o+40,4,0,1,0,4,2)
struct.pack_into('<IIII',header,o+52,0,align(rrva+len(relocdata),4096),headersize,0)
struct.pack_into('<HH',header,o+68,9,0)
struct.pack_into('<IIIIII',header,o+72,0x100000,0x10000,0x100000,0x1000,0,16)
idata=sections[2];struct.pack_into('<II',header,o+96+8,idata['rva'],40)
struct.pack_into('<II',header,o+96+5*8,rrva,len(relocdata))
for i,sec in enumerate(sections):
    pos=o+224+i*40;header[pos:pos+8]=sec['name'].encode().ljust(8,b'\0')
    struct.pack_into('<IIIIIIHHI',header,pos+8,sec['vs'],sec['rva'],sec['rawsize'],sec['raw'],0,0,0,0,sec['flags'])
image=bytes(header)+b''.join(s['data'].ljust(s['rawsize'],b'\0') for s in sections)
exe=BUILD/'brightness-bootstrap.exe';exe.write_bytes(image)
pe=pefile.PE(data=image)
assert pe.FILE_HEADER.Machine==0x1c2 and pe.OPTIONAL_HEADER.Subsystem==9
actual=[x.name.decode() for d in pe.DIRECTORY_ENTRY_IMPORT for x in d.imports]
assert actual==names,(actual,names)
assert len(pe.DIRECTORY_ENTRY_IMPORT)==1 and pe.DIRECTORY_ENTRY_IMPORT[0].dll.lower()==b'k.coredll.dll'
parsed=[e.rva for b in pe.DIRECTORY_ENTRY_BASERELOC for e in b.entries if e.type==3]
assert sorted(parsed)==sorted(set(relocs))
assert not [w for w in pe.get_warnings() if w.startswith('Invalid') or w.startswith('Corrupt')], pe.get_warnings()
assert all(hashlib.sha256((SRC/name).read_bytes()).hexdigest()==digest for name,digest in source_hashes.items()),'Source changed during build'
report=dict(file=str(exe),bytes=len(image),sha256=hashlib.sha256(image).hexdigest(),sourceFilesSHA256=source_hashes,machine='ARM/Thumb interworking 0x1c2',subsystem='Windows CE GUI 9',entry=hex(BASE+entry),imports=names,highlow_relocations=len(parsed),elf_relocation_types=types,device_tested=False,privateFixture=True,originalDDIEntryPatchVA="0xc08e391c",originalDDIEntryPatchBytes=8,originalEnableTarget="0xc08f3714")
(BUILD/'brightness-bootstrap-build-validation.json').write_text(json.dumps(report,indent=2)+'\n')
rom=pefile.PE(str(ROOT/'analysis/firmware/os-extracted/fs/Windows/k.coredll.dll'))
exports={e.name.decode() for e in rom.DIRECTORY_ENTRY_EXPORT.symbols if e.name}
missing=sorted(set(names)-exports)
assert not missing,missing
report['originalROMImportsVerified']=True
report['kernelContextImports']='k.coredll.dll'
body=ROOT/'analysis/emulator-tools/cerf-6.7/ce_apps/arm_thumb/cerf_guest.dll'
body_pe=pefile.PE(str(body))
body_imports=[i.name.decode() for d in body_pe.DIRECTORY_ENTRY_IMPORT for i in d.imports]
assert all(d.dll.lower()==b'coredll.dll' for d in body_pe.DIRECTORY_ENTRY_IMPORT)
assert not sorted(set(body_imports)-exports)
report['prebuiltBodySHA256']=hashlib.sha256(body.read_bytes()).hexdigest()
report['prebuiltBodyImportsVerifiedAgainstKernelCoredll']=body_imports
report['originalKernelCoredllSHA256']=hashlib.sha256((ROOT/'analysis/firmware/os-extracted/fs/Windows/k.coredll.dll').read_bytes()).hexdigest()
report['takeoverEnabled']=False
(BUILD/'brightness-bootstrap-build-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({'file':str(exe),'bytes':len(image),'imports':len(names),'originalROMImportsVerified':True,'takeoverEnabled':False},indent=2))
