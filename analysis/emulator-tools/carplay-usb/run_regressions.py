"""Serialize all native USB proofs; retain the original short-read failure."""
from pathlib import Path
import json,subprocess,sys
HERE=Path(__file__).resolve().parent
modes=[('receiver',['--receiver'],0,'native-receiver-validation.json'),('receiver-provider-fail',['--receiver-provider-fail'],0,'native-receiver-provider-fail-validation.json'),('receiver-network-fail',['--receiver-network-fail'],0,'native-receiver-network-fail-validation.json'),('csm',['--csm'],0,'native-csm-validation.json'),('iap',['--iap'],0,'native-iap-validation.json'),('ncm-ip6',['--ncm-ip6'],0,'native-ncm-ip6-validation.json'),('ncm-ip',['--ncm-ip'],0,'native-ncm-ip-validation.json'),('ncm',['--ncm'],0,'native-ncm-validation.json'),('short-fix',['--bulk-short-fix'],0,'native-short-fix-validation.json'),
 ('enumeration',[],0,'native-validation.json'),('reset',['--expose-reset'],0,'native-reset-validation.json'),
 ('exact-bulk',['--bulk-exact'],0,'native-bulk-exact-validation.json'),('original-short',['--bulk'],1,'native-bulk-validation.json')]
for name,args,expected,proof in modes:
 log=HERE/'build'/('regression-'+name+'.log')
 with log.open('w') as output:r=subprocess.run([sys.executable,str(HERE/'run_native.py'),*args],stdout=output,stderr=subprocess.STDOUT)
 assert r.returncode==expected,(name,r.returncode,expected,str(log))
 p=json.loads((HERE/'build'/proof).read_text());assert p['passed']==(expected==0) and p['stableBytesVerified'] and p['ROMBytesVerified']
 print(json.dumps(dict(mode=name,expectedResultVerified=True,run=p['run'])),flush=True)
subprocess.run([sys.executable,str(HERE/'verify.py')],check=True)
