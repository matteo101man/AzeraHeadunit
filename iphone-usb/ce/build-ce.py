"""Reuse the proven local CE PE packer, with isolated inputs and output paths.
Builds ARM code and verifies every named import against the original ROM.
Does not register or install the driver.
"""
from pathlib import Path
import json,re,sys,hashlib
import pefile

HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[1]
OUT=HERE.parent/'dist';OUT.mkdir(exist_ok=True)
TEMPLATE=(ROOT/'usb-sky-menu/source-safe-loader/build-plugin.py').read_text()
export_start=TEMPLATE.index("asm += ['.balign 4','export_directory:'")
export_end=TEMPLATE.index("(BUILD/'imports.s').write_text",export_start)
rom=pefile.PE(str(ROOT/'analysis/firmware/os-extracted/fs/Windows/coredll.dll'))
available={e.name.decode() for e in rom.DIRECTORY_ENTRY_EXPORT.symbols if e.name}
reports=[]
for source,output,entry,exports in [
    ('driver.c','AzeraIPhone.dll','DllEntry',['USBDeviceAttach']),
    ('diagnostic.c','AzeraIPhoneTest.exe','PhoneDiagnosticEntry',[]),
    ('register.c','AzeraIPhoneRegister.exe','PhoneRegisterEntry',[]),
]:
    build=HERE/'build'/Path(source).stem;build.mkdir(parents=True,exist_ok=True)
    combined=(HERE/'ce_abi.h').read_text(encoding='utf-8')+'\n'+(HERE/source).read_text(encoding='utf-8')
    if source=='diagnostic.c':combined+='\n'+(HERE/'ui.h').read_text(encoding='utf-8')
    names=list(dict.fromkeys(re.findall(r'extern\s+[^;\n]*?\b(\w+)\s*\(',combined)))
    missing=set(names)-available
    if missing:raise RuntimeError(f'Unresolved original CE imports: {missing}')
    exports=sorted(exports)
    if exports:
        rows=['.balign 4','export_directory:','.long 0,0','.short 0,0',
              f'.long export_dllname-0x10000,1,{len(exports)},{len(exports)},export_funcs-0x10000,export_names-0x10000,export_ordinals-0x10000',
              'export_funcs:']
        rows += [f'.long {e}-0x10000' for e in exports]+['export_names:']
        rows += [f'.long export_name_{i}-0x10000' for i in range(len(exports))]+['export_ordinals:']
        rows += [f'.short {i}' for i in range(len(exports))]+['export_dllname:',f'.asciz "{output}"']
        for i,e in enumerate(exports):rows += [f'export_name_{i}:',f'.asciz "{e}"']
        export_code='asm += '+repr(rows)+'\n\n'
    else:export_code="asm += ['export_directory:','.long 0']\n\n"
    code=TEMPLATE[:export_start]+export_code+TEMPLATE[export_end:]
    code=code.replace('ROOT=Path(__file__).resolve().parents[2]',f'ROOT=Path({str(ROOT)!r})')
    code=code.replace('SRC=Path(__file__).resolve().parent',f'SRC=Path({str(HERE)!r})')
    code=code.replace("BUILD=SRC/'build'; BUILD.mkdir(exist_ok=True)",f'BUILD=Path({str(build)!r})')
    code=code.replace("OUT=ROOT/'usb-sky-menu/AzeraSafeMenu-v1';OUT.mkdir(exist_ok=True)",f'OUT=Path({str(OUT)!r})')
    first=code.index('names=re.findall(');last=code.index("asm=['.syntax",first)
    code=code[:first]+'names='+repr(names)+'\n'+code[last:]
    code=code.replace("SRC/'plugin.c'",f"SRC/{source!r}")
    code=code.replace('DllEntry',entry)
    code=code.replace('.data : { *(.data*) }','.data : { LONG(0); *(.data*) }')
    code=code.replace("vs=max(vs,bss['sh_addr']+bss['sh_size']-sec['sh_addr'])","vs=max(vs,bss['sh_addr']+bss['sh_size']-sec['sh_addr']) if bss else vs")
    code=code.replace("OUT/'MatMessage.dll'",f'OUT/{output!r}')
    # Rewrite packer report location; never touch a release validation report.
    code=re.sub(r"\(SRC\.parent/[^\n]*?\)\.write_text",f"(OUT/{(output+'.build.json')!r}).write_text",code)
    if not exports:
        code=code.replace('0x2102','0x102')
        code=code.replace("struct.pack_into('<II',header,o+96,export_rva,40)","struct.pack_into('<II',header,o+96,0,0)")
    if source=='driver.c':code=code.replace("'collector.o','imports.o','-target'","'collector.o','imports.o',"+repr(str(ROOT/'carplay-ce/build/crypto/libazera-crypto.a'))+",'-target'")
    # Original template has a one-export assertion for its own plugin.
    code=re.sub(r'^assert .*DIRECTORY_ENTRY_EXPORT.*$', '', code,flags=re.M)
    exec(compile(code,str(build/'packer.py'),'exec'),{'__file__':str(HERE/'build-ce.py')})
    image=(OUT/output).read_bytes();pe=pefile.PE(data=image)
    actual=[e.name.decode() for e in pe.DIRECTORY_ENTRY_EXPORT.symbols] if hasattr(pe,'DIRECTORY_ENTRY_EXPORT') else []
    assert actual==exports,(actual,exports)
    reports.append({'file':output,'sha256':hashlib.sha256(image).hexdigest(),'bytes':len(image),'exports':actual,'imports_resolve_in_original_rom':True,'physical_tested':False})
(OUT/'ce-build-summary.json').write_text(json.dumps(reports,indent=2))
print(json.dumps(reports,indent=2))
