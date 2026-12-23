"""Prepare a static, measured allow-list from the read-only inventory."""
import json, re, subprocess, hashlib, os, gzip
from pathlib import Path
from datetime import datetime, timezone
OUT=Path(__file__).resolve().parent
ROOT=OUT.parents[1]
with gzip.open(OUT/'inventory.json.gz','rt',encoding='utf-8') as source:data=json.load(source)
files=data['files']
startup=ROOT/'analysis/prototypes/usb-startup'
tools=ROOT/'analysis/emulator-tools'
tracked=subprocess.check_output(['git','ls-files','-z'],cwd=ROOT).decode().split('\0')
tracked={str(ROOT/p).lower() for p in tracked if p}
runs={Path(f['path']).relative_to(startup).parts[0] for f in files if Path(f['path']).is_relative_to(startup) and len(Path(f['path']).relative_to(startup).parts)>1}
pattern=re.compile('|'.join(re.escape(n) for n in sorted(runs,key=len,reverse=True)))
refs={}; ref_files=[]
for f in files:
 p=Path(f['path'])
 if p.is_relative_to(startup) or p.is_relative_to(OUT): continue
 # Sources/evidence tracked in Git and local build/test manifests, excluding dependency metadata.
 is_tracked=str(p).lower() in tracked
 is_report=p.suffix=='.json' and any(x in p.name.lower() for x in ('validation','manifest','checkpoint','report','result'))
 if not (is_tracked or is_report) or p.suffix.lower() not in ('.json','.md','.py','.txt','.ps1','.bat','.c','.cpp','.h'): continue
 if any(x in p.parts for x in ('.platformio','node_modules','vcpkg','third_party','managed_components','.venv','venv','sdk')): continue
 try: text=p.read_text(errors='replace')
 except OSError: continue
 ref_files.append(str(p))
 for name in set(pattern.findall(text)): refs.setdefault(name,[]).append(str(p))
targets=[]
index={}
for f in files:
 p=Path(f['path'])
 index.setdefault(str(p).lower(),[]).append(f)
 for parent in p.parents:
  index.setdefault(str(parent).lower(),[]).append(f)
def add(path,category,reason):
 path=Path(path)
 subset=index.get(str(path).lower(),[])
 if not subset: return
 if any(f['path'].lower() in tracked for f in subset): raise RuntimeError('Tracked candidate '+str(path))
 targets.append({'path':str(path),'category':category,'reason':reason,'bytes':sum(f['bytes'] for f in subset),'fileCount':len(subset)})
# Only compiler intermediates. All host executables, source trees and build validation files remain.
for name in ('brightness','carplay','carplay-composite','microphone','parrot','radio','speech-trace','vehicle'):
 add(tools/(name+'-obj'),'compiler intermediates','MSBuild IntDir; inputs and built host retained; rebuilt on next compile')
# Keep D: object trees: implementation is active there in the main chat.
for name in sorted(runs):
 if name not in refs:
  add(startup/name/'private.nb0','obsolete per-run ROM','Generated private test ROM; run has no reference in scanned external source/evidence/manifests; retain all logs, shares, executables and validation JSON')
for f in files:
 p=Path(f['path'])
 if not p.is_relative_to(startup):continue
 rel=p.relative_to(startup)
 if len(rel.parts)<2 or rel.parts[0] in refs:continue
 if p.name=='emulator-only-short-fix.nb0':
  add(p,'obsolete per-run ROM','Generated emulator-only patched ROM in an unreferenced old fixture; preserve original firmware and test reports')
 elif p.name in ('collector.elf','collector.o'):
  add(p,'obsolete test linker intermediates','Regenerable link/object output in an unreferenced old run; preserve C source, EXE, reports and test data')
# Bytecode is disposable, but only audit exact .pyc files, never source or whole dependency environments.
for f in files:
 p=Path(f['path'])
 if p.suffix=='.pyc' and '__pycache__' in p.parts and p.is_relative_to(ROOT) and not any(x in p.parts for x in ('venv','.venv','.platformio','vcpkg','third_party','managed_components','node_modules')):
  add(p,'Python bytecode','Automatically regenerated; source retained')
manifest={'schema':1,'auditedUtc':data['auditedUtc'],'createdUtc':datetime.now(timezone.utc).isoformat(),'workspace':str(ROOT),'allowedRoots':[str(tools),str(startup)],'targets':targets}
# Bytecode elsewhere needs its own narrow generated root; never permit workspace root.
for t in targets:
 p=Path(t['path'])
 if not any(p.is_relative_to(Path(r)) for r in manifest['allowedRoots']):
  r=str(p.parent)
  if r not in manifest['allowedRoots']:manifest['allowedRoots'].append(r)
(OUT/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
(OUT/'dependency-review.json').write_text(json.dumps({'scannedReferenceFiles':ref_files,'preservedReferencedRuns':refs,'unreferencedPrivateRomRuns':sorted(runs-refs.keys()),'scanFileCount':len(files),'scanErrors':data['errors'],'reparsePointsSkipped':data['reparsePoints'],'topLevelBytes':data['topLevelBytes']},indent=2)+'\n')
print(json.dumps({'targets':len(targets),'bytes':sum(t['bytes'] for t in targets),'referencedRunsPreserved':len(refs),'privateRomCount':len(runs-refs.keys())},indent=2))
