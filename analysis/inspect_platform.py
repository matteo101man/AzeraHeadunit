"""Read-only inspection of the collector output; never executes device binaries."""
from pathlib import Path
import json,re,hashlib,struct,collections
import pefile
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'analysis';SRC=ROOT/'Azera-platform-backup'/'Run00000001'
text=(SRC/'report.txt').read_text(encoding='utf-16')
entries=[];key='';errors=[];stores=[];parts=[]
for line in text.splitlines():
    if line.startswith('[HKLM\\'):key=line[1:-1]
    m=re.match(r'(.*?) type=0x([0-9A-F]+) data=([0-9A-F]*)$',line)
    if m:
        name,typ,data=m.groups();typ=int(typ,16);raw=bytes.fromhex(data)
        value=raw.decode('utf-16le').rstrip('\0').split('\0') if typ==7 else raw.decode('utf-16le').rstrip('\0') if typ in (1,2) else struct.unpack('<I',raw)[0] if typ==4 and len(raw)==4 else data
        entries.append(dict(key=key,name=name,type=typ,value=value))
    if 'FAILED' in line or 'INCOMPLETE' in line or 'SKIPPED' in line:errors.append(line)
    if line.startswith('STOREINFO raw'):stores.append(bytes.fromhex(line.split('=')[1]))
    if line.startswith('PARTINFO raw'):parts.append(bytes.fromhex(line.split('=')[1]))
(OUT/'platform-registry.json').write_text(json.dumps(entries,indent=2)+'\n')
(OUT/'platform-registry-readable.txt').write_text('\n'.join(f"{x['key']} | {x['name']} = {x['value']}" for x in entries)+'\n')
inventory=[];binaries=[]
for path in sorted(SRC.rglob('*')):
    if not path.is_file():continue
    data=path.read_bytes();inventory.append(dict(path=str(path.relative_to(SRC)),bytes=len(data),sha256=hashlib.sha256(data).hexdigest()))
    if path.suffix.lower() not in ('.dll','.exe'):continue
    strings=[]
    for enc,pat in [('ascii',rb'[\x20-\x7e]{5,}'),('utf16le',rb'(?:[\x20-\x7e]\x00){5,}')]:
        strings.extend(dict(offset=hex(m.start()),encoding=enc,text=m.group().decode('utf-16le' if enc=='utf16le' else 'ascii')) for m in re.finditer(pat,data))
    (OUT/(path.name+'.strings.json')).write_text(json.dumps(strings,indent=2)+'\n')
    try:pe=pefile.PE(data=data)
    except pefile.PEFormatError:continue
    exports=[dict(name=s.name.decode(errors='replace') if s.name else None,ordinal=s.ordinal,address=hex(pe.OPTIONAL_HEADER.ImageBase+s.address)) for s in getattr(getattr(pe,'DIRECTORY_ENTRY_EXPORT',None),'symbols',[])]
    imports=[dict(dll=d.dll.decode(),symbols=[i.name.decode() if i.name else '#'+str(i.ordinal) for i in d.imports]) for d in getattr(pe,'DIRECTORY_ENTRY_IMPORT',[])]
    binaries.append(dict(name=path.name,machine=hex(pe.FILE_HEADER.Machine),bytes=len(data),imagebase=hex(pe.OPTIONAL_HEADER.ImageBase),exports=exports,imports=imports))
    if path.name in ('moviDisk.dll','AComH_New.exe'):(OUT/'samples'/path.name).write_bytes(data)
(OUT/'platform-inventory.json').write_text(json.dumps(inventory,indent=2)+'\n')
(OUT/'platform-pe.json').write_text(json.dumps(binaries,indent=2)+'\n')
(OUT/'platform-copy-errors.txt').write_text('\n'.join(errors)+'\n')
print('Files:',len(inventory),'Bytes:',sum(x['bytes'] for x in inventory),'Registry values:',len(entries),'PE files:',len(binaries))
print('Copy error codes:',dict(collections.Counter(re.findall(r'error=(0x[0-9A-F]+)', '\n'.join(errors)))))
print('Startup:',[x for x in entries if x['key']=='HKLM\\Init'])
print('Storage registry:',[x for x in entries if 'movi' in str(x).lower()])
for b in binaries:
    if b['name']=='moviDisk.dll':print('moviDisk:',json.dumps(b))
for i,s in enumerate(stores):print('Store',i,s[4:20].decode('utf-16le').rstrip('\0'),s[20:84].decode('utf-16le').rstrip('\0'))
for i,p in enumerate(parts):print('Partition',i,p[4:68].decode('utf-16le').rstrip('\0'),p[68:132].decode('utf-16le').rstrip('\0'),p[132:260].decode('utf-16le').rstrip('\0'))
