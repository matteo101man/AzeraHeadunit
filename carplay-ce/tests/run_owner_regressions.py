"""Run owner/active-abort acceptance serially; original leak stays a negative test."""
from pathlib import Path
import json,subprocess,sys
HERE=Path(__file__).resolve().parents[1];BUILD=HERE/'build/owner-tests';BUILD.mkdir(parents=True,exist_ok=True)
tasks=[('build-dma-fix',HERE/'build-hcd-abort-fix.py',[],0),('arm-dma-fix',HERE/'tests/validate_hcd_abort.py',[],0),('arm-owner',HERE/'tests/validate_owner.py',[],0),('stock',HERE/'tests/run_owner_native.py',['--stock','--isolated-host'],0),('original-dma-leak',HERE/'tests/run_owner_native.py',['--isolated-host'],1),('fixed',HERE/'tests/run_owner_native.py',['--dma-fix','--isolated-host'],0),('verify',HERE/'verify-owner.py',[],0)]
for name,script,args,expected in tasks:
 log=BUILD/('regression-'+name+'.log')
 with log.open('w') as out:p=subprocess.run([sys.executable,str(script),*args],stdout=out,stderr=subprocess.STDOUT)
 assert p.returncode==expected,(name,p.returncode,str(log))
 print(json.dumps(dict(completed=name,expectedResultVerified=True)),flush=True)
