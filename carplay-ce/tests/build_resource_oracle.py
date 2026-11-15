"""Compile the pinned unmodified MIT phone resource model using installed tools."""
from pathlib import Path
import json,hashlib,subprocess,shutil
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;OUT=HERE/'build/resource-oracle';OUT.mkdir(parents=True,exist_ok=True)
subprocess.run([__import__('sys').executable,str(HERE/'tests/fetch_resource_reference.py')],check=True,stdout=subprocess.DEVNULL)
subprocess.run([__import__('sys').executable,str(HERE/'tests/fetch_resource_tools.py')],check=True,stdout=subprocess.DEVNULL)
ref=ROOT/'analysis/carplay-research/take-reference/phone';manifest=json.loads((ref/'manifest.json').read_text());source=ref/'app/src/main/java/io/github/shaonialife/carptocar/airplay/AirPlayResourceState.kt';sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
for n,item in manifest['files'].items():assert sha(ref/n)==item['sha256'],n
toolmeta=Path('D:/AzeraEmulators/kotlin-2.2.10/download.json');download=json.loads(toolmeta.read_text());jars=[Path(x['path']) for x in download['files']]
for item in download['files']:assert sha(Path(item['path']))==item['sha256']
annotations=Path('D:/AzeraEmulators/sdk/cmdline-tools/latest/lib/external/org/jetbrains/annotations/23.0.0/annotations-23.0.0.jar');jars.append(annotations)
java=Path(shutil.which('java'));stdlib=next(p for p in jars if p.name=='kotlin-stdlib-2.2.10.jar');adapter=HERE/'tests/resource-oracle.kt'
args=[str(java),'-cp',';'.join(map(str,jars)),'org.jetbrains.kotlin.cli.jvm.K2JVMCompiler','-no-stdlib','-no-reflect','-language-version','2.2','-api-version','2.2','-jvm-target','17','-classpath',str(stdlib)+';'+str(annotations),str(source),str(adapter),'-d',str(OUT/'oracle.jar')]
r=subprocess.run(args,capture_output=True,timeout=120);assert not r.returncode,r.stderr.decode(errors='replace')
runtime=[str(java),'-cp',str(OUT/'oracle.jar')+';'+str(stdlib),'Resource_oracleKt']
r=subprocess.run(runtime,input=b'reset\napply 1 500 500 100 - - end\napply 2 - - - - - end\n',capture_output=True,timeout=15);assert not r.returncode,r.stderr.decode(errors='replace');values=[json.loads(x) for x in r.stdout.splitlines()]
assert [x['params']['resources'][0]['permanentEntity'] for x in values]==[1,2,1]
report=dict(passed=True,unmodifiedPhoneModel=True,repository=manifest['repository'],commit=manifest['commit'],sourceSHA256={str(p.relative_to(ROOT)):sha(p) for p in [source,ref/'manifest.json',ref/'LICENSE',adapter,Path(__file__),HERE/'tests/fetch_resource_reference.py',HERE/'tests/fetch_resource_tools.py',HERE/'tests/resource_oracle.py',HERE/'tests/reference/resource-toolchain.json',HERE/'tests/reference/carptocar-LICENSE']},toolSHA256={str(p):sha(p) for p in [java,*jars]},jarSHA256=sha(OUT/'oracle.jar'),runtime=runtime,scope='Pinned unmodified MIT phone-side resource arbitration model on JVM, not an Apple iOS implementation or physical compatibility proof.')
(OUT/'build.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ['sourceSHA256','toolSHA256','runtime']},indent=2))
