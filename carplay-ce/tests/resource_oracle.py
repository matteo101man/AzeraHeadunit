"""Thin input adapter for the independently implemented, unmodified JVM model."""
from pathlib import Path
import json,hashlib,subprocess
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent
def build():
 p=HERE/'build/resource-oracle/build.json';m=json.loads(p.read_text());assert m['passed'] and m['unmodifiedPhoneModel']
 for n,h in m['sourceSHA256'].items():assert hashlib.sha256((ROOT/n).read_bytes()).hexdigest()==h,n
 for n,h in m['toolSHA256'].items():assert hashlib.sha256(Path(n).read_bytes()).hexdigest()==h,n
 assert hashlib.sha256((p.parent/'oracle.jar').read_bytes()).hexdigest()==m['jarSHA256'];return m
def line(resource,initialize=False):
 keys=['transferType','transferPriority','takeConstraint','borrowConstraint','unborrowConstraint'];v=[str(resource[k]) if k in resource else '-' for k in keys];v.append(resource['borrowID'].encode('utf-8').hex() if 'borrowID' in resource else '-');return ('init' if initialize else 'apply')+' '+' '.join(v)+' end'
def run(lines):
 m=build();r=subprocess.run(m['runtime'],input=('\n'.join(lines)+'\n').encode(),capture_output=True,timeout=20);assert not r.returncode,r.stderr.decode(errors='replace');v=[json.loads(x) for x in r.stdout.splitlines()];assert len(v)==len(lines);return v
def permanent(take):
 v=dict(resourceID=1,transferType=1 if take else 2)
 if take:v.update(transferPriority=500,takeConstraint=500,borrowConstraint=100)
 return dict(type='changeModes',params=dict(resources=[v]))
def wire_value(value):
 # Rust's unsigned plist value carries the exact signed 64-bit plist pattern.
 # This changes representation only; plistlib decodes -1 back to the model value.
 if isinstance(value,bool):return value
 if isinstance(value,int):return value&0xffffffffffffffff
 if isinstance(value,list):return [wire_value(x) for x in value]
 if isinstance(value,dict):return {k:wire_value(v) for k,v in value.items()}
 return value
