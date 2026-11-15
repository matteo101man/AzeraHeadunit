"""Production ARM RGB565 reassembly, malformed input, expiry and erasure."""
from pathlib import Path
parent=Path(__file__).with_name('test_audio_paced.py')
source=parent.read_text().split("result=call('Run')",1)[0]
source=source.replace('build/paced-audio-tests','build/mirror-rgb565-tests').replace('tests/audio-paced-arm.c','tests/mirror-rgb565-arm.c')
exec(compile(source,str(parent),'exec'))
result=call('Run');assert result==0,('Failed C line',result)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
report=dict(passed=True,compiledARM=True,checks=call('Count'),sourceSHA256={str(p.relative_to(ROOT)):sha(p) for p in [Path(__file__),parent,HERE/'tests/mirror-rgb565-arm.c',HERE/'mirror-rgb565.c',HERE/'mirror-rgb565.h']},partialFramesHidden=True,exactOffsetsRequired=True,duplicateFramesRejected=True,staleEpochRejected=True,tickWrapTested=True,timeoutAndDisconnectErasePixels=True,physicalPhoneTested=False)
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))
