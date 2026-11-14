"""Refresh affected original-ROM and coupled BLE proofs, serially owning each run."""
from pathlib import Path
import hashlib,json,subprocess,sys,time
ROOT=Path(__file__).resolve().parents[1]
SRC=ROOT/'usb-sky-menu/source-replacement';OUT=SRC.parent/'GMarket-replacement-v1-candidate'
run=ROOT/'integration-lab/wifi-native-runs'/str(time.time_ns());run.mkdir(parents=True)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
expected=sha(OUT/'GMarket.exe')
commands=[('wifi',SRC/'run-wifi-native.py',[],OUT/'wifi-native-validation.json'),
          ('regression',SRC/'run-native.py',['--brightness-peer'],OUT/'native-validation.json'),
          ('inbox',SRC/'run-phone-files-native.py',[],OUT/'phone-files-native-validation.json'),
          ('combined',ROOT/'integration-lab/run-combined.py',[],ROOT/'integration-lab/combined-validation.json')]
report=dict(passed=False,executableSHA256=expected,steps=[],physicalCarTested=False)
try:
    for name,producer,args,result in commands:
        print('Running '+name+' proof',flush=True)
        producer_sha=sha(producer)
        with (run/(name+'.log')).open('w') as log:
            process=subprocess.Popen([sys.executable,str(producer),*args],cwd=ROOT,stdout=log,stderr=subprocess.STDOUT)
            # Wait for the actual child. An external observation timeout is never
            # interpreted as terminal and does not create a duplicate emulator.
            code=process.wait()
        assert sha(OUT/'GMarket.exe')==expected,'App changed during proof'
        assert sha(producer)==producer_sha,'Producer changed during proof'
        if code:raise RuntimeError(name+' failed; see '+str(run/(name+'.log')))
        proof=json.loads(result.read_text());assert proof['passed'],name
        if name!='combined':assert proof['executableSHA256']==expected,name
        else:assert proof['native']['executableSHA256']==expected,name
        report['steps'].append(dict(name=name,producerSHA256=producer_sha,report=str(result),reportSHA256=sha(result)))
        print(name+' passed',flush=True)
    report['passed']=True
finally:
    report['logs']=str(run)
    (run/'validation.json').write_text(json.dumps(report,indent=2)+'\n')
    (ROOT/'integration-lab/wifi-native-refresh.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
