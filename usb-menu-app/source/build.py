"""Build optional ARM CE MatMessage.dll with its verified OEM export name."""
from pathlib import Path
import subprocess,sys,json,pefile
ROOT=Path(__file__).resolve().parents[2];SRC=Path(__file__).resolve().parent
template=(ROOT/'usb-collector/source/build.py').read_text()
code=template.replace("(SRC/'collector.c')","(SRC/'plugin.c')").replace('CollectorEntry','DllEntry')
code=code.replace("OUT=SRC.parent/'AzeraCollector'","OUT=SRC.parent/'AzeraMenuApp'").replace("exe=OUT/'AzeraCollector.exe'","exe=OUT/'MatMessage.dll'")
code=code.replace("asm += ['.section .idata", "asm += ['.section .idata",1)
exportasm="""
asm += ['.balign 4','export_directory:',
 '.long 0,0','.short 0,0','.long export_dllname-0x10000,1,1,1,export_funcs-0x10000,export_names-0x10000,export_ordinals-0x10000',
 'export_funcs:','.long MatM_WndProc-0x10000','export_names:','.long export_name-0x10000',
 'export_ordinals:','.short 0','export_dllname:','.asciz "MatMessage.dll"','export_name:','.asciz "MatM_WndProc"']
"""
code=code.replace("(BUILD/'imports.s').write_text",exportasm+"\n(BUILD/'imports.s').write_text")
code=code.replace("entry=elf.header['e_entry']-BASE","entry=elf.header['e_entry']-BASE\n    export_rva=next(s['st_value']-BASE for s in syms.iter_symbols() if s.name=='export_directory')")
code=code.replace('224,0x102)','224,0x2102)')
code=code.replace("idata=sections[2];", "struct.pack_into('<II',header,o+96,export_rva,40)\nidata=sections[2];")
code=code.replace("assert not pe.get_warnings(),pe.get_warnings()","warnings=[w for w in pe.get_warnings() if not w.startswith('Byte 0x00 makes up')]; assert not warnings,warnings\nassert [(s.name,s.ordinal) for s in pe.DIRECTORY_ENTRY_EXPORT.symbols]==[(b'MatM_WndProc',1)]\nassert pe.FILE_HEADER.Characteristics & 0x2000")
runner=SRC/'build-one.py';runner.write_text(code)
subprocess.run([sys.executable,str(runner)],check=True);runner.unlink()
p=SRC.parent/'build-validation.json';report=json.loads(p.read_text());exports={x['name'] for x in json.loads((ROOT/'analysis/firmware/coredll-exports.json').read_text())}
assert not set(report['imports'])-exports
report.update(all_imports_present_in_device_coredll=True,exports=['MatM_WndProc'],artifact_type='ARM CE DLL')
p.write_text(json.dumps(report,indent=2)+'\n')
