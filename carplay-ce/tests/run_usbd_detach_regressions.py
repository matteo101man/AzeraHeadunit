"""Serial current-source unplug proof, including production CE IO handoff."""
from pathlib import Path
import json,subprocess,sys
HERE=Path(__file__).resolve().parents[1];BUILD=HERE/'build/usbd-detach-fix'
tasks=[('arm-stack',HERE/'tests/validate_usbd_detach.py',[]),('arm-adapter',HERE/'tests/validate_usbd_adapter.py',[]),('native-io',HERE/'tests/run_ce_io_native.py',['--isolated-host']),('stock',HERE/'tests/run_usbd_detach_native.py',['--isolated-host']),('early',HERE/'tests/run_usbd_detach_native.py',['--early','--isolated-host']),('polling',HERE/'tests/run_usbd_detach_native.py',['--early','--polling','--isolated-host']),('adapter',HERE/'tests/run_usbd_detach_native.py',['--early','--adapter','--isolated-host']),('verify-io',HERE/'verify-io.py',[]),('verify-detach',HERE/'verify-usbd-detach.py',[])]
for name,script,args in tasks:
 log=BUILD/('regression-'+name+'.log')
 with log.open('w') as output:r=subprocess.run([sys.executable,str(script),*args],stdout=output,stderr=subprocess.STDOUT)
 assert r.returncode==0,(name,str(log))
 print(json.dumps(dict(completed=name,passed=True)),flush=True)
