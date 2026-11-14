"""Read-only inventory and static PE inspection of the supplied Azera backup."""
from pathlib import Path
import hashlib, json, re
import pefile

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / 'My Device'
OUT = Path(__file__).resolve().parent
OUT.mkdir(exist_ok=True)
inventory, binaries, hits = [], [], []
pattern = re.compile(r'update|upgrade|recover|flash|diskb|diska|nk\.bin|eboot|micom|checksum|crc|signature|manifest|\.zip|\.cab|\.dll|\.exe|protect', re.I)
for path in sorted(SOURCE.rglob('*')):
    if not path.is_file():
        continue
    rel = str(path.relative_to(SOURCE))
    digest = hashlib.sha256()
    with path.open('rb') as stream:
        for chunk in iter(lambda: stream.read(1024*1024), b''):
            digest.update(chunk)
    inventory.append(dict(path=rel, size=path.stat().st_size, sha256=digest.hexdigest()))
    if path.suffix.lower() not in ('.exe', '.dll', '.bin', '.xml', '.inf'):
        continue
    data = path.read_bytes()
    strings = []
    for encoding, regex in [('ascii',rb'[\x20-\x7e]{5,}'), ('utf16le',rb'(?:[\x20-\x7e]\x00){5,}')]:
        for match in re.finditer(regex, data):
            value = match.group().decode('utf-16le' if encoding=='utf16le' else 'ascii')
            strings.append(dict(offset=hex(match.start()), encoding=encoding, text=value))
            if pattern.search(value):
                hits.append(dict(path=rel, **strings[-1]))
    if data[:2] != b'MZ':
        continue
    pe = pefile.PE(data=data)
    info = dict(path=rel, sha256=digest.hexdigest(), machine=hex(pe.FILE_HEADER.Machine),
        subsystem=pe.OPTIONAL_HEADER.Subsystem, os_version=[pe.OPTIONAL_HEADER.MajorOperatingSystemVersion,pe.OPTIONAL_HEADER.MinorOperatingSystemVersion],
        subsystem_version=[pe.OPTIONAL_HEADER.MajorSubsystemVersion,pe.OPTIONAL_HEADER.MinorSubsystemVersion],
        imagebase=hex(pe.OPTIONAL_HEADER.ImageBase), entry=hex(pe.OPTIONAL_HEADER.AddressOfEntryPoint),
        security_directory_size=pe.OPTIONAL_HEADER.DATA_DIRECTORY[4].Size,
        sections=[dict(name=s.Name.rstrip(b'\0').decode(),rva=hex(s.VirtualAddress),raw=hex(s.PointerToRawData),size=s.SizeOfRawData,entropy=round(s.get_entropy(),2)) for s in pe.sections],
        imports=[dict(dll=d.dll.decode(),functions=[dict(name=i.name.decode() if i.name else '#'+str(i.ordinal),iat=hex(i.address)) for i in d.imports]) for d in getattr(pe,'DIRECTORY_ENTRY_IMPORT',[])],
        exports=[dict(name=e.name.decode() if e.name else None,rva=hex(e.address),ordinal=e.ordinal) for e in getattr(getattr(pe,'DIRECTORY_ENTRY_EXPORT',None),'symbols',[])])
    binaries.append(info)
    (OUT/(path.name+'.strings.json')).write_text(json.dumps(strings,indent=2),encoding='utf-8')
for filename,content in [('inventory-sha256.json',inventory),('pe-inventory.json',binaries),('update-string-hits.json',hits)]:
    (OUT/filename).write_text(json.dumps(content,indent=2),encoding='utf-8')
print(f'Hashed {len(inventory)} files; parsed {len(binaries)} PE binaries; found {len(hits)} candidate strings.')
for info in binaries:
    if Path(info['path']).name in ['Gen20_update_ver7.exe','UComH_New.exe','LibSystem.dll','HMA2Navi.exe']:
        print(info['path'], 'machine='+info['machine'], 'subsystem='+str(info['subsystem']), 'imports='+str(sum(len(d['functions']) for d in info['imports'])))
