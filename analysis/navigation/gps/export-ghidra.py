"""Decompile CE PE files into analysis/navigation/gps/ghidra/corpus/<name>/ (read-only inputs).
usage: python -I export-ghidra.py <path-to-pe> [<path> ...]"""
from pathlib import Path
import hashlib,json,os,shutil,struct,subprocess,sys
ROOT=Path(r'D:\AzeraHeadunit')
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile
HERE=ROOT/'analysis/navigation/gps/ghidra'
for n in ['inputs','seeds','scripts','projects','logs']:(HERE/n).mkdir(parents=True,exist_ok=True)
maps=json.loads((ROOT/'analysis/bluetooth-re/ordinal-maps.json').read_text())
(HERE/'ordinal-maps.json').write_text(json.dumps(maps))
for n in ['SeedCeFunctions.java','ExportCeCorpus.java']:shutil.copyfile(ROOT/'analysis/bluetooth-re'/n,HERE/'scripts'/n)
tool=ROOT/'analysis/bluetooth-re/tools/ghidra_12.1.4_PUBLIC/support/analyzeHeadless.bat'
env=os.environ.copy();env['JAVA_HOME']=r'C:\Program Files\Microsoft\jdk-21.0.12.101-hotspot';env['GHIDRA_HEADLESS_MAXMEM']='4G'
for arg in sys.argv[1:]:
 original=Path(arg);name=original.name
 pe=pefile.PE(str(original));base=pe.OPTIONAL_HEADER.ImageBase
 seeds=[]
 for sec in pe.sections:
  if sec.Name.rstrip(b'\0')!=b'.pdata':continue
  data=sec.get_data()[:sec.Misc_VirtualSize]
  for pos in range(0,len(data)-7,8):
   start,packed=struct.unpack_from('<II',data,pos)
   if not start:continue
   valid=any(s.Characteristics&0x20000000 and base+s.VirtualAddress<=(start&~1)<base+s.VirtualAddress+s.Misc_VirtualSize for s in pe.sections)
   seeds.append(dict(address=hex(start&~1),thumb=not bool(packed&1<<30),in_executable_section=valid,name=None))
 imports=[]
 for dll in pe.DIRECTORY_ENTRY_IMPORT:
  for item in dll.imports:
   nm=item.name.decode() if item.name else maps.get(dll.dll.decode().lower(),{}).get(str(item.ordinal))
   imports.append(dict(iat=hex(item.address),name=nm))
 sha=hashlib.sha256(original.read_bytes()).hexdigest()
 (HERE/'inputs'/(name+'.json')).write_text(json.dumps(dict(path=str(original),sha256=sha,imageBase=hex(base),imports=imports),indent=2))
 (HERE/'seeds'/(name+'.json')).write_text(json.dumps(seeds,indent=2))
 cmd=[str(tool),str(HERE/'projects'),'GPS_'+name.replace('.','_'),'-scriptPath',str(HERE/'scripts'),'-import',str(original),'-overwrite','-preScript','SeedCeFunctions.java',str(HERE),'-postScript','ExportCeCorpus.java',str(HERE),'-max-cpu','2','-analysisTimeoutPerFile','900']
 with (HERE/'logs'/(name+'.log')).open('w',encoding='utf-8') as log:r=subprocess.run(cmd,env=env,stdout=log,stderr=subprocess.STDOUT)
 assert hashlib.sha256(original.read_bytes()).hexdigest()==sha
 print(name,'rc',r.returncode)
