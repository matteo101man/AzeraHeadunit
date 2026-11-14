"""Inspect original CE USB enumeration; read-only input, isolated Ghidra project."""
from pathlib import Path
import hashlib,json,os,shutil,struct,subprocess,sys
ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile
HERE=Path(__file__).resolve().parent/'ce-musbhcd'
for name in ['inputs','seeds','scripts','projects','logs']:(HERE/name).mkdir(parents=True,exist_ok=True)
original=ROOT/'analysis/firmware/os-extracted/fs/Windows/musbhcd.dll'
pe=pefile.PE(str(original));base=pe.OPTIONAL_HEADER.ImageBase
maps=json.loads((ROOT/'analysis/bluetooth-re/ordinal-maps.json').read_text())
(HERE/'ordinal-maps.json').write_text(json.dumps(maps))
seeds=[]
for sec in pe.sections:
 if sec.Name.rstrip(b'\0')!=b'.pdata':continue
 data=sec.get_data()[:sec.Misc_VirtualSize]
 for pos in range(0,len(data)-7,8):
  start,packed=struct.unpack_from('<II',data,pos)
  if not start:continue
  valid=any(s.Characteristics&0x20000000 and base+s.VirtualAddress <= (start&~1) < base+s.VirtualAddress+s.Misc_VirtualSize for s in pe.sections)
  seeds.append(dict(address=hex(start&~1),thumb=not bool(packed&1<<30),in_executable_section=valid,name=None))
imports=[]
for dll in pe.DIRECTORY_ENTRY_IMPORT:
 for item in dll.imports:
  name=item.name.decode() if item.name else maps.get(dll.dll.decode().lower(),{}).get(str(item.ordinal))
  imports.append(dict(iat=hex(item.address),name=name))
meta=dict(path=str(original.relative_to(ROOT)),sha256=hashlib.sha256(original.read_bytes()).hexdigest(),imageBase=hex(base),imports=imports)
(HERE/'inputs/musbhcd.dll.json').write_text(json.dumps(meta,indent=2))
(HERE/'seeds/musbhcd.dll.json').write_text(json.dumps(seeds,indent=2))
for name in ['SeedCeFunctions.java','ExportCeCorpus.java']:shutil.copyfile(ROOT/'analysis/bluetooth-re'/name,HERE/'scripts'/name)
tool=ROOT/'analysis/bluetooth-re/tools/ghidra_12.1.4_PUBLIC/support/analyzeHeadless.bat'
env=os.environ.copy();env['JAVA_HOME']=r'C:\Program Files\Microsoft\jdk-21.0.12.101-hotspot';env['GHIDRA_HEADLESS_MAXMEM']='2G'
cmd=[str(tool),str(HERE/'projects'),'CarPlayCEMUSB','-scriptPath',str(HERE/'scripts'),'-import',str(original),'-preScript','SeedCeFunctions.java',str(HERE),'-postScript','ExportCeCorpus.java',str(HERE),'-max-cpu','2','-analysisTimeoutPerFile','180']
with (HERE/'logs/export.log').open('w',encoding='utf-8') as log:r=subprocess.run(cmd,env=env,stdout=log,stderr=subprocess.STDOUT)
assert r.returncode==0,(HERE/'logs/export.log')
assert hashlib.sha256(original.read_bytes()).hexdigest()==meta['sha256']
coverage=json.loads((HERE/'corpus/musbhcd.dll/coverage.json').read_text());assert not coverage['missing_unwind_seeds']
print(json.dumps(coverage,indent=2))
