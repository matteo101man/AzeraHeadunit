"""Serial native network proofs; wait for each actual runner to terminate."""
from pathlib import Path
import hashlib,json,subprocess,sys,time
ROOT=Path(__file__).resolve().parents[1];NET=ROOT/'phone-bridge/network'
run=ROOT/'integration-lab/network-native-runs'/str(time.time_ns());run.mkdir(parents=True)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
inputs=[p for p in NET.rglob('*') if p.is_file() and (p.suffix in ['.c','.h','.py'] or p.name in ['AzeraNetStream.dll','AzeraNetwork.dll','AzeraBridgeNet.dll']) and not any(x in p.parts for x in ['firmware','re','__pycache__'])]
pins={str(p.relative_to(ROOT)):sha(p) for p in inputs}
steps=[('stream','probe-ce-stream.py',[], 'ce-stream-probe.json'),('dial','probe-ce-stream.py',['--dial'],'ce-ppp-dial-probe.json'),('linux','probe-ce-stream.py',['--linux-peer'],'ce-ppp-linux-probe.json'),('usb','probe-ce-stream.py',['--usb-peer'],'ce-ppp-usb-probe.json'),('service','probe-ce-service.py',[],'network-service-native-validation.json')]
report=dict(passed=False,sourceSHA256=pins,steps=[],physicalCarTested=False)
try:
 for name,producer,args,result in steps:
  print('Running '+name,flush=True)
  with (run/(name+'.log')).open('w') as log:code=subprocess.run([sys.executable,str(ROOT/'integration-lab'/producer),*args],cwd=ROOT,stdout=log,stderr=subprocess.STDOUT).returncode
  for path,value in pins.items():assert sha(ROOT/path)==value,'Changed during native proof: '+path
  if code:raise RuntimeError(name+' failed; see '+str(run/(name+'.log')))
  record=json.loads((ROOT/'integration-lab'/result).read_text());assert record.get('passed',record.get('probeComplete',False)),name
  report['steps'].append(dict(name=name,report=result,reportSHA256=sha(ROOT/'integration-lab'/result)));print(name+' passed',flush=True)
 report['passed']=True
finally:
 report['logs']=str(run);(run/'validation.json').write_text(json.dumps(report,indent=2)+'\n');(ROOT/'integration-lab/network-native-refresh.json').write_text(json.dumps(report,indent=2)+'\n')
