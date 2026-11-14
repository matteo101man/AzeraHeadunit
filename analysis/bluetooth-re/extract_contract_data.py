"""Extract original module tables and inspect offline SQLite copies read-only."""
from pathlib import Path
import json, hashlib, sqlite3, struct, sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile
binary=ROOT/'My Device/DiskA/application/BT/btNeoP.exe'
pe=pefile.PE(str(binary));base=pe.OPTIONAL_HEADER.ImageBase
tables={}
for name,va,stride in [('commands',0xa2f98,0x48),('responses',0xa1858,0x40)]:
 records=[]
 for i in range(512):
  raw=pe.get_data(va+i*stride-base,stride)
  if len(raw)!=stride:raise ValueError('Truncated table')
  words=list(struct.unpack('<'+'I'*(stride//4),raw))
  if words[0]==0:break
  prefix=raw[4:24].split(b'\0')[0].decode('ascii',errors='replace')
  record={'address':hex(va+i*stride),'id':hex(words[0]),'prefix':prefix,'words':[hex(w) for w in words],'raw_hex':raw.hex()}
  if name=='commands':record['argument_count']=words[7]&15
  records.append(record)
 else:raise ValueError('No table terminator')
 tables[name]=records
(HERE/'module-tables.json').write_text(json.dumps({'binary_sha256':hashlib.sha256(binary.read_bytes()).hexdigest(),'lookup_functions':{'commands':'0x914ac','responses':'0x8b960'},'tables':tables},indent=2))
dbs=[]
for path in (ROOT/'My Device/DiskA3/Bluetooth').glob('*.dat'):
 if not path.read_bytes().startswith(b'SQLite format 3\0'):continue
 db=sqlite3.connect(path.resolve().as_uri()+'?mode=ro',uri=True)
 db.execute('PRAGMA query_only=ON')
 report={'file':path.name,'sha256':hashlib.sha256(path.read_bytes()).hexdigest(),'size':path.stat().st_size,'integrity_check':db.execute('PRAGMA integrity_check').fetchone()[0],'tables':[]}
 for name,sql in db.execute("SELECT name,sql FROM sqlite_master WHERE type='table'"):
  quoted='"'+name.replace('"','""')+'"'
  report['tables'].append({'name':name,'schema':sql,'columns':[{'name':r[1],'type':r[2]} for r in db.execute('PRAGMA table_info('+quoted+')')],'row_count':db.execute('SELECT count(*) FROM '+quoted).fetchone()[0]})
 db.close();dbs.append(report)
(HERE/'database-schema.json').write_text(json.dumps(dbs,indent=2))
print(f"Extracted {len(tables['commands'])} command forms and {len(tables['responses'])} response forms; {len(dbs)} offline databases")
for db in dbs:print(db['file'],db['integrity_check'],[(t['name'],t['row_count']) for t in db['tables']])
