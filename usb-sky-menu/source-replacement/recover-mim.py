"""Produce annotated static evidence for retained MIM stream-driver boundaries."""
from pathlib import Path
import hashlib,json,struct,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile
from capstone import Cs,CS_ARCH_ARM,CS_MODE_ARM
from capstone.arm import ARM_OP_MEM,ARM_REG_PC
path=ROOT/'analysis/firmware/os-extracted/fs/Windows/omap2430_micommgr_cdp.dll'
pe=pefile.PE(str(path));base=pe.OPTIONAL_HEADER.ImageBase
maps=json.loads((ROOT/'analysis/bluetooth-re/ordinal-maps.json').read_text())
exports={e.name.decode():base+e.address for e in pe.DIRECTORY_ENTRY_EXPORT.symbols if e.name}
imports={i.address:d.dll.decode()+':'+(i.name.decode() if i.name else maps.get(d.dll.decode().lower(),{}).get(str(i.ordinal),'#'+str(i.ordinal))) for d in pe.DIRECTORY_ENTRY_IMPORT for i in d.imports}
md=Cs(CS_ARCH_ARM,CS_MODE_ARM);md.detail=True;md.skipdata=True
out=HERE/'build/mim-evidence';out.mkdir(parents=True,exist_ok=True)
names=('MIM_Open','MIM_Read','MIM_Write','MIM_PreClose','MIM_Close','MIM_IOControl')
for name in names:
 address=exports[name]
 upper=min([x for x in exports.values() if x>address]+[base+max(s.VirtualAddress+s.Misc_VirtualSize for s in pe.sections if s.Characteristics&0x20000000)])
 lines=[]
 for ins in md.disasm(pe.get_data(address-base,upper-address),address):
  comments=[]
  if ins.id:
   for op in ins.operands:
    if op.type==ARM_OP_MEM and op.mem.base==ARM_REG_PC:
     literal=ins.address+8+op.mem.disp
     value=struct.unpack('<I',pe.get_data(literal-base,4))[0]
     comments.append(f'literal {literal:08X}={value:08X} '+imports.get(value,''))
  lines.append(f'{ins.address:08X}: {ins.mnemonic:8} {ins.op_str}'+(' ; '+'; '.join(comments) if comments else ''))
 (out/(name+'.asm')).write_text('\n'.join(lines)+'\n')
report={'original':str(path.relative_to(ROOT)),'sha256':hashlib.sha256(path.read_bytes()).hexdigest(),
 'imageBase':hex(base),'exports':{n:hex(a) for n,a in exports.items()},'imports':{hex(a):n for a,n in imports.items()},
 'scope':'Static export-range disassembly including literal pools and intervening internal functions; boundaries require control-flow analysis',
 'directory':str(out),'physicalDeviceTested':False}
(out/'interface.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({'directory':str(out),'exports':report['exports'],'sha256':report['sha256']},indent=2))
