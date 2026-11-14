"""Read-only inputs, CE ordinal maps and unwind-function seeds for this case."""
from pathlib import Path
import hashlib, json, struct, sys

ROOT = Path(__file__).resolve().parents[2]
OUT = Path(__file__).resolve().parent
sys.path.insert(0, str(ROOT / 'analysis/collector-tools'))
import pefile

FILES = ['My Device/DiskA/application/AV/LibMMCodec.dll', 'analysis/firmware/os-extracted/fs/Windows/saf7730wav.dll', 'analysis/firmware/os-extracted/fs/Windows/mcbsp.dll', 'analysis/firmware/os-extracted/fs/Windows/waveapi.dll']
ANCHORS = {}


def dump(path, value):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(value, indent=2), encoding='utf-8')

ordinal_maps = {}
for path in (ROOT/'analysis/firmware/os-extracted/fs/Windows').glob('*.dll'):
    try:
        pe = pefile.PE(str(path), fast_load=True)
        pe.parse_data_directories(directories=[pefile.DIRECTORY_ENTRY['IMAGE_DIRECTORY_ENTRY_EXPORT']])
        ordinal_maps[path.name.lower()] = {str(e.ordinal):e.name.decode(errors='replace') for e in getattr(getattr(pe,'DIRECTORY_ENTRY_EXPORT',None),'symbols',[]) if e.name}
    except pefile.PEFormatError:
        pass
for rel in FILES:
    path = ROOT/rel
    if not path.exists():
        raise FileNotFoundError(path)
    pe = pefile.PE(str(path))
    ordinal_maps[path.name.lower()] = {str(e.ordinal):e.name.decode(errors='replace') for e in getattr(getattr(pe,'DIRECTORY_ENTRY_EXPORT',None),'symbols',[]) if e.name}

manifest = []
for rel in FILES:
    path = ROOT/rel
    pe = pefile.PE(str(path))
    base = pe.OPTIONAL_HEADER.ImageBase
    sections = [{'name':s.Name.rstrip(b'\0').decode(), 'rva':hex(s.VirtualAddress), 'virtual_size':s.Misc_VirtualSize, 'raw_size':s.SizeOfRawData, 'executable':bool(s.Characteristics & 0x20000000)} for s in pe.sections]
    seeds = []
    for section in pe.sections:
        if section.Name.rstrip(b'\0') != b'.pdata': continue
        data = section.get_data()[:section.Misc_VirtualSize]
        for i in range(0,len(data)-7,8):
            start, packed = struct.unpack_from('<II',data,i)
            if not start: continue
            # CE packed pdata: low byte prologue, next 22 bits function length,
            # bit30 32-bit instruction flag. Preserve raw records for auditing.
            width = 4 if packed & (1<<30) else 2
            length = ((packed>>8)&0x3fffff)*width
            valid = any(s.Characteristics & 0x20000000 and base+s.VirtualAddress <= (start&~1) < base+s.VirtualAddress+s.Misc_VirtualSize for s in pe.sections)
            seeds.append({'address':hex(start&~1),'packed':hex(packed),'length':length,'thumb':width==2,'in_executable_section':valid,'name':ANCHORS.get(path.name,{}).get(format(start&~1,'x'))})
    imports = []
    for d in getattr(pe,'DIRECTORY_ENTRY_IMPORT',[]):
        dll = d.dll.decode()
        for item in d.imports:
            name = item.name.decode(errors='replace') if item.name else ordinal_maps.get(dll.lower(),{}).get(str(item.ordinal))
            imports.append({'dll':dll,'iat':hex(item.address),'ordinal':item.ordinal,'name':name,'resolved_from_local_exports':item.name is None and name is not None})
    exports = [{'ordinal':e.ordinal,'address':hex(base+e.address),'name':e.name.decode(errors='replace') if e.name else None} for e in getattr(getattr(pe,'DIRECTORY_ENTRY_EXPORT',None),'symbols',[])]
    item = {'name':path.name,'path':str(path.relative_to(ROOT)),'sha256':hashlib.sha256(path.read_bytes()).hexdigest(),'size':path.stat().st_size,'machine':hex(pe.FILE_HEADER.Machine),'image_base':hex(base),'entry':hex(base+pe.OPTIONAL_HEADER.AddressOfEntryPoint),'sections':sections,'imports':imports,'exports':exports,'unwind_records':len(seeds)}
    manifest.append(item)
    dump(OUT/'inputs'/f'{path.name}.json',item)
    dump(OUT/'seeds'/f'{path.name}.json',seeds)
dump(OUT/'manifest.json',{'inputs':manifest,'homebrew_target':'usb-sky-menu/source-safe-scene -> AzeraSafeMenu-v1/AzeraScene.dll','originals_modified':False,'physical_audio_verified':False})
dump(OUT/'ordinal-maps.json',ordinal_maps)
print('\n'.join(f"{m['name']}: {m['unwind_records']} unwind records, {len(m['imports'])} imports, SHA256 {m['sha256'][:12]}" for m in manifest))
