"""Reproducible headless export; logs retained, no original binaries modified."""
from pathlib import Path
import argparse, json, subprocess, os, time
HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[1]
p=argparse.ArgumentParser();p.add_argument('--only',nargs='*');p.add_argument('--reexport',action='store_true');p.add_argument('--repair',action='store_true');args=p.parse_args()
tool=HERE.parent/'bluetooth-re/tools/ghidra_12.1.4_PUBLIC/support/analyzeHeadless.bat'
env=os.environ.copy();env['JAVA_HOME']=r'C:\Program Files\Microsoft\jdk-21.0.12.101-hotspot';env['GHIDRA_HEADLESS_MAXMEM']='4G'
(HERE/'projects').mkdir(exist_ok=True);(HERE/'logs').mkdir(exist_ok=True)
manifest=json.loads((HERE/'manifest.json').read_text())
results=[]
for image in manifest['inputs']:
 name=image['name']
 if args.only and name not in args.only:continue
 if not args.reexport and (HERE/'corpus'/name/'coverage.json').exists():
  print('Already exported:',name,flush=True);continue
 command=[str(tool),str(HERE/'projects'),'AzeraInternalAudio','-scriptPath',str(HERE/'scripts'),'-postScript','ExportCeCorpus.java',str(HERE),'-max-cpu','4']
 if args.reexport:
  command+=['-process',name,'-noanalysis']
  if args.repair:command+=['-preScript','RepairCeFunctions.java',str(HERE)]
 else:command+=['-import',str(ROOT/image['path']),'-preScript','SeedCeFunctions.java',str(HERE),'-analysisTimeoutPerFile','600']
 log=HERE/'logs'/f'{name}{".reexport" if args.reexport else ""}.log'
 print('Start',name,flush=True);started=time.time()
 with log.open('w',encoding='utf-8') as stream:
  result=subprocess.run(command,env=env,stdout=stream,stderr=subprocess.STDOUT)
 record={'name':name,'returncode':result.returncode,'seconds':round(time.time()-started,2),'log':str(log.relative_to(HERE))}
 coverage=HERE/'corpus'/name/'coverage.json'
 if coverage.exists():record['coverage']=json.loads(coverage.read_text())
 results.append(record);(HERE/'run-results.json').write_text(json.dumps(results,indent=2))
 print('End',name,'code',result.returncode,'seconds',record['seconds'],'corpus',coverage.exists(),flush=True)
 text=log.read_text(errors='replace')
 script_failed=any('REPORT SCRIPT ERROR: '+script in text for script in ('SeedCeFunctions.java','RepairCeFunctions.java','ExportCeCorpus.java'))
 if result.returncode or not coverage.exists() or script_failed or f'CORPUS {name}:' not in text:
  print(log.read_text(errors='replace')[-7000:],flush=True);raise SystemExit(1)
