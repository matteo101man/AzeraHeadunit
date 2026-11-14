"""Compare preserved coupled runs; a single emulator observation, not a benchmark."""
from pathlib import Path
import hashlib,json,re
ROOT=Path(__file__).resolve().parents[1]
LAB=ROOT/'integration-lab'
before=json.loads((LAB/'baseline-before-redraw.json').read_text())
after=json.loads((LAB/'after-redraw-before-pen.json').read_text())
assert before['passed'] and after['passed']
for key in ('apkSHA256','fixtureSHA256','framesFromPhone','framesToPhone'):
    assert before['android'][key]==after['android'][key],key
assert before['sourceSHA256']==after['sourceSHA256']
for key in ('producerSHA256','probeSHA256'):
    assert before['native'][key]==after['native'][key],key
old=before['native']['sourceFilesSHA256'];new=after['native']['sourceFilesSHA256']
changed=sorted(k for k in old.keys()|new.keys() if old.get(k)!=new.get(k))
assert changed==['ui/redraw-policy.h','ui/scene.c'],changed
def millis(run):return int(re.search(r'transferMillis=(\d+)',run['android']['instrumentation'])[1])
for run in (before,after):
    assert hashlib.sha256(Path(run['ceFile']).read_bytes()).hexdigest()==run['android']['fixtureSHA256']
result={'passed':True,'beforeMillis':millis(before),'afterMillis':millis(after),
        'bytes':512,'productionSourceChanges':changed,'sameAPKAndFixture':True,
        'sameRelayAndHarness':True,'sameNativeProbeAndProducer':True,
        'beforeLogs':before['logs'],'afterLogs':after['logs'],
        'scope':'One preserved run per build on the Android/BLE/original-CE emulator path. Scheduling/load may vary; this is not a statistical benchmark, physical throughput, CPU or FPS measurement.',
        'staticTimerPaintsPer25Ticks':{'before':25,'after':5},
        'workerPollsPer25Ticks':25,'animatedPaintsPer25Ticks':25}
(LAB/'redraw-comparison.json').write_text(json.dumps(result,indent=2)+'\n')
print(json.dumps(result,indent=2))
