"""Build isolated CE HMI proxy and hash-gated derived owner; never install it."""
from pathlib import Path
import hashlib, json, re, struct, sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[2]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile

original=ROOT/'My Device/DiskA/application/BT/btNeoP.exe'
data=original.read_bytes()
assert hashlib.sha256(data).hexdigest()=='865589bf8d8014dbbde9c07253a125d4d368293c718197a70a4660971d31536b'
pe=pefile.PE(data=data)
dep=next(d for d in pe.DIRECTORY_ENTRY_IMPORT if d.dll.lower()==b'hmi.dll')
names=[i.name.decode() for i in dep.imports]
assert len(names)==21 and names[18]=='hmiGetMessage'
anchors=[0x1100c,0x65480,0x66734,0x69770,0x6d59c,0x69408,0x6dc3c,0x68ee0,0x88b04,0x8ea10,0x89a3c,0x89a98,0x88588,0x8eb98]
header=[f'#define AB_ANCHORS {len(anchors)}','static const AB_U32 ab_anchor_va[]={'+','.join(hex(v) for v in anchors)+'};',
        f'static const unsigned char ab_anchor_bytes[{len(anchors)}][32]={{']
header += ['{'+','.join(str(x) for x in pe.get_data(v-0x10000,32))+'},' for v in anchors]
header += ['};']
(HERE/'anchors.h').write_text('\n'.join(header)+'\n')
exports=names+['AbRequest']
extra=['.section .text.api,"ax",%progbits']
for index,name in enumerate(names):
    extra += [f'.global ab_hmi_{index}',f'.type ab_hmi_{index},%function',f'ab_hmi_{index}:',
              'push {r0-r3,r4,lr}',f'mov r0, #{index}','bl AbResolve','mov ip, r0',
              'pop {r0-r3,r4,lr}','bx ip']
extra += ['.section .data,"aw",%progbits','.balign 4','.global ab_import_names','ab_import_names:']
extra += [f'.long wide_{i}' for i in range(len(names))]
for i,name in enumerate(names):
    extra += ['.balign 2',f'wide_{i}:','.short '+','.join(str(ord(c)) for c in name)+',0']
extra += ['.section .idata,"aw",%progbits','.balign 4','export_directory:',
          '.long 0,0','.short 0,0',
          f'.long export_dllname-0x10000,1,{len(exports)},{len(exports)},export_funcs-0x10000,export_names-0x10000,export_ordinals-0x10000',
          'export_funcs:']
extra += [f'.long ab_hmi_{i}-0x10000' for i in range(len(names))]+['.long AbRequest-0x10000']
# PE name pointer table must be lexical, while ordinal indexes target original ordering.
extra += ['export_names:']+[f'.long export_name_{exports.index(n)}-0x10000' for n in sorted(exports)]
extra += ['export_ordinals:','.short '+','.join(str(exports.index(n)) for n in sorted(exports)),
          'export_dllname:','.asciz "ABH.dll"']
for i,name in enumerate(exports):extra += [f'export_name_{i}:',f'.asciz "{name}"']

template=(ROOT/'usb-sky-menu/source-safe-scene/build-plugin.py').read_text()
start=template.index("asm += ['.balign 4','export_directory:'")
end=template.index("(BUILD/'imports.s').write_text",start)
template=template[:start]+"asm += EXTRA_ASM\n\n"+template[end:]
template=template.replace("ROOT=Path(__file__).resolve().parents[2]",'ROOT=WORKSPACE_ROOT')
template=template.replace('SRC=Path(__file__).resolve().parent','SRC=PROTOTYPE_ROOT')
template=template.replace("OUT=Path(options.output_dir).resolve() if options.output_dir else SRC.parent/'AzeraSafeMenu-v1'","OUT=SRC/'candidate'")
template=template.replace("SRC/'plugin.c'","SRC/'owner.c'")
template=template.replace("OUT/'AzeraScene.dll'","OUT/'ABH.dll'")
template=template.replace("(OUT/'build-validation.json' if options.output_dir else SRC.parent/'safe-scene-build-validation.json')","(OUT/'bridge-build.json')")
template=template.replace("not w.startswith('Byte 0x00 makes up')", "not w.startswith('Byte 0x00 makes up') and w != 'Imported symbols contain entries typical of packed executables.'")
# Original template links at 0x10000. Retain relocations, load separately from owner
# in validation; CE DLL loader is responsible for normal runtime rebasing.
namespace={'__file__':str(HERE/'build.py'),'WORKSPACE_ROOT':ROOT,'PROTOTYPE_ROOT':HERE,'EXTRA_ASM':extra}
exec(compile(template,str(HERE/'build-derived-template.py'),'exec'),namespace)
candidate=HERE/'candidate';patched=bytearray(data)
offset=pe.get_offset_from_rva(dep.struct.Name)
assert patched[offset:offset+8]==b'HMI.dll\0'
patched[offset:offset+8]=b'ABH.dll\0'
assert sum(a!=b for a,b in zip(data,patched))==3
(candidate/'btNeoP.exe').write_bytes(patched)
proxy=pefile.PE(str(candidate/'ABH.dll'))
ce_exports={e.name.decode() for e in pefile.PE(str(ROOT/'analysis/firmware/os-extracted/fs/Windows/coredll.dll')).DIRECTORY_ENTRY_EXPORT.symbols if e.name}
for d in proxy.DIRECTORY_ENTRY_IMPORT:
    assert d.dll.lower()==b'coredll.dll'
    assert all(i.name.decode() in ce_exports for i in d.imports), 'Import absent from exact CE image'
assert {e.name.decode() for e in proxy.DIRECTORY_ENTRY_EXPORT.symbols}==set(exports)
parsed=pefile.PE(data=bytes(patched))
assert next(d for d in parsed.DIRECTORY_ENTRY_IMPORT if d.struct.Name==dep.struct.Name).dll==b'ABH.dll'
report={'original_sha256':hashlib.sha256(data).hexdigest(),'candidate_sha256':hashlib.sha256(patched).hexdigest(),
        'original_unchanged':original.read_bytes()==data,'changed_bytes':3,'patch':'HMI.dll import name -> ABH.dll',
        'proxy_exports':exports,'forward_target':r'\DiskA\Shared\hmi.dll','installed':False,
        'status':'isolated offline candidate; native CE loader/startup and hardware not verified'}
(candidate/'owner-build.json').write_text(json.dumps(report,indent=2)+'\n')
print('Created separate derived owner and 21-import HMI proxy')
